#ifndef __ACTDBG_STREAM_PORT_H
#define __ACTDBG_STREAM_PORT_H

#include <stdio.h>
#include <stdlib.h>
#include "actdbg_backend.h"
#include "actdbg_def.h"

#define ACTDBG_STREAM_NUM  (CONFIG_ACTDBG_STREAM_NUM)

typedef int (*actdbg_stream_cb)(uint8_t *data, uint32_t len);
struct actdbg_streamdev_reg {
    char *name;
    char *type_name;
	actdbg_stream_cb stream_cb;
};

/* out api, user can register stgdev */
int actdbg_stream_register(struct actdbg_streamdev_reg *streamdev_reg);
int actdbg_stream_unregister(struct actdbg_streamdev_reg *streamdev_reg);

int actdbg_stream_output(actdbg_backend_t *handle, uint8_t *data, uint32_t len);


void stream_init(struct actdbg_streamdev_reg *streamdev_reg, char *name, char *type_name, actdbg_stream_cb stream_cb);

#endif