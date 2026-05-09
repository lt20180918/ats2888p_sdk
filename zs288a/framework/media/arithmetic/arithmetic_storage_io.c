/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stream.h>
#include <mem_manager.h>
#include <arithmetic_storage_io.h>


#ifdef CONFIG_ACTIONS_PARSER
#define STORAGE_BLOCK_SIZE (2048u)
#define STORAGE_BLOCK_MASK (~(STORAGE_BLOCK_SIZE - 1))
#define STORAGE_BLOCK_COUNT (1)

//#define STORAGE_BLOCK_PRELOAD_BY_SYSWORK

struct storage_block_info_t {
	uint8_t cache[STORAGE_BLOCK_COUNT][STORAGE_BLOCK_SIZE];
#ifdef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
    os_work_delayable work;
#endif
    os_mutex mutex;
    os_sem sem;
    storage_io_t *io;

    int8_t cur_cache;
    int8_t loading_cache;
    int8_t loaded_count;
    uint8_t load_fail:1;
    uint8_t seek_pending:1;
    uint8_t stopped:1;
    uint8_t parser_run:1;
    uint8_t delay_work_run:1;

	int file_offset; //block start offset
    int file_size;
    int offset; //read offset
};

static struct storage_block_info_t storage_block = {
    .io = NULL,
};

static void _disk_cache_load_work(os_work *work)
{
    struct storage_block_info_t *info = &storage_block;
    int ret = -1;
    int load_data = 0;

    if(work) {
        os_mutex_lock(&info->mutex, OS_FOREVER);
        if(info->parser_run) {
            os_mutex_unlock(&info->mutex);
            //printk("cancel\n");
            return;
        }
        info->delay_work_run = 1;
        os_mutex_unlock(&info->mutex);
    }

    if((info->loading_cache >= 0) && (info->loading_cache < STORAGE_BLOCK_COUNT)
        && !info->load_fail && !info->stopped) {
        //uint32_t time_now = k_cycle_get_32();
        load_data = 1;
        ret = stream_read(info->io->hnd, info->cache[info->loading_cache], STORAGE_BLOCK_SIZE);
        //uint32_t time_end = k_cycle_get_32();
        //printk("read:%d\n", k_cyc_to_us_floor32(time_end - time_now));
    }

    if(work) {
        os_mutex_lock(&info->mutex, OS_FOREVER);
    }

    // seek check
    if(info->seek_pending) {
        stream_seek(info->io->hnd, info->file_offset, SEEK_DIR_BEG);
        info->loading_cache = info->cur_cache;
        info->seek_pending = 0;
        //printk("seek to: %d\n", info->file_offset);
        goto EXIT;
    }

    if(((ret <= 0) && load_data) || info->stopped) {
        SYS_LOG_INF("loading: %d, fail: %d, stop: %d, ret: %d\n",
            info->loading_cache, info->load_fail, info->stopped, ret);
        info->load_fail = 1;
        info->loading_cache = -1;
        goto EXIT;
    }

    if(load_data) {
        info->loaded_count++;
#if 0
        printk("fill %d, offset: %d, count: %d, ret: %d\n",
            info->loading_cache,
            info->file_offset + info->loaded_count * STORAGE_BLOCK_SIZE,
            info->loaded_count,
            ret);
#endif

        if((info->loaded_count < STORAGE_BLOCK_COUNT)
            && (ret == STORAGE_BLOCK_SIZE)){
            info->loading_cache = (info->loading_cache + 1) % STORAGE_BLOCK_COUNT;
        } else {
            info->loading_cache = -1;
        }
    }

EXIT:
    if(work) {
#ifdef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
        if(info->loading_cache >= 0) {
            os_delayed_work_submit(&info->work, OS_NO_WAIT);
        }
#endif

        info->delay_work_run = 0;
        os_sem_give(&info->sem);
        os_mutex_unlock(&info->mutex);
    }
}

static int _storage_block_stream_read(void *buf, int size, int count, storage_io_t *io)
{
    struct storage_block_info_t *info = &storage_block;
    int size_left;
    uint8_t delay_work_run;
    //static uint32_t time_last;
    //uint32_t time_now = k_cycle_get_32();

    count *= size;
    size_left = min(count, info->file_size - info->offset);
    count = size_left;

    while(size_left > 0) {
        os_mutex_lock(&info->mutex, OS_FOREVER);
        info->parser_run = 1;
        if((info->offset - info->file_offset) >= STORAGE_BLOCK_SIZE) {
            info->file_offset += STORAGE_BLOCK_SIZE;
            info->loaded_count--;
            info->cur_cache = (info->cur_cache + 1) % STORAGE_BLOCK_COUNT;
            //printk("drop cnt1: %d, %d, %lld\n", info->cur_cache, info->loaded_count, info->file_offset);
        }

        if(info->loaded_count == 0) {
            delay_work_run = info->delay_work_run;
            os_mutex_unlock(&info->mutex);

            if(info->load_fail) {
                if(size_left == count) {
                    return -1;
                } else {
                    break;
                }
            }

            if(delay_work_run) {
                os_sem_take(&info->sem, 20);
            } else {
                _disk_cache_load_work(NULL);
            }
            continue;
        }
        os_mutex_unlock(&info->mutex);

        int len = info->file_offset + STORAGE_BLOCK_SIZE - info->offset;
        len = min(len, size_left);
        memcpy(buf, &info->cache[info->cur_cache][info->offset - info->file_offset], len);

        info->offset += len;
        size_left -= len;
        buf = (char*)buf + len;
    }

    os_mutex_lock(&info->mutex, OS_FOREVER);
    info->parser_run = 0;
    if((info->offset - info->file_offset) >= STORAGE_BLOCK_SIZE) {
        info->file_offset += STORAGE_BLOCK_SIZE;
        info->loaded_count--;
        info->cur_cache = (info->cur_cache + 1) % STORAGE_BLOCK_COUNT;
        //printk("drop cnt2: %d, %d, %lld\n", info->cur_cache, info->loaded_count, info->file_offset);
    }

    if((info->loaded_count < STORAGE_BLOCK_COUNT)
        //&& (info->loading_cache < 0)
        && !info->load_fail
        && ((info->file_offset + info->loaded_count * STORAGE_BLOCK_SIZE) < info->file_size)) {
        //printk("submit\n");
        info->loading_cache = (info->cur_cache + info->loaded_count) % STORAGE_BLOCK_COUNT;
#ifdef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
        os_delayed_work_submit(&info->work, 1);
#endif
    }
    os_mutex_unlock(&info->mutex);

    //uint32_t time_end = k_cycle_get_32();
    //printk("get:%d, %d\n", k_cyc_to_us_floor32(time_now - time_last), k_cyc_to_us_floor32(time_end - time_now));
    //time_last = time_end;

	return count - size_left;
}

static int _storage_block_stream_seek(storage_io_t *io, int offset, int whence)
{
    struct storage_block_info_t *info = &storage_block;
    int ret = 0;

    switch(whence)
	{
	case SEEK_DIR_BEG:
        info->offset = offset;
		break;
	case SEEK_DIR_CUR:
        info->offset = info->offset + offset;
        break;
	case SEEK_DIR_END:
        if((offset <= 0) && (info->file_size > 0))
            info->offset = info->file_size+offset;
        //printk("sssssss line=%d, func=%s, offset=%d, size=%d, ofs2=%lld\n",
        //    __LINE__, __func__, offset, storage->file_size, storage->offset);
		break;
	default:
		break;
	}

    if(info->file_offset != (info->offset & STORAGE_BLOCK_MASK)) {
        //printk("to be seek, %d, %d\n", info->offset, info->file_offset);
        os_mutex_lock(&info->mutex, OS_FOREVER);
        
        info->file_offset = info->offset & STORAGE_BLOCK_MASK;
        info->loaded_count = 0;
        info->load_fail = 0;
        info->seek_pending = 1;
        info->parser_run = 1;

        if(info->loading_cache < 0) {
            info->loading_cache = info->cur_cache;
#ifdef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
            os_delayed_work_submit(&info->work, OS_NO_WAIT);
#endif
        }

#ifndef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
        while(info->delay_work_run) {
            os_mutex_unlock(&info->mutex);
            os_sem_take(&info->sem, 20);
            os_mutex_lock(&info->mutex, OS_FOREVER);
        }
        _disk_cache_load_work(NULL);
#endif

        info->parser_run = 0;
        os_mutex_unlock(&info->mutex);
    }

    if(ret >= 0)
        return 0;
    return -1;
}

static int _storage_block_stream_tell(storage_io_t *io, int mode)
{
	io_stream_t stream;

	if (!io || !io->hnd)
		return -EINVAL;

	stream = (io_stream_t)io->hnd;
	switch (mode) {
	case STORAGEIO_TELL_CUR:
        return storage_block.offset;
	case STORAGEIO_TELL_END:
		return stream->total_size;
	default:
		return -EINVAL;
	}
}

storage_io_t *storage_io_wrap_block_stream(void *stream)
{
    struct storage_block_info_t *info = &storage_block;
	storage_io_t *io;

    io = mem_malloc(sizeof(storage_io_t));
	if (io) {
		io->hnd = stream;
		io->read = _storage_block_stream_read;
		io->write = NULL;
		io->seek = _storage_block_stream_seek;
		io->tell = _storage_block_stream_tell;
	} else {
        return NULL;
	}

	memset(&storage_block, 0 , sizeof(storage_block));

    info->io = io;
    stream_seek(stream, 0, SEEK_DIR_END);
    info->file_size = stream_tell(stream);
    stream_seek(stream, 0, SEEK_DIR_BEG);

    os_mutex_init(&info->mutex);
    os_sem_init(&info->sem, 0, 1);
#ifdef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
    os_delayed_work_init(&info->work, _disk_cache_load_work);
    os_delayed_work_submit(&info->work, OS_NO_WAIT);
#endif
	return io;
}

void storage_io_unwrap_block_stream(storage_io_t *io)
{
    struct storage_block_info_t *info = &storage_block;
    int64_t time_start = os_uptime_get();

    info->stopped = 1;
    while(info->delay_work_run && (info->loading_cache >= 0)) {
        os_sem_take(&info->sem, 20);
        if((os_uptime_get() - time_start) > 100) {
            break;
        }
    }
    if(info->delay_work_run && (info->loading_cache >= 0)) {
        SYS_LOG_WRN("work no stop?\n");
    }

    mem_free(io);
}

void storage_io_block_stream_preload(storage_io_t *io)
{
    return;
#ifndef STORAGE_BLOCK_PRELOAD_BY_SYSWORK
    struct storage_block_info_t *info = &storage_block;
    int cnt = 0;

    if(!io) {
        return;
    }

    while((info->loading_cache >= 0) && (cnt++ < STORAGE_BLOCK_COUNT)) {
        _disk_cache_load_work((void*)1);
    }
#endif
}
#endif

//normal storage io
static int _storage_stream_read(void *buf, int size, int count, storage_io_t *io)
{
	if (!io || !io->hnd)
		return -EINVAL;

	return stream_read((io_stream_t)io->hnd, buf, count * size);
}

static int _storage_stream_write(void *buf, int size, int count, storage_io_t *io)
{
	if (!io || !io->hnd)
		return -EINVAL;

	return stream_write((io_stream_t)io->hnd, buf, count * size);
}

static int _storage_stream_seek(storage_io_t *io, int offset, int whence)
{
	if (!io || !io->hnd)
		return -EINVAL;

    /* STORAGEIO_SEEK_xxx equal to io_stream_t SEEK_DIR_xxx */
	return stream_seek((io_stream_t)io->hnd, offset, whence);
}

static int _storage_stream_tell(storage_io_t *io, int mode)
{
	io_stream_t stream;

	if (!io || !io->hnd)
		return -EINVAL;

	stream = (io_stream_t)io->hnd;
	switch (mode) {
	case STORAGEIO_TELL_CUR:
		return stream_tell(stream);
	case STORAGEIO_TELL_END:
		return stream->total_size;
	default:
		return -EINVAL;
	}
}

storage_io_t *storage_io_wrap_stream(void *stream)
{
	storage_io_t *io = mem_malloc(sizeof(storage_io_t));
	if (io) {
		io->hnd = stream;
		io->read = _storage_stream_read;
		io->write = _storage_stream_write;
		io->seek = _storage_stream_seek;
		io->tell = _storage_stream_tell;
	}

	return io;
}

void storage_io_unwrap_stream(storage_io_t *io)
{
	mem_free(io);
}
