/****************************************************************************
 * ramspeed/ramspeed_main.c
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include "zephyr/shell/shell.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define os_cycle_get_32(x) k_cycle_get_32(x)
#define os_msleep(x)       k_msleep(x)

#define RAMSPEED_PREFIX "RAM Speed: "

#if defined(UINTPTR_MAX) && UINTPTR_MAX > 0xFFFFFFFF
#define MEM_UNIT   uint64_t
#define ALIGN_MASK 0x7
#else
#define MEM_UNIT   uint32_t
#define ALIGN_MASK 0x3
#endif

#define COPY32                                                                                     \
    *d32 = *s32;                                                                                   \
    d32++;                                                                                         \
    s32++;
#define COPY8                                                                                      \
    *d8 = *s8;                                                                                     \
    d8++;                                                                                          \
    s8++;
#define SET32(x)                                                                                   \
    *d32 = x;                                                                                      \
    d32++;
#define SET8(x)                                                                                    \
    *d8 = x;                                                                                       \
    d8++;
#define REPEAT8(expr) expr expr expr expr expr expr expr expr

#define OPTARG_TO_VALUE(value, type, base)                                                         \
    do {                                                                                           \
        char *ptr;                                                                                 \
        value = (type)strtoul(optarg, &ptr, base);                                                 \
        if (*ptr != '\0') {                                                                        \
            printk(RAMSPEED_PREFIX "Parameter error: -%c %s\n", ch, optarg);                       \
            show_usage(argv[0]);                                                                   \
        }                                                                                          \
    } while (0)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct ramspeed_s {
    void *dest;
    const void *src;
    size_t size;
    uint8_t value;
    uint32_t repeat_num;
    bool irq_disable;
    bool allocate_rw_address;
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/****************************************************************************
 * Name: show_usage
 ****************************************************************************/

static void show_usage(const char *progname)
{
    printk("\nUsage: %s -a -r <hex-address> -w <hex-address> -s <decimal-size>"
           " -v <hex-value>[0x00] -n <decimal-repeat number>[100] -i\n",
           progname);
    printk("\nWhere:\n");
    printk("  -a allocate RW buffers on heap. Overwrites -r and -w option.\n");
    printk("  -r <hex-address> read address.\n");
    printk("  -w <hex-address> write address.\n");
    printk("  -s <decimal-size> number of memory locations (in bytes).\n");
    printk("  -v <hex-value> value to fill in memory"
           " [default value: 0x00].\n");
    printk("  -n <decimal-repeat num> number of repetitions"
           " [default value: 100].\n");
    printk("  -i turn off interrupts while testing"
           " [default value: false].\n");
}

/****************************************************************************
 * Name: parse_commandline
 ****************************************************************************/

static void parse_commandline(int argc, char **argv, struct ramspeed_s *info)
{
    int ch;

    memset(info, 0, sizeof(struct ramspeed_s));
    info->repeat_num = 100;

    if (argc < 4) {
        printk(RAMSPEED_PREFIX "Missing required arguments\n");
        show_usage(argv[0]);
    }

    while ((ch = getopt(argc, argv, "r:w:s:v:n:ia")) != -1) {
        switch (ch) {
        case 'a':
            info->allocate_rw_address = true;
            break;
        case 'r':
            OPTARG_TO_VALUE(info->src, const void *, 16);
            break;
        case 'w':
            OPTARG_TO_VALUE(info->dest, void *, 16);
            break;
        case 's':
            OPTARG_TO_VALUE(info->size, size_t, 10);
            if (info->size < 32) {
                printk(RAMSPEED_PREFIX "<size> must >= 32");
                goto out;
            }

            break;
        case 'v':
            OPTARG_TO_VALUE(info->value, uint8_t, 16);
            break;
        case 'n':
            OPTARG_TO_VALUE(info->repeat_num, uint32_t, 10);
            if (info->repeat_num == 0) {
                printk(RAMSPEED_PREFIX "<repeat number> must > 0\n");
                goto out;
            }

            break;
        case 'i':
            info->irq_disable = true;
            break;
        case '?':
            // printk(RAMSPEED_PREFIX "Unknown option: %c\n", (char)optopt);
            show_usage(argv[0]);
            break;
        }
    }

    if ((info->dest == NULL && !info->allocate_rw_address) || info->size == 0) {
        printk(RAMSPEED_PREFIX "Missing required arguments\n");
        goto out;
    } else {
        /* We need to automatically apply for memory */

        printk(RAMSPEED_PREFIX "Allocate RW buffers on heap\n");
        info->dest = malloc(info->size);
        if (info->dest == NULL) {
            printk(RAMSPEED_PREFIX "Dest Alloc Memory Failed!\n");
            goto out;
        }

        info->src = malloc(info->size);
        if (info->src == NULL) {
            printk(RAMSPEED_PREFIX "Src Alloc Memory Failed!\n");
            goto out;
        }
    }

    return;

out:
    show_usage(argv[0]);
}

/****************************************************************************
 * Name: get_timestamp
 ****************************************************************************/

static uint32_t get_timestamp(void)
{
    return os_cycle_get_32() / CONFIG_HOSC_CLK_MHZ;
}

/****************************************************************************
 * Name: get_time_elaps
 ****************************************************************************/

static uint32_t get_time_elaps(uint32_t prev_time)
{
    uint32_t act_time = get_timestamp();

    /* If there is no overflow in sys_time simple subtract */

    if (act_time >= prev_time) {
        prev_time = act_time - prev_time;
    } else {
        prev_time = UINT32_MAX / CONFIG_HOSC_CLK_MHZ - prev_time + 1;
        prev_time += act_time;
    }

    return prev_time;
}

/****************************************************************************
 * Name: internal_memcpy
 ****************************************************************************/

static void *internal_memcpy(void *dst, const void *src, size_t len)
{
    uint8_t *d8 = dst;
    const uint8_t *s8 = src;

    uintptr_t d_align = (uintptr_t)d8 & ALIGN_MASK;
    uintptr_t s_align = (uintptr_t)s8 & ALIGN_MASK;
    uint32_t *d32;
    const uint32_t *s32;

    /* Byte copy for unaligned memories */

    if (s_align != d_align) {
        while (len > 32) {
            REPEAT8(COPY8);
            REPEAT8(COPY8);
            REPEAT8(COPY8);
            REPEAT8(COPY8);
            len -= 32;
        }

        while (len) {
            COPY8;
            len--;
        }

        return dst;
    }

    /* Make the memories aligned */

    if (d_align) {
        d_align = ALIGN_MASK + 1 - d_align;
        while (d_align && len) {
            COPY8;
            d_align--;
            len--;
        }
    }

    d32 = (uint32_t *)d8;
    s32 = (uint32_t *)s8;
    while (len > 32) {
        REPEAT8(COPY32);
        len -= 32;
    }

    while (len > 4) {
        COPY32;
        len -= 4;
    }

    d8 = (uint8_t *)d32;
    s8 = (const uint8_t *)s32;
    while (len) {
        COPY8;
        len--;
    }

    return dst;
}

/****************************************************************************
 * Name: internal_memset
 ****************************************************************************/

static void internal_memset(void *dst, uint8_t v, size_t len)
{
    uint8_t *d8 = (uint8_t *)dst;
    uintptr_t d_align = (uintptr_t)d8 & ALIGN_MASK;
    uint32_t v32;
    uint32_t *d32;

    /* Make the address aligned */

    if (d_align) {
        d_align = ALIGN_MASK + 1 - d_align;
        while (d_align && len) {
            SET8(v);
            len--;
            d_align--;
        }
    }

    v32 = (uint32_t)v + ((uint32_t)v << 8) + ((uint32_t)v << 16) + ((uint32_t)v << 24);

    d32 = (uint32_t *)d8;

    while (len > 32) {
        REPEAT8(SET32(v32));
        len -= 32;
    }

    while (len > 4) {
        SET32(v32);
        len -= 4;
    }

    d8 = (uint8_t *)d32;
    while (len) {
        SET8(v);
        len--;
    }
}

/****************************************************************************
 * Name: print_rate
 ****************************************************************************/

static void print_rate(const char *name, uint64_t bytes, uint32_t cost_time)
{
    double rate;
    if (cost_time == 0) {
        printk(RAMSPEED_PREFIX "Time-consuming is too short,"
                               " please increase the <repeat number>\n");
        return;
    }

    rate = (double)bytes / 1024 / (cost_time / 1000000.0);
    printk(RAMSPEED_PREFIX "%s Rate = %.3f KB/s\t[cost: %.3f ms]\n", name, rate,
           (double)(cost_time / 1000.0f));
}

/****************************************************************************
 * Name: memcpy_speed_test
 ****************************************************************************/

static void memcpy_speed_test(void *dest, const void *src, size_t size, uint32_t repeat_cnt,
                              bool irq_disable)
{
    uint32_t start_time;
    uint32_t cost_time_system;
    uint32_t cost_time_internal;
    uint32_t cnt;
    uint32_t step;
    uint64_t total_size;
    uint32_t flags = 0;

    printk("______memcpy performance______\n");

    for (step = 32; step <= size; step <<= 1) {
        total_size = (uint64_t)step * (uint64_t)repeat_cnt;

        if (step < 1024) {
            printk("______Perform %d Bytes access ______\n", step);
        } else {
            printk("______Perform %d  KBytes access ______\n", step / 1024);
        }

        if (irq_disable) {
            flags = irq_lock();
        }

        start_time = get_timestamp();

        for (cnt = 0; cnt < repeat_cnt; cnt++) {
            memcpy(dest, src, step);
        }

        cost_time_system = get_time_elaps(start_time);

        start_time = get_timestamp();

        for (cnt = 0; cnt < repeat_cnt; cnt++) {
            internal_memcpy(dest, src, step);
        }

        cost_time_internal = get_time_elaps(start_time);

        if (irq_disable) {
            irq_unlock(flags);
        }

        print_rate("system memcpy():\t", total_size, cost_time_system);
        print_rate("internal memcpy():\t", total_size, cost_time_internal);
    }
}

/****************************************************************************
 * Name: memset_speed_test
 ****************************************************************************/

static void memset_speed_test(void *dest, uint8_t value, size_t size, uint32_t repeat_num,
                              bool irq_disable)
{
    uint32_t start_time;
    uint32_t cost_time_system;
    uint32_t cost_time_internal;
    uint32_t cnt;
    uint32_t step;
    uint64_t total_size;
    uint32_t flags = 0;

    printk("______memset performance______\n");

    for (step = 32; step <= size; step <<= 1) {
        total_size = (uint64_t)step * (uint64_t)repeat_num;

        if (step < 1024) {
            printk("______Perform %d Bytes access______\n", step);
        } else {
            printk("______Perform %d KBytes access______\n", step / 1024);
        }

        if (irq_disable) {
            flags = irq_lock();
        }

        start_time = get_timestamp();

        for (cnt = 0; cnt < repeat_num; cnt++) {
            memset(dest, value, step);
        }

        cost_time_system = get_time_elaps(start_time);

        start_time = get_timestamp();

        for (cnt = 0; cnt < repeat_num; cnt++) {
            internal_memset(dest, value, step);
        }

        cost_time_internal = get_time_elaps(start_time);

        if (irq_disable) {
            irq_unlock(flags);
        }

        print_rate("system memset():\t", total_size, cost_time_system);
        print_rate("internal memset():\t", total_size, cost_time_internal);
    }
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: ramspeed_main
 ****************************************************************************/
void test_timestamp(void)
{
    uint32_t start;
    start = get_timestamp();
    os_msleep(1000);
    printk("os_msleep(1000), actual timestamp:%d us\n", get_timestamp() - start);
}

int ramspeed_fn(struct ramspeed_s *info)
{
    struct ramspeed_s ramspeed;
    /* Print info */

    test_timestamp();

    printk(RAMSPEED_PREFIX "Write address: %p\n", info->dest);
    printk(RAMSPEED_PREFIX "Read address: %p\n", info->src);
    printk(RAMSPEED_PREFIX "Size: %zu bytes\n", info->size);
    printk(RAMSPEED_PREFIX "Value: 0x%02x\n", info->value);
    printk(RAMSPEED_PREFIX "Repeat number: %d\n", info->repeat_num);
    printk(RAMSPEED_PREFIX "Interrupts disabled: %s\n", info->irq_disable ? "true" : "false");

    memcpy(&ramspeed, info, sizeof(struct ramspeed_s));

    if (ramspeed.src != NULL) {
        memcpy_speed_test(ramspeed.dest, ramspeed.src, ramspeed.size, ramspeed.repeat_num,
                          ramspeed.irq_disable);
    }

    memset_speed_test(ramspeed.dest, ramspeed.value, ramspeed.size, ramspeed.repeat_num,
                      ramspeed.irq_disable);

    /* Check if alloc from heap? */

    if (ramspeed.allocate_rw_address) {
        free(ramspeed.dest);
        free((void *)ramspeed.src);
    }

    return 0;
}

int ramspeed_main(const struct shell *shell, size_t argc, char **argv)
{
    struct ramspeed_s ramspeed;

    parse_commandline(argc, argv, &ramspeed);

    ramspeed_fn(&ramspeed);

    return 0;
}

// ramspeed -a -s 8192 -v 0xff -n 400000
// ramspeed ramspeed -r 0x210017e8 -w 0x210027f0 -s 8192 -v 0xff -n 40000
int ramspeed_main_heap(void)
{
    struct ramspeed_s ramspeed;
    struct ramspeed_s *info = &ramspeed;

    memset(&ramspeed, 0, sizeof(struct ramspeed_s));
    info->allocate_rw_address = true;
    info->size = 8192 * 8;
    info->value = 0xff;
    info->repeat_num = 400;
    printk(RAMSPEED_PREFIX "Allocate RW buffers on heap\n");
    info->dest = malloc(info->size);
    if (info->dest == NULL) {
        printk(RAMSPEED_PREFIX "Dest Alloc Memory Failed!\n");
        goto out;
    }

    info->src = malloc(info->size);
    if (info->src == NULL) {
        printk(RAMSPEED_PREFIX "Src Alloc Memory Failed!\n");
        goto out;
    }

    ramspeed_fn(info);
out:
    return 0;
}

// ramspeed -r 0x2FF18000 -w 0x2FF1a000 -s 8192 -v 0xff -n 40000
// eagle shareram:
//  SHARE_DSP_BT_RAM (rw) : ORIGIN = 0x2FF18000, LENGTH = 0x2000
//  SHARE_DSP_CONFIG_RAM (rw) : ORIGIN = 0x2FF1A000, LENGTH = 0x400
//  SHARE_RAM (wx) : ORIGIN = 0x2FF1A400, LENGTH = 0x5c00
int ramspeed_main_shareram_eagle(void)
{
    struct ramspeed_s ramspeed;
    struct ramspeed_s *info = &ramspeed;

    memset(&ramspeed, 0, sizeof(struct ramspeed_s));
    info->src = (void *)0x2FF18000;
    info->size = 8192;
    info->dest = (void *)((size_t)info->src + info->size);
    info->value = 0xff;
    info->repeat_num = 40000;

    ramspeed_fn(info);

    return 0;
}

int ramspeed_main_btram_eagle(void)
{
    struct ramspeed_s ramspeed;
    struct ramspeed_s *info = &ramspeed;

    memset(&ramspeed, 0, sizeof(struct ramspeed_s));
    info->src = (void *)0x2FF20000;
    info->size = 8192;
    info->dest = (void *)((size_t)info->src + info->size);
    info->value = 0xff;
    info->repeat_num = 40000;

    ramspeed_fn(info);

    return 0;
}

int ramspeed_main_heap_to_shareram_eagle(void)
{
    struct ramspeed_s ramspeed;
    struct ramspeed_s *info = &ramspeed;

    memset(&ramspeed, 0, sizeof(struct ramspeed_s));
    info->size = 8192;
    info->src = malloc(info->size);
    if (info->src == NULL) {
        printk(RAMSPEED_PREFIX "Src Alloc Memory Failed!\n");
        goto out;
    }

    info->dest = (void *)0x2FF18000;
    info->value = 0xff;
    info->repeat_num = 40000;

    ramspeed_fn(info);
out:
    return 0;
}

int ramspeed_main_shareram_to_heap_eagle(void)
{
    struct ramspeed_s ramspeed;
    struct ramspeed_s *info = &ramspeed;

    memset(&ramspeed, 0, sizeof(struct ramspeed_s));
    info->src = (void *)0x2FF18000;
    info->size = 8192;
    info->dest = malloc(info->size);
    if (info->dest == NULL) {
        printk(RAMSPEED_PREFIX "Dest Alloc Memory Failed!\n");
        goto out;
    }
    info->value = 0xff;
    info->repeat_num = 40000;

    ramspeed_fn(info);
out:
    return 0;
}

int ramspeed_main_ram_eagle(const struct shell *shell, size_t argc, char **argv)
{
    if (argc < 2) {
        printk("\nUsage: ramspeed test_ram_e [0/1/2/3/4]\n");
        printk("\nWhere:\n");
        printk("  0 src/dest:heap[sram].\n");
        printk("  1 src/dest:shareram.\n");
        printk("  2 src/dest:btram.\n");
        printk("  3 src:heap[sram]->dest:shareram.\n");
        printk("  4 src:shareram->dest:heap[sram].\n");
        return 0;
    }

    if (!strcmp(argv[1], "0")) {
        ramspeed_main_heap();
    } else if (!strcmp(argv[1], "1")) {
        ramspeed_main_shareram_eagle();
    } else if (!strcmp(argv[1], "2")) {
        ramspeed_main_btram_eagle();
    } else if (!strcmp(argv[1], "3")) {
        ramspeed_main_heap_to_shareram_eagle();
    } else if (!strcmp(argv[1], "4")) {
        ramspeed_main_shareram_to_heap_eagle();
    } else {
        printk(RAMSPEED_PREFIX "Unknown option:%s\n", argv[1]);
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
    ramspeed_cmd, SHELL_CMD(test, NULL, "ramspeed", ramspeed_main),
    SHELL_CMD(test_ram_e, NULL, "ram test for eagle, cmd: ramspeed test_ram_e [0/1/2/3/4] ",
              ramspeed_main_ram_eagle), );

SHELL_CMD_REGISTER(ramspeed, &ramspeed_cmd, "ramspeed", NULL);
