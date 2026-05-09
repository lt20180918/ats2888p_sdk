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

#define CFG_PDMA_CHANNEL (10)

#define DMA_DATA_SIZE (1024)
#define BURST_TEST_DATA_SIZE (216)

#define PDMA_RELOAD_TEST_CNT (3)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

typedef struct {
	struct device *dma_dev;
	uint8_t dma_chan;
	uint8_t dma_data_width;
	bool reload_mode;
	bool burst8_mode;
	uint8_t reload_test_count;
} pdma_sample_t;


pdma_sample_t g_pdma_sample_data;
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


static void pdma_sample_handler(const struct device *dma_dev, void *user_data,
			       uint32_t channel, int status)
{
	printk("pdma handler, channel:%d, status:%d(%s)\n", channel, \
		status, (status!=0)?"hf":"tc");

	if((status == 0) || ((g_pdma_sample_data.reload_mode) && (g_pdma_sample_data.dma_data_width>1))) { 
		//tc or reload mode and width>1 too fast
		print_hex(NULL, g_dest_data, DMA_DATA_SIZE);
		if(g_pdma_sample_data.reload_mode) {
			g_pdma_sample_data.reload_test_count++;
			if(g_pdma_sample_data.reload_test_count >= PDMA_RELOAD_TEST_CNT) {
				printk("reload test exit:%d\n", g_pdma_sample_data.reload_test_count);
				dma_stop(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
				dma_free(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
			}
		}
	}
}

static void pdma_burst8_handler(const struct device *dma_dev, void *user_data,
			       uint32_t channel, int status)
{
#if 0
	printk("burst handler, channel:%d, status:%d(%s)\n", channel, \
		status, (status!=0)?"hf":"tc");
#endif

	if((status == 0) || ((g_pdma_sample_data.reload_mode) && (g_pdma_sample_data.dma_data_width>1))) { 
		//tc or reload mode and width>1 too fast
		if(g_pdma_sample_data.reload_mode) {
			g_pdma_sample_data.reload_test_count++;
			if(g_pdma_sample_data.reload_test_count >= PDMA_RELOAD_TEST_CNT) {
				dma_stop(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
				dma_free(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
			}
		}
	}
}			       


int pdma_sample_dma_init(void)
{
    struct dma_config dma_cfg;
    struct dma_block_config head_block;
	int result = 0;

	g_pdma_sample_data.dma_chan = dma_request(g_pdma_sample_data.dma_dev, CFG_PDMA_CHANNEL);
	if(g_pdma_sample_data.dma_chan < 0) {
		printk("request pdma channel(%d) fail!\n", CFG_PDMA_CHANNEL);
		return -1;
	}
	
    memset(&dma_cfg, 0, sizeof(dma_cfg));
    memset(&head_block, 0, sizeof(head_block));

	if(g_pdma_sample_data.burst8_mode == false) {
		//memory to memory, single mode
		printk("use dma channel(%d) for pdma sample!\n", g_pdma_sample_data.dma_chan);
		
		dma_cfg.dma_callback = pdma_sample_handler;
		dma_cfg.user_data = NULL;
		dma_cfg.complete_callback_en = 1;

		head_block.source_address = (unsigned int)NULL;
		head_block.dest_address = (unsigned int)NULL;
		head_block.block_size = 0;
		head_block.source_reload_en = 0;
		if(g_pdma_sample_data.reload_mode) {
			head_block.source_reload_en = 1;
		}

		dma_cfg.block_count = 0;
		dma_cfg.head_block = &head_block;
		head_block.block_size = 0;

		dma_cfg.dma_slot = 0;
		dma_cfg.channel_direction = MEMORY_TO_MEMORY;
		//dma_cfg.dest_data_size = 1;
		dma_cfg.dest_data_size = g_pdma_sample_data.dma_data_width;
		dma_cfg.source_burst_length = 1;
    	result = dma_config(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, &dma_cfg);	

		printk("reload:%d, width:%d, TRM:%s\n", head_block.source_reload_en, \
						dma_cfg.dest_data_size, \
						g_pdma_sample_data.burst8_mode?"burst":"single");		
	}else {
		//memory to peripheral, use burst8 mode
		dma_cfg.dma_callback = pdma_burst8_handler;
		dma_cfg.user_data = NULL;
		dma_cfg.complete_callback_en = 1;

		head_block.source_address = (unsigned int)NULL;
		head_block.dest_address = (unsigned int)NULL;
		head_block.block_size = 0;
		head_block.source_reload_en = 0;
		if(g_pdma_sample_data.reload_mode) {
			head_block.source_reload_en = 1;
		}

		dma_cfg.block_count = 0;
		dma_cfg.head_block = &head_block;
		head_block.block_size = 0;

		dma_cfg.dma_slot = 1; //select uart0 tx fifo
		dma_cfg.channel_direction = MEMORY_TO_PERIPHERAL;
		dma_cfg.dest_data_size = g_pdma_sample_data.dma_data_width;
		dma_cfg.source_burst_length = 0; //use burst8
		dma_cfg.dest_burst_length = 0;
    	result = dma_config(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, &dma_cfg);			
	}

	return result;
}


void pdma_init_srcdata(void)
{
	int loop;
	uint16_t* p_source = (uint16_t*)g_source_data;
	
    for(loop=0; loop<DMA_DATA_SIZE/2; loop++) {
		*p_source = loop & 0xFFFF;
		p_source++;
    }
}

void pdma_init_burstdata(void)
{
	int loop;
	char* p_source = (char*)g_source_data;
	
    for(loop=0; loop<BURST_TEST_DATA_SIZE; loop++) {
		if(loop%26 == 0) {
			*p_source = '\n';
			p_source++;
			*p_source = 'A';
		} else {
			*p_source = 'A'+loop%26;
		}
		p_source++;
    }
}

int main(void)
{
	int result;
	struct dma_status stat;

	printk("Start PDMA Test!\n");
	
	if(!g_pdma_sample_data.dma_dev) {
		g_pdma_sample_data.dma_dev = (struct device *)DEVICE_DT_GET(DMANODE);
		if (!g_pdma_sample_data.dma_dev) {
			printk("err:get pdma dev fail\n");
			return -1;
		}
	}

	//memory to memory test
	printk("Memory to Memory Test!\n");
	
	test_again = true;
	test_count = 1;
	g_pdma_sample_data.burst8_mode = false;
	
	while(test_again) {
		printk("test count: %d\n", test_count);

		switch(test_count) {
			case 1:
				g_pdma_sample_data.reload_mode=false;
				g_pdma_sample_data.dma_data_width=1;
				break;
			case 2:
				g_pdma_sample_data.reload_mode=false;
				g_pdma_sample_data.dma_data_width=2;
				break;		
			case 3:
				g_pdma_sample_data.reload_mode=false;
				g_pdma_sample_data.dma_data_width=4;
				break;				
			case 4:
				g_pdma_sample_data.reload_mode=true;
				g_pdma_sample_data.dma_data_width=1;
				g_pdma_sample_data.reload_test_count=0;
				break;			
			case 5:
				g_pdma_sample_data.reload_mode=true;
				g_pdma_sample_data.dma_data_width=2;
				g_pdma_sample_data.reload_test_count=0;
				break;		
			case 6:
				g_pdma_sample_data.reload_mode=true;
				g_pdma_sample_data.dma_data_width=4;
				g_pdma_sample_data.reload_test_count=0;
				break;						
			default:
				test_again = false;
				break;
		}

		if(!test_again) {
			printk("Memory to Memory Test OK!\n");
			break;
		}		
		
		result = pdma_sample_dma_init();
		if(result != 0) {
			printk("dma init fail!\n");
			return -1;
		}	

		memset(g_source_data, 0, DMA_DATA_SIZE);
		memset(g_dest_data, 0, DMA_DATA_SIZE);

		pdma_init_srcdata();

    	dma_reload(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, (unsigned int)(g_source_data), (unsigned int)(g_dest_data), DMA_DATA_SIZE);
    	dma_start(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);

		while(1) {
			dma_get_status(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, &stat);
			if(stat.pending_length != 0) {
				printk("pending length: %d\n", stat.pending_length);
			} else {
				break;
			}
		}

		if(!g_pdma_sample_data.reload_mode) {
			dma_stop(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
			dma_free(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
		}

		test_count++;	

		k_sleep(K_MSEC(1000));
	}

	k_sleep(K_MSEC(2000));

	//memory to peripheral test
	//printk("Memory to PERIPHERAL Burst8 Test!\n");

	test_again = true;
	test_count = 1;
	g_pdma_sample_data.burst8_mode = true;
	
	while(test_again) {
		switch(test_count) {
			case 1:
				g_pdma_sample_data.reload_mode=false;
				g_pdma_sample_data.dma_data_width=1;
				break;		
			case 2:
				g_pdma_sample_data.reload_mode=true;
				g_pdma_sample_data.dma_data_width=1;
				g_pdma_sample_data.reload_test_count=0;
				break;									
			default:
				test_again = false;
				break;
		}

		if(!test_again) {
			k_sleep(K_MSEC(1000));
			printk("Memory to PERIPHERAL Burst8 Test OK!\n");
			break;
		}		
		
		result = pdma_sample_dma_init();
		if(result != 0) {
			//printk("dma init fail!\n");
			return -1;
		}	

		pdma_init_burstdata();

    	dma_reload(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, (unsigned int)(g_source_data), 0, BURST_TEST_DATA_SIZE);
    	dma_start(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);

		while(1) {
			dma_get_status(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan, &stat);
			if(stat.pending_length != 0) {
				//printk("pending length: %d\n", stat.pending_length);
			} else {
				break;
			}
		}

		if(!g_pdma_sample_data.reload_mode) {
			dma_stop(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
			dma_free(g_pdma_sample_data.dma_dev, g_pdma_sample_data.dma_chan);
		}

		test_count++;	

		k_sleep(K_MSEC(1000));
	}

	sample_system_reboot();

	return 0;
}

