#include <audio_system.h>
#include <media_player.h>
#include <buffer_stream.h>
#include <ringbuff_stream.h>
#include <media_mem.h>
#include <dsp_hal.h>
#include <media_effect.h>

void media_tool_init(aadt_session_set_t* session_set, media_player_t *player, int stream_type)
{
#ifdef CONFIG_TOOL

	uint32_t al_tool_caches[4];

	void *recv_cache;
	uint32_t recv_cache_size;
	struct acts_ringbuf *ringbuf_recv_cache;
	void *send_cache;
	uint32_t send_cache_size;
	struct acts_ringbuf *ringbuf_send_cache;
	void *system_cmd;
	uint32_t system_cmd_size;
	struct acts_ringbuf *ringbuf_system_cmd;

	struct acts_ringbuf *dump_rb;

	struct al_tool_burn_bin_context *burn_bin_ctx;

	recv_cache = media_mem_get_cache_pool(AL_TOOL_RX_CACHE, stream_type);
	recv_cache_size = media_mem_get_cache_pool_size(AL_TOOL_RX_CACHE, stream_type);
	ringbuf_recv_cache = (struct acts_ringbuf *) dsp_session_buf_init(0, recv_cache, recv_cache_size);

	send_cache = media_mem_get_cache_pool(AL_TOOL_TX_CACHE, stream_type);
	send_cache_size = media_mem_get_cache_pool_size(AL_TOOL_TX_CACHE, stream_type);
	ringbuf_send_cache = (struct acts_ringbuf *) dsp_session_buf_init(0, send_cache, send_cache_size);

	system_cmd = media_mem_get_cache_pool(AL_TOOL_SYSTEM_CMD, stream_type);
	system_cmd_size = media_mem_get_cache_pool_size(AL_TOOL_SYSTEM_CMD, stream_type);
	ringbuf_system_cmd = (struct acts_ringbuf *) dsp_session_buf_init(0, system_cmd, system_cmd_size);

	burn_bin_ctx = media_mem_get_cache_pool(AL_TOOL_BURN_BIN_CTX, stream_type);

	burn_bin_ctx->support_burn_bin = 1;

	al_tool_caches[0] = (uint32_t)ringbuf_recv_cache;
	al_tool_caches[1] = (uint32_t)ringbuf_send_cache;
	al_tool_caches[2] = (uint32_t)ringbuf_system_cmd;
	al_tool_caches[3] = (uint32_t)burn_bin_ctx;

	//media_player_set_al_tool(player, al_tool_caches, sizeof(al_tool_caches));

	session_set->recv_cache_session = ringbuf_recv_cache;
	session_set->send_cache_session = ringbuf_send_cache;
	session_set->system_cmd_session = ringbuf_system_cmd;
	session_set->burn_bin_context = burn_bin_ctx;

	/*DUMP BY PC TOOL*/
	{
		char *dumpbuf;
		int32_t buffer_size;
		dumpbuf = media_mem_get_cache_pool(NEW_DEBUG_DUMP_BUF, stream_type);
		buffer_size = media_mem_get_cache_pool_size(NEW_DEBUG_DUMP_BUF, stream_type);
		dump_rb = (struct acts_ringbuf *) dsp_session_buf_init(0, dumpbuf, buffer_size);
		media_player_dump_data(player, 0, NULL, (struct acts_ringbuf **)dump_rb);
		session_set->dump_rb_session = dump_rb;
	}

	extern void tool_config_cache(struct acts_ringbuf * rx_cache, struct acts_ringbuf * tx_cache,
			struct acts_ringbuf * dump_cache, struct al_tool_burn_bin_context *burn_bin_context);
	tool_config_cache(ringbuf_recv_cache, ringbuf_send_cache, dump_rb, burn_bin_ctx);

#endif
}

void media_tool_exit(aadt_session_set_t* session_set)
{
#ifdef CONFIG_TOOL

	extern void tool_config_cache(struct acts_ringbuf * rx_cache, struct acts_ringbuf * tx_cache,
			struct acts_ringbuf * dump_cache, struct al_tool_burn_bin_context *burn_bin_context);
	tool_config_cache(NULL, NULL, NULL, NULL);
	if (session_set->recv_cache_session) {
		dsp_session_buf_destroy((struct dsp_session_buf *)session_set->recv_cache_session);
		session_set->recv_cache_session = NULL;
	}
	if (session_set->send_cache_session) {
		dsp_session_buf_destroy((struct dsp_session_buf *)session_set->send_cache_session);
		session_set->send_cache_session = NULL;
	}
	if (session_set->system_cmd_session) {
		dsp_session_buf_destroy((struct dsp_session_buf *)session_set->system_cmd_session);
		session_set->system_cmd_session = NULL;
	}
	if (session_set->dump_rb_session) {
		dsp_session_buf_destroy((struct dsp_session_buf *)session_set->dump_rb_session);
		session_set->dump_rb_session = NULL;
	}
	
#endif
}


