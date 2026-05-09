
/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief live event
 */

#include "live.h"


void live_event_proc(struct app_msg *msg)
{
	live_context_t *live = live_get_context();

	if (!live)
		return;
	
	switch (msg->cmd) 
	{
		case BTPLAYER_CMD_MEDIA_RESTART:
		{
			SYS_LOG_INF("media restart\n");
			os_sleep(10);
			live_download_stop_play();
			live_download_start_play();

			break;
		}

		case MSG_LIVE_STREAM_START:
		{
			SYS_LOG_INF("media start\n");
			live_download_start_play();
			break;
		}

		case MSG_LIVE_STREAM_STOP:
		{
			SYS_LOG_INF("media stop\n");
			live_download_stop_play();
			break;
		}

		case MSG_LIVE_UPLOAD_START:
		{
			SYS_LOG_INF("upload start\n");
			live_upload_start_play();
			break;
		}

		case MSG_LIVE_UPLOAD_STOP:
		{
			SYS_LOG_INF("upload stop\n");
			live_upload_stop_play();
			break;
		}

		case MSG_LIVE_UPLOAD_RESTART:
		{
			SYS_LOG_INF("upload restart\n");
			live_upload_stop_play();
			live_upload_start_play();
			break;
		}

		default:
			break;
	}

}

