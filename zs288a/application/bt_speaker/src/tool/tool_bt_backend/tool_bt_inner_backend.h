/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief DAE backend interface
 */

#ifndef __TOOL_BT_INNER_BACKEND_H__
#define __TOOL_BT_INNER_BACKEND_H__

typedef enum dae_backend_type{
	DAE_BACKEND_TYPE_UNKNOWN,
	DAE_BACKEND_TYPE_MALLEUS,
} dae_backend_type_t;

typedef enum dae_iotcl_cmd{
	DAE_BACKEND_IOCTL_GET_BUFFER_ADDR,
	DAE_BACKEND_IOCTL_GET_DATA_LEN,
	DAE_BACKEND_IOCTL_GET_SAMPLE_RATE,
	DAE_BACKEND_IOCTL_GET_DATA_STATUS,
	DAE_BACKEND_IOCTL_SET_DATA_STATUS,
} dae_iotcl_cmd_t;


typedef enum dae_data_status{
	DAE_DATA_IDLE = 0,
	DAE_DATA_TRANSMITTING,
	DAE_DATA_FISHED,
	DAE_DATA_APPLIED,
} dae_data_status_t;

#define MALLEUS_DAE_PARAM_SIZE (4*1024)

struct tool_backend;

typedef void (*tool_backend_notify_cb_t)(struct tool_backend *backend, int state);

/**
 * @brief Logger backend API.
 */
struct tool_backend_api
{
	struct tool_backend * (*init)(tool_backend_notify_cb_t cb, void *init_param);
	void (*exit)(struct tool_backend *backend);
	int (*open)(struct tool_backend *backend);
	int (*read)(struct tool_backend *backend, int offset, void *buf, int size);
	int (*ioctl)(struct tool_backend *backend, int cmd, unsigned int param, int * data);
	int (*close)(struct tool_backend *backend);
};

struct tool_backend {
	struct tool_backend_api *api;
	int type;
	tool_backend_notify_cb_t cb;
};

static inline int tool_backend_get_type(struct tool_backend *backend)
{
	__ASSERT_NO_MSG(backend);

	return backend->type;
}

static inline int tool_backend_ioctl(struct tool_backend *backend, int cmd,
		unsigned int param, int * data)
{
	__ASSERT_NO_MSG(backend);

	if (backend->api->ioctl) {
		return backend->api->ioctl(backend, cmd, param, data);
	}

	return 0;
}

static inline int tool_backend_read(struct tool_backend *backend, int offset,
		void *buf, int size)
{
	__ASSERT_NO_MSG(backend);

	return backend->api->read(backend, offset, buf, size);
}

static inline int tool_backend_open(struct tool_backend *backend)
{
	__ASSERT_NO_MSG(backend);

	return backend->api->open(backend);
}

static inline int tool_backend_close(struct tool_backend *backend)
{
	__ASSERT_NO_MSG(backend);

	return backend->api->close(backend);
}

static inline void tool_backend_exit(struct tool_backend *backend)
{
	__ASSERT_NO_MSG(backend);
}

static inline int tool_backend_init(struct tool_backend *backend, int type,
		struct tool_backend_api *api,
		tool_backend_notify_cb_t cb)
{
	__ASSERT_NO_MSG(backend);

	backend->type = type;
	backend->api = api;
	backend->cb = cb;

	return 0;
}



void dae_tool_set_multi_link(void);

int dae_tool_get_audio_effect_input_sample_rate(int * sample_rate);

int dae_tool_burn_to_flash(int eq_id, int sample_rate, char *buffer_addr, int lenth );
#endif /* __TOOL_BT_INNER_BACKEND_H__ */
