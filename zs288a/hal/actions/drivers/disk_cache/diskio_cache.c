#include <zephyr/kernel.h>
#include <zephyr/storage/disk_access.h>
#include <errno.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include "integer.h"
#include "types.h"

LOG_MODULE_DECLARE(disk, CONFIG_DISK_LOG_LEVEL);

#define DISKIO_CACHE_POOL_NUM CONFIG_DISKIO_CACHE_POOL_NUM

#define DISKIO_CACHE_POOL_SIZE CONFIG_DISKIO_CACHE_POOL_SIZE

#define DISKIO_DIRECT_READ		0

#define DISKIO_SECTOR_SIZE   512

/*static char __in_section_unique(diskio.cache.stack)__aligned(STACK_ALIGN) diskio_cache_thread_stack[1152];*/

#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
#define DISKIO_TIMEOUT K_FOREVER
#define DISKIO_DEFAULT_PRIORITY	2
#define DISKIO_CACHE_STACK_SIZE CONFIG_DISKIO_CACHE_STACK_SIZE
static K_THREAD_STACK_DEFINE(diskio_cache_thread_stack, DISKIO_CACHE_STACK_SIZE);
#endif

K_MUTEX_DEFINE(diskio_cache_mutex);

struct  diskio_cache_item {
	u32_t cache_valid:1;
	u32_t busy_flag:1;
	u32_t write_valid:1;
	u32_t err_flag:1;
	u32_t disk_type:8;
	u32_t cache_sector;
	struct disk_info *disk;
	const char *pdrv;
	u8_t  cache_data[DISKIO_CACHE_POOL_SIZE];
};

enum {
	REQ_FLUSH,
	REQ_LOAD,
};

struct  diskio_cache_req {
	void *fifo_reserved;
	struct disk_info *req_disk;
	u8_t  req_type;
	s8_t  req_priority;
	u32_t req_sector;
	struct k_sem req_sem;
	const char *pdrv;
};

struct  diskio_cache_context {
	struct k_fifo cache_req_fifo;
	u32_t terminal:1;
	u32_t inited:1;
	u32_t cache_index:8;
	u32_t thread_id;
	struct  diskio_cache_item cache_pool[DISKIO_CACHE_POOL_NUM];
};

#ifdef CONFIG_SOC_NO_PSRAM
__in_section_unique(diskio.noinit.cache_pool)
#endif
struct  diskio_cache_context diskio_cache __aligned(4);

static struct  diskio_cache_item *_diskio_find_cache_item(struct disk_info *disk, DWORD sector, UINT count)
{
	struct  diskio_cache_item *cache_item = NULL;
	u8_t cace_sector_cnt = DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE;

	for (int i = 0; i < DISKIO_CACHE_POOL_NUM; i++) {
		if (diskio_cache.cache_pool[i].cache_sector <= sector
			&& diskio_cache.cache_pool[i].disk == disk
			&& diskio_cache.cache_pool[i].cache_sector + cace_sector_cnt >= sector + count
			&& diskio_cache.cache_pool[i].cache_valid == 1){
			cache_item = &diskio_cache.cache_pool[i];
		}
	}

	return cache_item;
}

static int _diskio_cache_invalid(const char *pdrv, struct disk_info *disk, DWORD sector, UINT count)
{
	struct  diskio_cache_item *cache_item = NULL;
	u8_t cace_sector_cnt = DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE;
	u8_t cache_index = 0;

	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);
	for (int i = 0; i < DISKIO_CACHE_POOL_NUM; i++) {
		if (diskio_cache.cache_pool[i].cache_sector  +  cace_sector_cnt >= sector
			&& diskio_cache.cache_pool[i].cache_sector < sector + count
			&& diskio_cache.cache_pool[i].disk == disk
			&& diskio_cache.cache_pool[i].cache_valid == 1){
			cache_item = &diskio_cache.cache_pool[i];
			if (cache_item->write_valid) {
				if (disk_access_write(cache_item->pdrv, cache_item->cache_data, cache_item->cache_sector,
							cace_sector_cnt)) {
					LOG_ERR("sector %d len %d\n", cache_item->cache_sector, cace_sector_cnt);
				}
			}
			cache_item->cache_valid = 0;
			cache_item->write_valid = 0;
			cache_index = i;
		}
	}
	k_mutex_unlock(&diskio_cache_mutex);
	return cache_index;
}

static struct  diskio_cache_item *_diskio_new_cache_item(const char *pdrv, struct disk_info *disk, DWORD sector)
{
	struct  diskio_cache_item *cache_item = NULL;
	u8_t cace_sector_cnt = DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE;

	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);
	cache_item = &diskio_cache.cache_pool[diskio_cache.cache_index++];
	diskio_cache.cache_index = diskio_cache.cache_index % DISKIO_CACHE_POOL_NUM;

	if (cache_item->write_valid && cache_item->cache_valid) {
		if (disk_access_write(cache_item->pdrv, cache_item->cache_data, cache_item->cache_sector,
					cace_sector_cnt)) {
			LOG_ERR("sector %d len %d\n", cache_item->cache_sector, cace_sector_cnt);
		}

	}

	cache_item->cache_valid = 1;
	cache_item->cache_sector = sector;
	cache_item->disk = disk;
	cache_item->pdrv = pdrv;
	cache_item->write_valid = 0;
	cache_item->err_flag = 0;
	cache_item->busy_flag = 0;
	k_mutex_unlock(&diskio_cache_mutex);
	return cache_item;
}

static int _diskio_load_to_cache(const char *pdrv, struct disk_info *disk, DWORD sector)
{
	int ret = 0;
	struct	diskio_cache_item *cache_item = _diskio_new_cache_item(pdrv, disk, sector);

	if (cache_item) {
		ret = disk_access_read(pdrv, cache_item->cache_data, sector,
						 	DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE);
		if (ret) {
			cache_item->err_flag = 1;
		}
		cache_item->cache_valid = 1;
	}
	return ret;
}

static int _diskio_load_to_cache_req(const char *pdrv, struct disk_info *disk, DWORD sector)
{
	int ret = 0;
#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
	struct  diskio_cache_req cache_req;

	memset(&cache_req, 0, sizeof(cache_req));
	k_sem_init(&cache_req.req_sem, 0, 1);

	cache_req.pdrv = pdrv;
	cache_req.req_disk = disk;
	cache_req.req_sector = sector;
	cache_req.req_type = REQ_LOAD;
	cache_req.req_priority = k_thread_priority_get(k_current_get());

	k_fifo_put(&diskio_cache.cache_req_fifo, &cache_req);

	if (k_sem_take(&cache_req.req_sem, DISKIO_TIMEOUT) == -EAGAIN) {
		LOG_ERR("timeout");
		return -EAGAIN;
	}
#else
	ret = _diskio_load_to_cache(pdrv, disk, sector);
#endif
	return ret;
}

static int _diskio_flush_cache(const char *pdrv, struct disk_info *disk)
{
	int ret = 0;
	struct	diskio_cache_item *cache_item = NULL;

	for (int i = 0; i < DISKIO_CACHE_POOL_NUM; i++) {
		if (diskio_cache.cache_pool[i].disk == disk
			&& diskio_cache.cache_pool[i].cache_valid == 1
			&& diskio_cache.cache_pool[i].write_valid == 1) {

			cache_item = &diskio_cache.cache_pool[i];

			ret = disk_access_write(pdrv, cache_item->cache_data,
						cache_item->cache_sector,
						DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE);

			if (ret) {
				LOG_ERR("sector %d len %d\n", cache_item->cache_sector, DISKIO_CACHE_POOL_SIZE);
			} else {
				cache_item->write_valid = 0;
			}
		}
	}

	return ret;
}

static int _diskio_flush_cache_req(const char *pdrv)
{
	struct disk_info *disk = disk_access_get_di(pdrv);
	int ret = 0;

	if ((disk == NULL) || (disk->ops == NULL))
		return -EINVAL;

#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
	struct diskio_cache_req cache_req;

	memset(&cache_req, 0, sizeof(cache_req));
	k_sem_init(&cache_req.req_sem, 0, 1);

	cache_req.pdrv = pdrv;
	cache_req.req_disk = disk;
	cache_req.req_type = REQ_FLUSH;

	k_fifo_put(&diskio_cache.cache_req_fifo, &cache_req);

	if (k_sem_take(&cache_req.req_sem, DISKIO_TIMEOUT) == -EAGAIN) {
		LOG_ERR("timeout");
		return -EAGAIN;
	}
#else
	ret = _diskio_flush_cache(pdrv, disk);
#endif
	return ret;
}

#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
static void _diskio_cache_timeout_flush(void)
{
	int ret = 0;

	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);

	for (int i = 0; i < DISKIO_CACHE_POOL_NUM; i++) {
		if (diskio_cache.cache_pool[i].cache_valid == 1
			&& diskio_cache.cache_pool[i].write_valid == 1){
			struct  diskio_cache_item *cache_item = &diskio_cache.cache_pool[i];

			ret = disk_access_write(cache_item->pdrv, cache_item->cache_data,
						cache_item->cache_sector,
						DISKIO_CACHE_POOL_SIZE / DISKIO_SECTOR_SIZE);

			if (ret) {
				LOG_ERR("sector %d len %d\n", cache_item->cache_sector, DISKIO_CACHE_POOL_SIZE);
			} else {
				cache_item->write_valid = 0;
			}
			printk("diskio cache timeout flush\n");
		}
	}
	k_mutex_unlock(&diskio_cache_mutex);
}
#endif

int diskio_cache_read(
	const char *pdrv,
	BYTE *buff,		/* Data buffer to store read data */
	DWORD sector,		/* Start sector in LBA */
	UINT count		/* Number of sectors to read */)
{
	int ret = 0;
	struct  diskio_cache_item *cache_item = NULL;
	struct disk_info *disk = disk_access_get_di(pdrv);
	int cache_index = 0;

	if ((disk == NULL) || (disk->ops == NULL))
		return -EINVAL;

	if (!diskio_cache.inited) {
		return disk_access_read(pdrv, buff, sector, count);
	}

	if (DISKIO_DIRECT_READ || (count * DISKIO_SECTOR_SIZE >= DISKIO_CACHE_POOL_SIZE)) {
		cache_index = _diskio_cache_invalid(pdrv, disk, sector, count);

		return disk_access_read(pdrv, buff, sector, count);
	}

try_to_read:
	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);
	cache_item = _diskio_find_cache_item(disk, sector, count);
	/**cache hit */
	if (cache_item) {
		cache_item->busy_flag = 1;
		if (!cache_item->err_flag) {
			memcpy(buff, cache_item->cache_data
					+ (sector - cache_item->cache_sector) * DISKIO_SECTOR_SIZE,
					count * DISKIO_SECTOR_SIZE);
			ret = 0;
		} else {
			cache_item->cache_valid = 0;
			ret = -EIO;
		}
		cache_item->busy_flag = 0;
	}
	k_mutex_unlock(&diskio_cache_mutex);
	/**cache miss */
	if (!cache_item) {
		_diskio_load_to_cache_req(pdrv, disk, sector);
		goto try_to_read;
	}

	return ret;
}

int diskio_cache_write(
	const char *pdrv,
	const BYTE *buff,	/* Data to be written */
	DWORD sector,		/* Start sector in LBA */
	UINT count		/* Number of sectors to write */)
{
	int ret = 0;
	struct  diskio_cache_item *cache_item = NULL;
	struct disk_info *disk = disk_access_get_di(pdrv);
	int cache_index = 0;

	if ((disk == NULL) || (disk->ops == NULL))
		return -EINVAL;

	if (!diskio_cache.inited) {
		return disk_access_write(pdrv, buff, sector, count);
	}

	if (count * DISKIO_SECTOR_SIZE > DISKIO_CACHE_POOL_SIZE) {
		cache_index = _diskio_cache_invalid(pdrv, disk, sector, count);

		return disk_access_write(pdrv, buff, sector, count);
	}

try_to_write:
	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);

	cache_item = _diskio_find_cache_item(disk, sector, count);
	/**cache hit */
	if (cache_item) {
		cache_item->busy_flag = 1;
		if (!cache_item->err_flag) {
			memcpy(cache_item->cache_data
					+ (sector - cache_item->cache_sector) * DISKIO_SECTOR_SIZE,
					buff, count * DISKIO_SECTOR_SIZE);
			cache_item->write_valid = 1;
			//cache_item->pdrv = pdrv;
			ret = 0;
		} else {
			cache_item->cache_valid = 0;
			ret = -EIO;
		}
		cache_item->busy_flag = 0;
	}

	k_mutex_unlock(&diskio_cache_mutex);

	/**cache miss */
	if (!cache_item) {
		_diskio_load_to_cache_req(pdrv, disk, sector);
		goto try_to_write;
	}

	return ret;
}

int diskio_cache_flush(const char *pdrv)
{
	return _diskio_flush_cache_req(pdrv);
}

int diskio_cache_invalid(const char *pdrv)
{
	struct  diskio_cache_item *cache_item = NULL;
	struct disk_info *disk = disk_access_get_di(pdrv);

	if ((disk == NULL) || (disk->ops == NULL))
		return -EINVAL;

	k_mutex_lock(&diskio_cache_mutex, K_FOREVER);
	for (int i = 0; i < DISKIO_CACHE_POOL_NUM; i++) {
		if (diskio_cache.cache_pool[i].disk == disk
			&& diskio_cache.cache_pool[i].cache_valid == 1) {
			cache_item = &diskio_cache.cache_pool[i];
			cache_item->cache_valid = 0;
			cache_item->write_valid = 0;
		}
	}
	k_mutex_unlock(&diskio_cache_mutex);
	return 0;
}

#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
static void _diskio_cache_thread_loop(void *p1, void *p2, void *p3)
{
	int ret = 0;
	struct  diskio_cache_context *diskio_cache_ctx = (struct  diskio_cache_context *)p1;

	while (!diskio_cache_ctx->terminal) {
		struct  diskio_cache_req  *cache_req = NULL;

		cache_req = k_fifo_get(&diskio_cache.cache_req_fifo, CONFIG_DISKIO_CACHE_TIMEOUT);
		if (!cache_req) {
			_diskio_cache_timeout_flush();
			continue;
		}
		k_mutex_lock(&diskio_cache_mutex, K_FOREVER);
		if (cache_req->req_priority < DISKIO_DEFAULT_PRIORITY){
			k_thread_priority_set(k_current_get(), cache_req->req_priority > 0 ?  cache_req->req_priority  - 1:0);
		}
		switch (cache_req->req_type) {
		case REQ_LOAD:
		{
			_diskio_load_to_cache(cache_req->pdrv, cache_req->req_disk, cache_req->req_sector);
			break;
		}
		case REQ_FLUSH:
		{
			_diskio_flush_cache(cache_req->pdrv, cache_req->req_disk);
			break;
		}
		default:
			break;
		}

		os_sem_give(&cache_req->req_sem);

		if (cache_req->req_priority < DISKIO_DEFAULT_PRIORITY) {
			k_thread_priority_set(k_current_get(),DISKIO_DEFAULT_PRIORITY);
		}
		k_mutex_unlock(&diskio_cache_mutex);

	}
}
#endif

int diskio_cache_init(void)
{
	memset(&diskio_cache, 0, sizeof(struct diskio_cache_context));
#ifdef CONFIG_DISKIO_CACHE_THREAD_EN
	k_fifo_init(&diskio_cache.cache_req_fifo);

	diskio_cache.thread_id = k_thread_create((char *)diskio_cache_thread_stack,
											DISKIO_CACHE_STACK_SIZE,
											_diskio_cache_thread_loop,
											&diskio_cache, NULL, NULL,
											DISKIO_DEFAULT_PRIORITY,
											0, OS_NO_WAIT);

	k_thread_name_set((struct k_thread *)diskio_cache.thread_id, "diskio_cache");
#endif
	diskio_cache.inited = 1;

	return 0;
}

int diskio_cache_deinit(void)
{
	memset(&diskio_cache, 0, sizeof(struct  diskio_cache_item));
	return 0;
}

SYS_INIT(diskio_cache_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);


