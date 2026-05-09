#include <os_common_api.h>
#include <audio_system.h>
#include <media_player.h>
#include <buffer_stream.h>
#include <file_stream.h>
#include <app_defines.h>
#include <mem_manager.h>
#include <tts_manager.h>
#include "tts_manager_private.h"
#ifdef CONFIG_SD_FS
#include <sdfs.h>
#endif

/** buffer info ,used by buffer stream */
typedef struct
{
	/** len of buffer*/
	int length;
	/** pointer to base of buffer */
	char *buffer_base;
    /** mutex used for sync*/
	os_mutex lock;
}mfile_info_t;

static int mfile_stream_open(io_stream_t handle, stream_mode mode)
{
	handle->mode = mode;
	SYS_LOG_INF("mode %d \n",mode);
	return 0;
}

/*
OutParameter: buf, data read will be put in this buffer.
InParameter: num, number of bytes to read.
*/
static int mfile_stream_read(io_stream_t handle, unsigned char * buf, int num)
{
	int brw = 0;
	int read_len = 0;
	mfile_info_t *info = (mfile_info_t *)handle->data;

	brw = os_mutex_lock(&info->lock, OS_FOREVER);
	if (brw < 0) {
		SYS_LOG_ERR("lock failed %d \n",brw);
		return -brw;
	}
	if(handle->state != STATE_OPEN) {
		goto err_out;
	}

#ifdef CONFIG_SD_FS
    if (handle->rofs  >= info->length) {
        struct buffer_t buffer;
        tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

        //os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

        while (tts_ctx->tts_current_item->tts_file_name[tts_ctx->tts_current_item->tele_num_index] != 0) {  /*'\0'*/
            char tele_name[14];
			
            sprintf(tele_name, tts_ctx->tts_current_item->pattern,
                tts_ctx->tts_current_item->tts_file_name[tts_ctx->tts_current_item->tele_num_index++]);
			SYS_LOG_INF("file_name: %s, index: %d\n", tele_name, tts_ctx->tts_current_item->tele_num_index);
            if (sd_fmap(tele_name, (void **)&buffer.base, &buffer.length) != 0) {
                SYS_LOG_ERR("file %s no exist\n", tele_name);
                break;
            }

            info->buffer_base = buffer.base;
            info->length = buffer.length;
            //handle->total_size = buffer.length;
            //skip 2 bytes of header
#ifdef CONFIG_DECODER_ACT_HW_ACCELERATION
            handle->rofs = 0;
#else
            handle->rofs = 2;
#endif
            printk("play next tts %s\n", tele_name);
            break;
        }

        //os_mutex_unlock(&tts_ctx->tts_mutex);
	}
#endif

	if (handle->rofs  +  num > info->length) {
		read_len = info->length - handle->rofs;
	} else {
		read_len = num;
	}

	memcpy(buf, info->buffer_base + handle->rofs, read_len);
	handle->rofs += read_len;

err_out:
	os_mutex_unlock(&info->lock);
	return read_len;
}

static int mfile_stream_seek(io_stream_t handle, int offset,seek_dir origin)
{
	if(handle->state != STATE_OPEN) {
		SYS_LOG_ERR("check handle failed \n");
		return -EPERM;
	}

	handle->rofs = offset;
	return 0;
}

static int mfile_stream_close(io_stream_t handle)
{
	int res;

	mfile_info_t *info = (mfile_info_t *)handle->data;

	res = os_mutex_lock(&info->lock, OS_FOREVER);
	if (res < 0) {
		SYS_LOG_ERR("lock failed %d \n",res);
		return res;
	}

	handle->wofs = 0;
	handle->rofs = 0;
	handle->state = STATE_CLOSE;

	os_mutex_unlock(&info->lock);
	return res;

}

static int mfile_stream_destory(io_stream_t handle)
{
	mfile_info_t *info = (mfile_info_t *)handle->data;

	mem_free(info);
	handle->data = NULL;
	return 0;
}

static int mfile_stream_init(io_stream_t handle, void *param)
{
	mfile_info_t *info = NULL;
	struct buffer_t *buffer = (struct buffer_t *)param;

	info = mem_malloc(sizeof(mfile_info_t));
	if (!info) {
		SYS_LOG_ERR(" malloc failed \n");
		return -ENOMEM;
	}

	info->buffer_base = buffer->base;
	info->length = buffer->length;

	os_mutex_init(&info->lock);

	handle->data = info;
	handle->cache_size = buffer->cache_size;	//0
	handle->total_size = 0x7FFFFFFF;//buffer->length;		
	return 0;
}

static const stream_ops_t mfile_stream_ops = {
	.init = mfile_stream_init,
	.open = mfile_stream_open,
    .read = mfile_stream_read,
    .seek = mfile_stream_seek,
    .tell = NULL,
    .write = NULL,
    .close = mfile_stream_close,
	.destroy = mfile_stream_destory,
};

io_stream_t mfile_stream_create(struct buffer_t *param)
{
	return stream_create(&mfile_stream_ops, param);
}
