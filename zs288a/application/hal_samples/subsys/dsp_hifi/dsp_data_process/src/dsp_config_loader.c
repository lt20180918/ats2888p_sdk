#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include <string.h>
#include "dsp_test_inner.h"

#undef mem_malloc
#undef mem_free
#define mem_malloc k_malloc
#define mem_free k_free

#define CONFIG_BIN_SIZE 4096

#define CONFIG_MAGIC 0x44535043  // "DSPC"

//16B
struct config_header {
    uint32_t magic;
    uint16_t version;
    uint16_t header_size;
    uint32_t config_size;
    uint8_t num_inputs;
    uint8_t num_outputs;
    uint8_t num_exports;
    uint8_t reserved;
} __packed;

struct input_channel_config {
    uint8_t ch;
    uint16_t format;
    uint16_t params;
    uint32_t frame_size;
    uint32_t sample_rate;
    char filename[64];
} __packed;

struct output_channel_config {
    uint8_t ch;
    uint16_t format;
    uint16_t params;
    uint32_t frame_size;
    uint32_t sample_rate;
    char filename[64];
} __packed;

struct export_channel_config {
    uint8_t exp_ch;
    uint8_t src_ch;
    uint8_t is_input;
    uint16_t export_mode;
    uint16_t frame_size;
    char filename[64];
} __packed;

int configure_input_channel_from_config(struct input_channel_config *cfg)
{
    dsp_input_config_param_t param;

    uint16_t sample_bits = cfg->params & 0x3F;
    uint16_t channels = (cfg->params >> 6) & 0x03;
    uint16_t stream_type = (cfg->params >> 8) & 0x0F;
    uint16_t sub_format = (cfg->params >> 12) & 0x03;

    memset(&param, 0, sizeof(param));
    param.ch = cfg->ch;
    param.channels = channels;
    param.frame_size = cfg->frame_size;
    param.sample_rate = cfg->sample_rate;
    param.sample_bits = sample_bits;
    param.format = cfg->format;
    param.stream_type = stream_type;
    param.sub_format = sub_format;

    return configure_input_channel(&param, cfg->filename);
}

int configure_output_channel_from_config(struct output_channel_config *cfg)
{
    dsp_output_config_param_t param;

    uint16_t sample_bits = cfg->params & 0x3F;
    uint16_t channels = (cfg->params >> 6) & 0x03;
    uint16_t stream_type = (cfg->params >> 8) & 0x0F;
    uint16_t sub_format = (cfg->params >> 12) & 0x03;

    memset(&param, 0, sizeof(param));
    param.ch = cfg->ch;
    param.channels = channels;
    param.frame_size = cfg->frame_size;
    param.sample_rate = cfg->sample_rate;
    param.sample_bits = sample_bits;
    param.format = cfg->format;
    param.stream_type = stream_type;
    param.sub_format = sub_format;


    return configure_output_channel(&param, cfg->filename);
}

int apply_dsp_config(struct config_header *header, uint8_t *config_data)
{
    uint8_t *ptr = config_data;
    int ret;

    for (int i = 0; i < header->num_inputs; i++) {
        struct input_channel_config *input_cfg = (struct input_channel_config*)ptr;

        ret = configure_input_channel_from_config(input_cfg);
        if (ret != 0) {
            printk("[ERR] input apply config failed:%d : %d", input_cfg->ch, ret);
            return ret;
        }

        ptr += sizeof(struct input_channel_config);
    }

    for (int i = 0; i < header->num_outputs; i++) {
        struct output_channel_config *output_cfg = (struct output_channel_config*)ptr;

        ret = configure_output_channel_from_config(output_cfg);
        if (ret != 0) {
            printk("[ERR] output apply config failed:%d : %d", output_cfg->ch, ret);
            return ret;
        }

        ptr += sizeof(struct output_channel_config);
    }

    return 0;
}

int load_dsp_config(const char *filename)
{
    struct fs_file_t file;
    int ret;
	char path[64] = {0};
	static uint8_t *config_buffer;

    snprintk(path, sizeof(path), "%s/%s", disk_get_mount_point(), filename);

	fs_file_t_init(&file);
    ret = fs_open(&file, path, FS_O_READ);
    if (ret < 0) {
        printk("[ERR] file open failed: %s:%d", path, ret);
        return -EIO;
    }

    struct config_header header;
    ret = fs_read(&file, &header, sizeof(header));
    if (ret != sizeof(header)) {
        printk("header size err: %d\n", ret);
        fs_close(&file);
        return -EIO;
    }

    if (header.magic != CONFIG_MAGIC) {
        printk("magic err: 0x%08X\n", header.magic);
        fs_close(&file);
        return -EIO;
    }

    if (header.header_size != sizeof(header)) {
        printk("header size err: 0x%08X\n", header.header_size);
        fs_close(&file);
        return -EIO;
    }

	config_buffer = mem_malloc(CONFIG_BIN_SIZE);
	if (!config_buffer){
		printk("malloc config buffer failed\n");
		fs_close(&file);
		return -ENOMEM;
	}

    if (header.config_size > CONFIG_BIN_SIZE) {
        printk("congit size too big: %u > %zu\n", header.config_size, CONFIG_BIN_SIZE);
        fs_close(&file);
		mem_free(config_buffer);
        return -EIO;
    }

    ret = fs_read(&file, config_buffer, header.config_size - sizeof(header));
    if (ret != (header.config_size - sizeof(header))) {
        printk("read config err: %d != %u\n", ret, header.config_size - sizeof(header));
        fs_close(&file);
        return -EIO;
    }

    fs_close(&file);

    printk("load config ok\n input channels:%u\n output channels: %u\n export channels:%u\n",
           header.num_inputs, header.num_outputs, header.num_exports);

    ret = apply_dsp_config(&header, config_buffer);

	mem_free(config_buffer);

	return ret;
}
