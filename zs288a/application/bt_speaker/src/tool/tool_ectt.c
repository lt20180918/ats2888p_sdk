#include <misc/util.h>
#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>
#include <media_player.h>
#include "tool_app_inner.h"
#include <logging/sys_log.h>
#define ACT_LOG_MODEL_ID ALF_MODEL_TOOL_ECTT

#define ECTT_TRANSFER_SIZE (1024)
#define ECTT_MODSEL_COUNT (20)

//#define CONFIG_DUMP_TO_FILE    1

enum ECTT_status {
	ECTT_INIT = 0,
	ECTT_START = 1,
	ECTT_STOP = 2,
};

struct ECTT_transfer {
	uint16_t mod;
	uint16_t size;
	uint8_t  data[0];
};

struct ECTT_modsel {
	uint8_t bSelArray[ECTT_MODSEL_COUNT];
};

struct ETCC_data {
	/* etcc tool state */
	uint8_t status;
	uint16_t sample_rate;
	struct ECTT_modsel modsel;

	/* dsp session */
	struct dsp_session_buf *bufs[ECTT_MODSEL_COUNT];
#ifdef CONFIG_DUMP_TO_FILE
	io_stream_t file_stream[ECTT_MODSEL_COUNT];
#endif
	/* etcc stub_ext_param_t's rw_buffer */
	char *stub_rwbuf;
	size_t stub_rwbuf_len;
};

static struct ETCC_data etcc_data;
static char ectt_backstore[ECTT_MODSEL_COUNT * ECTT_TRANSFER_SIZE * 2];

static void etcc_cleanup(struct ETCC_data *data);
static void *realloc_ectt_stub_parambuf(size_t size);
static void free_ectt_stub_parambuf(void);

static int etcc_init(struct ETCC_data *data)
{
	memset(data, 0, sizeof(*data));
	data->sample_rate = 16000;
	data->status = ECTT_INIT;

	/* must not less than one transfer size*/
	if (!realloc_ectt_stub_parambuf(sizeof(struct ECTT_transfer) + ECTT_TRANSFER_SIZE)) {
		return -ENOMEM;
	}

	return 0;
}

static void etcc_cleanup(struct ETCC_data *data)
{
	media_player_t * dump_player = NULL;
	for (int i = 0; i < ECTT_MODSEL_COUNT; i++) {
		if (data->bufs[i]) {
			media_player_dump_data(dump_player, i, false, NULL, 0);
			data->bufs[i] = NULL;
		}
	}

	free_ectt_stub_parambuf();
}

static void *realloc_ectt_stub_parambuf(size_t size)
{
	size_t rwbuf_len = sizeof(stub_ext_cmd_t) + size + 2; /* 2 bytes checksum */
	if (etcc_data.stub_rwbuf_len >= rwbuf_len)
		return etcc_data.stub_rwbuf;

	size_t new_len = ROUND_UP(rwbuf_len, 1024);
	char *new_buf = malloc(new_len);
	if (new_buf == NULL)
		return NULL;

	if (etcc_data.stub_rwbuf)
		free(etcc_data.stub_rwbuf);

	etcc_data.stub_rwbuf = new_buf;
	etcc_data.stub_rwbuf_len = new_len;

	return etcc_data.stub_rwbuf;
}

static void free_ectt_stub_parambuf(void)
{
	if (etcc_data.stub_rwbuf)
		free(etcc_data.stub_rwbuf);

	etcc_data.stub_rwbuf_len = 0;
}

static int ectt_stub_read(unsigned short opcode, void *buf, size_t size)
{
	stub_ext_param_t param = { .opcode = opcode, .payload_len = 0, };
	int ret = 0;

	/* allocate stub param rw_buffer */
	param.rw_buffer = realloc_ectt_stub_parambuf(size);
	if (param.rw_buffer == NULL) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_read__MALLOC_STUB_RW_BUFFE, 0);
		return -ENOMEM;
	}

	/* send read request */
	ret = stub_ext_write(tool_stub_dev_get(), &param);
	if (ret) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_read__READ_REQUEST_FAILEDN, 0);
		return ret;
	}

	/* receive data */
	param.payload_len = size;
	ret = stub_ext_read(tool_stub_dev_get(), &param);
	if (ret) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_read__READ_DATA_FAILEDN, 0);
		return ret;
	}

	memcpy(buf, &param.rw_buffer[6], size);

	/* send ack */
	param.opcode = STUB_CMD_ECTT_ACK;
	param.payload_len = 0;
	ret = stub_ext_write(tool_stub_dev_get(), &param);
	if (ret) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_read__WRITE_ACK_FAILEDN, 0);
		return ret;
	}

	return 0;
}

/* For a data transfer (size > 0 && modesel >= 0), assume buf is a dsp session buffer */
static int ectt_stub_write(unsigned short opcode, const void *buf, size_t size, int modesel)
{
	size_t ext_size = (modesel >= 0) ? sizeof(struct ECTT_transfer)  : 0;
	stub_ext_param_t param = { .opcode = opcode, .payload_len = size + ext_size, };
	int ret = 0;

	/* allocate stub param rw_buffer */
	param.rw_buffer = realloc_ectt_stub_parambuf(size + ext_size);
	if (param.rw_buffer == NULL) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_write__MALLOC_STUB_RW_BUFFE, 0);
		return -ENOMEM;
	}

	if (size > 0) {
		if (modesel >= 0) {
			struct ECTT_transfer *transfer = (struct ECTT_transfer *)&param.rw_buffer[6];
			transfer->mod = (uint16_t)modesel;
			transfer->size = size;
			ret = dsp_session_buf_read((void *)buf, transfer->data, size);
			if (ret != size) {
				ACT_LOG_ID_ERR(ALF_STR_ectt_stub_write__NO_ENOUGH_DATAN, 0);
				return ret;
			}
		} else {
			memcpy(&param.rw_buffer[6], buf, size);
		}
	}

	/* send data */
	ret = stub_ext_write(tool_stub_dev_get(), &param);
	if (ret) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_write__WRITE_DATA_FAILEDN, 0);
		return ret;
	}

	/* receive ack (timeout has already added in stub driver) */
	param.payload_len = 0;
	ret = stub_ext_read(tool_stub_dev_get(), &param);
	if (ret) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_write__READ_ACK_FAILEDN, 0);
		return ret;
	}

	if (sys_get_be16(&param.rw_buffer[1]) != STUB_CMD_ECTT_ACK) {
		ACT_LOG_ID_ERR(ALF_STR_ectt_stub_write__INVALID_ACK_0X02XN, 1, sys_get_be16(&param.rw_buffer[1]));
		return -EINVAL;
	}

	return 0;
}

static int get_status(uint8_t *status)
{
	if (ectt_stub_read(STUB_CMD_ECTT_GET_STATUS, status, sizeof(*status)))
		return -EIO;

	return 0;
}

static int get_modsel(struct ECTT_modsel *modsel)
{
	uint8_t flag = 0;

	if (ectt_stub_read(STUB_CMD_ECTT_GET_MODSEL_FLAG, &flag, sizeof(flag)))
		return -EIO;

	if (!flag)
		return 0;

	if (ectt_stub_read(STUB_CMD_ECTT_GET_MODSEL_VALUE, modsel, sizeof(*modsel)))
		return -EIO;

	return 0;
}

#ifdef CONFIG_DUMP_TO_FILE
static io_stream_t open_file_stream(int i)
{
	io_stream_t stream = NULL;
	char file_name[8];

	snprintf(file_name,sizeof(file_name),"%d.dat",i);

	stream = stream_create(TYPE_FILE_STREAM, file_name);

	if (!stream) {
		return stream;
	}

	if(stream_open(stream, MODE_OUT)){
		stream_destroy(stream);
		stream = NULL;
	}
	ACT_LOG_ID_INF(ALF_STR_open_file_stream__OPEN_FILE_STREAM_08X, 2,stream, i);
	return stream;
}

static int close_file_stream(io_stream_t handle)
{
	if (handle) {
		stream_close(handle);
		stream_destroy(handle);
	}
}

#endif


static int start_upload_data(struct ETCC_data *data)
{
	media_player_t * dump_player = media_player_get_current_dumpable_player();
	void *debug_buff = NULL;
	if (get_modsel(&etcc_data.modsel)) {
		ACT_LOG_ID_ERR(ALF_STR_start_upload_data__FAIL_TO_GET_ETCC_MOD, 0);
		return -EIO;
	}

	dump_player = media_player_get_current_dumpable_player();
	if (!dump_player) {
		ACT_LOG_ID_ERR(ALF_STR_start_upload_data__FAIL_TO_GET_MEDIA_DU, 0);
		return -ESRCH;
	}

	for (int i = 0; i < ECTT_MODSEL_COUNT; i++) {
		if (data->modsel.bSelArray[i] && !data->bufs[i]) {
			debug_buff = ectt_backstore + i * ECTT_TRANSFER_SIZE * 2;
			data->bufs[i] = (struct dsp_session_buf *)media_player_dump_data(dump_player,
													i, true, debug_buff, ECTT_TRANSFER_SIZE * 2);
		#ifdef CONFIG_DUMP_TO_FILE
			data->file_stream[i] = open_file_stream(i);
		#endif
			ACT_LOG_ID_INF(ALF_STR_start_upload_data__DATA_TAG_D_DEBUG_ENA, 2,i,data->bufs[i]);
		} else if (data->bufs[i]) {
			ACT_LOG_ID_INF(ALF_STR_start_upload_data__DATA_TAG_D_DEBUG_DIS, 1,i);
			media_player_dump_data(dump_player, i, false, NULL, 0);
			data->bufs[i] = NULL;
		#ifdef CONFIG_DUMP_TO_FILE
			close_file_stream(data->file_stream[i]);
			data->file_stream[i] = NULL;
		#endif

		}
	}

	return 0;
}

static int upload_data(struct ETCC_data *data)
{
	bool has_upload;
	int ret, len = 0;

	do {
		has_upload = false;

		for (int i = 0; i < ECTT_MODSEL_COUNT; i++) {
			if (!data->modsel.bSelArray[i] ||
				dsp_session_buf_length(data->bufs[i]) < ECTT_TRANSFER_SIZE)
				continue;

		#ifdef CONFIG_DUMP_TO_FILE
			ret = dsp_session_buf_read_to_stream(
						data->bufs[i], data->file_stream[i],
						ECTT_TRANSFER_SIZE, stream_write);
		#else
			ret = ectt_stub_write(STUB_CMD_ECTT_UPLOAD_DATA, data->bufs[i], ECTT_TRANSFER_SIZE, i);
		#endif

			if (ret <= 0)
				return -EIO;

			len += ECTT_TRANSFER_SIZE;
			has_upload = true;
		}
	} while (has_upload);

	return len;
}

static int stop_upload_data(struct ETCC_data *data)
{
	for (int i = 0; i < ECTT_MODSEL_COUNT; i++) {
		if (data->bufs[i]) {
			ACT_LOG_ID_INF(ALF_STR_stop_upload_data__STOP_DUMP_DATA_DATA_, 2, i, data->bufs[i]);
			media_player_dump_data(NULL, i, false, NULL, 0);
			data->bufs[i] = NULL;
		}

	#ifdef CONFIG_DUMP_TO_FILE
		if (data->file_stream[i]) {
			ACT_LOG_ID_INF(ALF_STR_stop_upload_data__CLOSE_FILE_STREAM_D_, 2,i ,data->file_stream[i]);
			close_file_stream(data->file_stream[i]);
		}
	#endif
	}

	return ectt_stub_write(STUB_CMD_ECTT_STOP_UPLOAD, NULL, 0, -1);
}

static int upload_samplerate(uint32_t sample_rate)
{
	return ectt_stub_write(STUB_CMD_ECTT_UPLOAD_SAMPLERATE, &sample_rate, sizeof(sample_rate), -1);
}

void tool_ectt_loop(void)
{
	if (etcc_init(&etcc_data)) {
		ACT_LOG_ID_ERR(ALF_STR_tool_ectt_loop__ETCC_INIT_FAILEDN, 0);
		return;
	}

	/* upload sample rate once */
	if (upload_samplerate(etcc_data.sample_rate)) {
		ACT_LOG_ID_ERR(ALF_STR_tool_ectt_loop__FAIL_TO_UPLOAD_SAMPL, 0);
		goto out_cleanup;
	}

	uint8_t last_status = etcc_data.status;
	int last_upload = 0;

	ACT_LOG_ID_INF(ALF_STR_tool_ectt_loop__ETCC_INITIAL_STATUS_, 1, etcc_data.status);

	do {
		/* polling status */
		if (get_status(&etcc_data.status)) {
			ACT_LOG_ID_ERR(ALF_STR_tool_ectt_loop__FAIL_TO_GET_ETCC_STA, 0);
			break;
		}

		if (etcc_data.status != last_status)
			ACT_LOG_ID_INF(ALF_STR_tool_ectt_loop__ETCC_STATUS__UN, 1, etcc_data.status);

		switch (etcc_data.status) {
		case ECTT_START: /* start */
			if (last_status != etcc_data.status)
				start_upload_data(&etcc_data);
			last_upload = upload_data(&etcc_data);
			break;
		case ECTT_STOP: /* stop */
			if (last_status != etcc_data.status)
				stop_upload_data(&etcc_data);
			break;
		default:
			break;
		}

		last_status = etcc_data.status;
		if (last_status != ECTT_START || last_upload == 0)
			os_sleep(10);
	} while (true);

out_cleanup:
	etcc_cleanup(&etcc_data);
}
