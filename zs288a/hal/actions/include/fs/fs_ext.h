/*
 * Copyright (c) 2016 Intel Corporation.
 * Copyright (c) 2020-2021 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_FS_FS_EXT_H_
#define ZEPHYR_INCLUDE_FS_FS_EXT_H_

#include <sys/types.h>
#include <zephyr/fs/fs.h>


enum {
	/** Base identifier for external file systems. */
	FS_SDFS = FS_TYPE_EXTERNAL_BASE,
};

#if 0
/**
 * @brief Directory open
 *
 * Opens an existing directory specified by the cluster and blk_ofs.
 *
 * @param zdp Pointer to the directory object
 * @param path Path to the root directory to open
 * @param cluster is the cluster of directory to be open
 * @param blk_ofs is the blk_ofs of directory in cluster
 *
 * @retval 0 Success
 * @retval -ERRNO errno code if error
 */
int fs_opendir_cluster(struct fs_dir_t *zdp, const char *path, unsigned int cluster, unsigned int blk_ofs);

/**
 * @brief File open
 *
 * Opens an existing file or create a new one and associates
 * a stream with it.
 *
 * @param zfp Pointer to file object
 * @param dir The root dir
 * @param cluster is the cluster of directory to be open
 * @param blk_ofs is the blk_ofs of directory in cluster
 *
 * @retval 0 Success
 * @retval -ERRNO errno code if error
 */
int fs_open_cluster(struct fs_file_t *zfp, char *dir, unsigned int cluster, unsigned int blk_ofs);

/**
 * @brief detect disk
 *
 * detect disk is add or remove
 *
 * @param str One of _VOLUME_STRS or numeric drive id with colon
 * @param state 0 disk ok, 1 STA_NOINIT, 2 STA_NODISK other: unknow error
 *
 * @retval 0 Success
 * @retval -ERRNO errno code if error
 */
int fs_disk_detect(const char *str, unsigned char *state);

/**
 * @}
 */
#endif

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_FS_FS_EXT_H_ */
