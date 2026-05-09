#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/fs/fs.h>
#include <ff.h>
#include <zephyr/storage/disk_access.h>

static FATFS fat_fs;

/* mounting info */
static struct fs_mount_t mp = {
	.type = FS_FATFS,
	.fs_data = &fat_fs,
};
static bool mount_flag = false;

/*
*  Note the fatfs library is able to mount only strings inside _VOLUME_STRS
*  in ffconf.h
*/
static const char *disk_pdrv = "SD";
static const char *disk_mount_pt = "/SD:";

static int lsdir(const char *path)
{
	int res;
	struct fs_dir_t dirpoint;
	struct fs_dirent entry;

	dirpoint.dirp = NULL;
	dirpoint.mp = NULL;
	/* Verify fs_opendir() */
	res = fs_opendir(&dirpoint, path);
	if (res) {
		printk("Error opening dir %s [%d]\n", path, res);
		return res;
	}

	printk("\nListing dir %s ...\n", path);
	for (;;) {
		/* Verify fs_readdir() */
		res = fs_readdir(&dirpoint, &entry);

		/* entry.name[0] == 0 means end-of-dir */
		if (res || entry.name[0] == 0) {
			break;
		}

		if (entry.type == FS_DIR_ENTRY_DIR) {
			printk("[DIR ] %s\n", entry.name);
		} else {
			printk("[FILE] %s (size = %zu)\n",
				entry.name, entry.size);
		}
	}

	/* Verify fs_closedir() */
	fs_closedir(&dirpoint);

	return res;
}

void disk_mount(void)
{
	int ret;
	int cur_time;
	mp.mnt_point = disk_mount_pt;

	disk_access_init(disk_pdrv);

	printk("please insert sdcard\n");

	cur_time = k_uptime_get_32();

	while(1){

		if (disk_access_status(disk_pdrv) == 0) {
			printk("check disk existed\n");
			ret = fs_mount(&mp);
			printk("mount fs ret %d\n", ret);
			if (ret == 0) {
				mount_flag = true;
                lsdir(disk_mount_pt);
				break;
			}
		}

		k_msleep(100);

		if((k_uptime_get_32() - cur_time) > 5000){
			cur_time = k_uptime_get_32();
			printk("sdcard not detected\n");
		}
	}
}

const char *disk_get_mount_point(void)
{
    return disk_mount_pt;
}