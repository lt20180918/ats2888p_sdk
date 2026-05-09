/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/drivers/uart.h>

#include "minIni.h"
#include "log_storage.h"

#include "usbh_core.h"
#include "usbh_cdc_acm.h"
#include "chry_ringbuffer.h"

#ifdef CONFIG_CHERRYUSB_HOST_FTDI
#include "usbh_ftdi.h"
#endif

#if defined CONFIG_SOC_FALCON
#define UART_DEVICE_NAME DEVICE_DT_NAME(DT_NODELABEL(uart3))
#elif defined CONFIG_SOC_EAGLE
#define UART_DEVICE_NAME DEVICE_DT_NAME(DT_NODELABEL(uart2))
#else
#define UART_DEVICE_NAME DEVICE_DT_NAME(DT_NODELABEL(uart3))
#endif

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types"

chry_ringbuffer_t ring_buf;
uint32_t ring_buf_pool[4096];

static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {
    .type = FS_FATFS,
    .fs_data = &fat_fs,
    .mnt_point = "/SD:",
};

#define CFG_FILE_NAME "/SD:/cfg.ini"
static const char *disk_mount_pt = "/SD:";
static bool mount_flag = false;

struct cdc_ops {
    void *handle;
    int (*p_set_line_coding)(void *, struct cdc_line_coding *line_coding);
    int (*p_bulk_in_transfer)(void *, uint8_t *buffer, uint32_t buflen, uint32_t timeout);
    int (*p_bulk_out_transfer)(void *, uint8_t *buffer, uint32_t buflen, uint32_t timeout);
    uint32_t skip_in_bytes;
} g_cdc_driver;

struct cdc_line_coding g_line_coding;
struct log_file_config g_log_config;
struct uart_config g_uart_config;

static void get_uart_cfg(struct uart_config *cfg)
{
    struct cdc_line_coding default_cfg = {
        .dwDTERate = 115200, .bCharFormat = 1, .bDataBits = 8, .bParityType = 0};
    uint8_t bDataBits;

    if (ini_hassection("Uart", CFG_FILE_NAME)) {
        printk("Found Uart CFG\r\n");
    } else {
        printk("No Uart CFG, Use Default CFG\r\n");
    }

    cfg->baudrate = ini_getl("Uart", "BaudRate", default_cfg.dwDTERate, CFG_FILE_NAME);
    cfg->parity = ini_getl("Uart", "ParityType", default_cfg.bParityType, CFG_FILE_NAME);

    bDataBits = ini_getl("Uart", "DataBits", default_cfg.bDataBits, CFG_FILE_NAME);
    if (bDataBits >= 5 && bDataBits <= 9) {
        cfg->data_bits = bDataBits - 5;
    } else {
        cfg->data_bits = UART_CFG_DATA_BITS_8;
    }
    cfg->stop_bits = UART_CFG_STOP_BITS_1;

    printk("\tbaudrate: %d\r\n", cfg->baudrate);
    printk("\tstop_bits: %d\r\n", cfg->stop_bits);
    printk("\tdata_bits: %d\r\n", cfg->data_bits);
    printk("\tparity: %d\r\n", cfg->parity);
}

static void get_cdc_cfg(struct cdc_line_coding *cfg)
{
    struct cdc_line_coding default_cfg = {
        .dwDTERate = 115200, .bCharFormat = 1, .bDataBits = 8, .bParityType = 0};

    if (ini_hassection("CDC", CFG_FILE_NAME)) {
        printk("Found CDC CFG\r\n");
    } else {
        printk("No CDC CFG, Use Default CFG\r\n");
    }

    cfg->dwDTERate = ini_getl("CDC", "BaudRate", default_cfg.dwDTERate, CFG_FILE_NAME);
    cfg->bCharFormat = ini_getl("CDC", "CharFormat", default_cfg.bCharFormat, CFG_FILE_NAME);
    cfg->bDataBits = ini_getl("CDC", "DataBits", default_cfg.bDataBits, CFG_FILE_NAME);
    cfg->bParityType = ini_getl("CDC", "ParityType", default_cfg.bParityType, CFG_FILE_NAME);

    printk("\tBuadRate: %d\r\n", cfg->dwDTERate);
    printk("\tCharFormat: %d\r\n", cfg->bCharFormat);
    printk("\tDataBits: %d\r\n", cfg->bDataBits);
    printk("\tParityType: %d\r\n", cfg->bParityType);
}

static void get_log_file_cfg(log_file_cfg_t cfg)
{
    char dir[30];
    if (ini_hassection("Log", CFG_FILE_NAME)) {
        printk("Found Log CFG\r\n");
    } else {
        printk("No Log CFG, Use Default CFG\r\n");
    }

    int max_size_k = ini_getl("Log", "MaxSizeKB", 512, CFG_FILE_NAME);
    int file_num = ini_getl("Log", "FileNum", 1024, CFG_FILE_NAME);
    ini_gets("Log", "Dir", "log", dir, sizeof(dir), CFG_FILE_NAME);
    cfg->max_size = max_size_k * 1024;
    cfg->rotate_num = file_num;
    // snprintf(cfg->filename, NAME_MAX, "/SD:/%s/n", dir);
    snprintf(cfg->filename, NAME_MAX, "/SD:/log");

    printk("\tSingle File Size: %dKB\r\n", cfg->max_size / 1024);
    printk("\tFile Nums: %d\r\n", cfg->rotate_num);
    printk("\tLog File Name: %s\r\n", cfg->filename);
}

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t cdc_buffer[64];
static void usbh_cdc_acm_thread(void *argument)
{
    struct cdc_ops *ops = (struct cdc_ops *)argument;
    int read_len;
    int write_len;
    ops->p_set_line_coding(ops->handle, &g_line_coding);

    while (1) {
        read_len = ops->p_bulk_in_transfer(ops->handle, cdc_buffer, 64, USB_OSAL_WAITING_FOREVER);
        // log_storage_write(log_f, cdc_buffer, read_len);
        read_len = (read_len >= ops->skip_in_bytes) ? (read_len - ops->skip_in_bytes) : 0;
        if (read_len > 0) {
            write_len = chry_ringbuffer_write(&ring_buf, cdc_buffer + ops->skip_in_bytes, read_len);
        }
        // if (write_len < read_len) {
        //     printk("usb cdc loss %d bytes\r\n");
        // }
    }
}

usb_osal_thread_t acm_th;
void usbh_cdc_acm_run(struct usbh_cdc_acm *cdc_acm_class)
{
    g_cdc_driver.handle = cdc_acm_class;
    g_cdc_driver.p_set_line_coding = usbh_cdc_acm_set_line_coding;
    g_cdc_driver.p_bulk_in_transfer = usbh_cdc_acm_bulk_in_transfer;
    g_cdc_driver.p_bulk_out_transfer = usbh_cdc_acm_bulk_out_transfer;
    g_cdc_driver.skip_in_bytes = 0;
    acm_th = usb_osal_thread_create("usbh_cdc", 2048, CONFIG_USBHOST_PSC_PRIO + 1,
                                    usbh_cdc_acm_thread, &g_cdc_driver);
}

void usbh_cdc_acm_stop(struct usbh_cdc_acm *cdc_acm_class)
{
    usb_osal_thread_delete(acm_th);
}

#ifdef CONFIG_CHERRYUSB_HOST_FTDI
void usbh_ftdi_run(struct usbh_ftdi *ftdi_class)
{
    g_cdc_driver.handle = ftdi_class;
    g_cdc_driver.p_set_line_coding = usbh_ftdi_set_line_coding;
    g_cdc_driver.p_bulk_in_transfer = usbh_ftdi_bulk_in_transfer;
    g_cdc_driver.p_bulk_out_transfer = usbh_ftdi_bulk_out_transfer;
    g_cdc_driver.skip_in_bytes = 2;
    acm_th = usb_osal_thread_create("usbh_cdc", 2048, CONFIG_USBHOST_PSC_PRIO + 1,
                                    usbh_cdc_acm_thread, &g_cdc_driver);
}
void usbh_ftdi_stop(struct usbh_ftdi *ftdi_class)
{
    usb_osal_thread_delete(acm_th);
}
#endif

static uint32_t uart_loss = 0;
static void uart_callback(const struct device *dev, void *user_data)
{
    // printk("uart_callback\r\n");
    /* Verify uart_irq_update() */
    if (!uart_irq_update(dev)) {
        return;
    }
    unsigned char received_char;
    while (uart_fifo_read(dev, &received_char, 1)) {
        if (!chry_ringbuffer_write(&ring_buf, &received_char, 1)) {
            uart_loss++;
        }
    }
}

static void uart_log_init(struct uart_config *cfg)
{
    const struct device *uart_dev;
    uart_dev = device_get_binding(UART_DEVICE_NAME);
    if (!uart_dev) {
        printk("Cannot find %s!\n", UART_DEVICE_NAME);
        return;
    }

    int ret = uart_configure(uart_dev, cfg);
    if (ret == 0) {
        printk("UART baudrate set to %d\n", cfg->baudrate);
    } else {
        printk("Failed to set UART baudrate: %d\n", ret);
    }

    uart_irq_callback_set(uart_dev, uart_callback);
    uart_irq_rx_enable(uart_dev);
}

uint32_t write_back_flag = 0;
char read_buf[512];
int main(void)
{
    int ret;

    printk("go into the main test for fatfs: %s\n", disk_mount_pt);

    mp.mnt_point = disk_mount_pt;

    do {
        ret = fs_mount(&mp);
        if (ret == 0) {
            mount_flag = true;
        } else {
            printk("Mount SD:/ failed.\r\n");
            k_msleep(500);
        }
    } while (!mount_flag);

    chry_ringbuffer_init(&ring_buf, ring_buf_pool, sizeof(ring_buf_pool));
    usbh_initialize(0, USB_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);

    uint32_t read_len;
    get_log_file_cfg(&g_log_config);
    get_cdc_cfg(&g_line_coding);
    get_uart_cfg(&g_uart_config);

    uart_log_init(&g_uart_config);

    write_back_flag = ini_getl("Debug", "WriteBack", write_back_flag, CFG_FILE_NAME);

    log_file_t log_f = log_storage_init(&g_log_config);

    while (1) {
        k_msleep(10);
        if (uart_loss) {
            printk("uart loss %d\r\n", uart_loss);
            uart_loss = 0;
        }
        while (!chry_ringbuffer_check_empty(&ring_buf)) {
            read_len = chry_ringbuffer_read(&ring_buf, read_buf, sizeof(read_buf));

            if (write_back_flag) {
                for (int i = 0; i < read_len; i++) {
                    printk("%c", read_buf[i]);
                }
            }

            ret = log_storage_write(log_f, read_buf, read_len);
            if (ret) {
                printk("log_storage_write err %d.\r\n", ret);
            }
        }
    }

    return 0;
}

static void shell_lsusb_handle(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(sh);
    lsusb(argc, argv);
}

SHELL_CMD_REGISTER(lsusb, NULL, "Usage: lsusb [options]...\r\n", shell_lsusb_handle);

#pragma GCC diagnostic pop