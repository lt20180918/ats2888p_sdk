/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/watchdog.h>
#include <drivers/dma_acts.h>
#include <stdbool.h>
#include <string.h>


#ifdef CONFIG_PDMA_ACTS
#define DMANODE	DT_NODELABEL(pdma0)
#else
#define DMANODE	DT_NODELABEL(vdma0)
#endif

#define CFG_VDMA_CHANNEL (0xff)

#define DMA_DATA_SIZE (256)

#define VDMA_TEST_CNT (3)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

typedef struct {
	struct device *dma_dev;
	uint8_t dma_chan;
} vdma_sample_t;


vdma_sample_t g_vdma_sample_data;
volatile bool test_again;
int test_count;

uint8_t g_source_data[DMA_DATA_SIZE];
uint8_t g_dest_data[DMA_DATA_SIZE];

static void sample_system_reboot(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));

	if (!device_is_ready(wdt)) {
		printk("%s: device not ready.\n", wdt->name);
		return;
	}

	struct wdt_timeout_cfg wdt_config = {
		/* Reset SoC when watchdog timer expires. */
		.flags = WDT_FLAG_RESET_SOC,

		/* Expire watchdog after max window */
		.window.min = 0,
		.window.max = WDT_MAX_WINDOW,
	};

	/* Set up watchdog callback. */
	wdt_config.callback = NULL;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id == -ENOTSUP) {
		printk("Watchdog flag error!\n");
		return;
	}
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return;
	}	
	
	/* Waiting for the SoC reset. */
	printk("Waiting for reset...\n");
	while(1) {
		k_sleep(K_MSEC(100));
	};
}

static int print_hex(const char* prefix, const void* data, size_t size)
{
    char  sbuf[DMA_DATA_SIZE];
    
    int  i = 0;
    int  j = 0;
    
    if (prefix != NULL) {
        while ((sbuf[j] = prefix[j]) != '\0' && (j + 6) < sizeof(sbuf)) {
            j++;
        }
    }

    for (i = 0; i < size; i++) {
        char  c1 = ((uint8_t*)data)[i] >> 4;
        char  c2 = ((uint8_t*)data)[i] & 0x0F;

        if (c1 >= 10) {
            c1 += 'a' - 10;
        } else {
            c1 += '0';
        }

        if (c2 >= 10) {
            c2 += 'a' - 10;
        } else {
            c2 += '0';
        }

        sbuf[j++] = ' ';
        sbuf[j++] = c1;
        sbuf[j++] = c2;
        
        if (((i + 1) % 16) == 0 ||
            (j + 6) >= sizeof(sbuf)) {
            sbuf[j] = '\0';
            j = 0;
            printk("%s\n",sbuf);
        }
    }


    sbuf[j++] = '\n';

    if (j > 0) {
        sbuf[j] = '\0';
        j = 0;
        printk("%s\n",sbuf);
    }

    return i;
}


static void vdma_sample_handler(const struct device *dma_dev, void *user_data,
			       uint32_t channel, int status)
{
	printk("vdma handler!\n");

	print_hex(NULL, g_dest_data, DMA_DATA_SIZE);

	test_again = true;
}


int vdma_sample_dma_init(void)
{
    struct dma_config dma_cfg;
    struct dma_block_config head_block;
	int result = 0;

	g_vdma_sample_data.dma_chan = dma_request(g_vdma_sample_data.dma_dev, CFG_VDMA_CHANNEL);
	if(g_vdma_sample_data.dma_chan < 0) {
		printk("request vdma channel(%d) fail!\n", CFG_VDMA_CHANNEL);
		return -1;
	}
	
	printk("use dma channel(%d) for vdma sample!\n", g_vdma_sample_data.dma_chan);

    memset(&dma_cfg, 0, sizeof(dma_cfg));
    memset(&head_block, 0, sizeof(head_block));

	dma_cfg.dma_callback = vdma_sample_handler;
	dma_cfg.user_data = NULL;
	dma_cfg.complete_callback_en = 1;

	head_block.source_address = (unsigned int)NULL;
	head_block.dest_address = (unsigned int)NULL;
	head_block.block_size = 0;
	head_block.source_reload_en = 0;

	dma_cfg.block_count = 0;
	dma_cfg.head_block = &head_block;
	head_block.block_size = 0;

	dma_cfg.dma_slot = 0;
	dma_cfg.channel_direction = MEMORY_TO_MEMORY;
	dma_cfg.dest_data_size = 1;
	dma_cfg.source_burst_length = 1;
    result = dma_config(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan, &dma_cfg);	

	return result;
}


void vdma_init_srcdata(void)
{
	int loop;
	
    for(loop=0; loop<DMA_DATA_SIZE; loop++) {
		g_source_data[loop] = loop & 0xFF;
    }
}


int main(void)
{
	int result;
	struct dma_status stat;
	
	if(!g_vdma_sample_data.dma_dev) {
		g_vdma_sample_data.dma_dev = (struct device *)DEVICE_DT_GET(DMANODE);
		if (!g_vdma_sample_data.dma_dev) {
			printk("err:get vdma dev fail\n");
			return -1;
		}
	}

	test_again = true;
	test_count = 1;
	
	while(test_again) {
		printk("test count: %d\n", test_count);

		result = vdma_sample_dma_init();
		if(result != 0) {
			printk("dma init fail!\n");
			return -1;
		}	

		test_again = false;
		memset(g_source_data, 0, DMA_DATA_SIZE);
		memset(g_dest_data, 0, DMA_DATA_SIZE);

		vdma_init_srcdata();

    	dma_reload(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan, (unsigned int)(g_source_data), (unsigned int)(g_dest_data), DMA_DATA_SIZE);
    	dma_start(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan);

		while(1) {
			dma_get_status(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan, &stat);
			if(stat.pending_length != 0) {
				printk("pending length: %d\n", stat.pending_length);
			} else if(!test_again){
				printk("wait for test again!\n");
			} else {
				break;
			}
		}

		dma_stop(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan);

		dma_free(g_vdma_sample_data.dma_dev, g_vdma_sample_data.dma_chan);

		test_count++;	

		if(test_count > VDMA_TEST_CNT) {
			printk("VDMA Test Finish, Exit!\n");
			break;
		}

		k_sleep(K_MSEC(1000));
	}

	sample_system_reboot();

	return 0;
}

