# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0


target_sources_ifdef(CONFIG_NORMAL_FILE_ITERATOR
	app PRIVATE file_plist_iterator.c
)

target_sources_ifdef(CONFIG_BKG_SCAN_FILE_ITERATOR
	app PRIVATE bkg_scan_file_plist_iterator.c
)
