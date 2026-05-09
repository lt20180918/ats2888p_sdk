#include <stdint.h>
#include "components.h"

/* stream init */
void stream_init(struct actdbg_streamdev_reg *streamdev_reg, char *name, char *type_name, actdbg_stream_cb stream_cb)
{
    if (!streamdev_reg) {
        return;
    }
    streamdev_reg->name = name;	/* actlog */
    streamdev_reg->type_name = type_name; /* uart */
    streamdev_reg->stream_cb = stream_cb;
    int ret = actdbg_stream_register(streamdev_reg);
    if (ret < 0) {
        CONFIG_ACTDBG_PRINTK("stream 0x%p init failed %d\n", streamdev_reg, ret);
    }
}

/* stream release */
void stream_release(struct actdbg_streamdev_reg *streamdev_reg)
{
    if (!streamdev_reg) {
        return;
    }
    int ret = actdbg_stream_unregister(streamdev_reg);
    if (ret < 0) {
        CONFIG_ACTDBG_PRINTK("stream 0x%p release failed %d\n", streamdev_reg, ret);
        return;
    }
    memset(streamdev_reg, 0, sizeof(struct actdbg_streamdev_reg));
}