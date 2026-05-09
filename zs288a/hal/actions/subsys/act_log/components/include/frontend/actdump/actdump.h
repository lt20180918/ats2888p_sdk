/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Ram dump core
 *
 * NOTE: All Ram dump functions cannot be called in interrupt context.
 */

#ifndef _ACTDUMP_H
#define _ACTDUMP_H

#include <stdint.h>
#include "actdbg_backend.h"
#include "actdbg_config.h"
#include "actdbg_def.h"
#include "actdbg_osal.h"
#include "actdbg_fastlz.h"
#include "actdbg_crc.h"
#include "actdbg_compiler.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
// 1. ramdump structure
+===========+===============+===============+
| ramd_head | ramd_region 1 | ramd_region 2 | ...
+===========+===============+===============+

// 2. ramd_region
+=============+================+================+
| region_head | compr_stream 1 | compr_stream 2 | ...
+=============+================+================+

// 3. compr_stream
+============+=============+
| compr_head | compr block | ...
+============+=============+
*/

/* ramdump version */
#define ACTDUMP_VERSION (0x0001) /* ramdump version */

/* file magic */
enum file_magic {
    MAGIC_RAMD = 0x444d4152, /* RAMD (ram dump) */
    MAGIC_RAMR = 0x524d4152, /* RAMR (ram region) */
    MAGIC_LZ4 = 0x20345a4c,  /* LZ4 (lz4) */
    MAGIC_FLZ = 0x205a4c46,  /* FLZ (fast-lz) */
};

/* file type */
enum file_type {
    TYPE_ADDR = 0,      /* memory/register with address */
    TYPE_MCPU_DBG = 1,  /* main cpu debug info */
    TYPE_BTCPU_DBG = 2, /* bt cpu debug info */
    TYPE_DSP_DBG = 3,   /* dsp debug info */
};

/* cpu part type */
enum cpu_type {
    CORTEX_M4 = 0xc24,  /* cortex-m4 */
    CORTEX_M33 = 0x132, /* cortex-m33 star */
};

/* ramd header */
typedef struct actdump_head_s {
    uint32_t magic;       /* magic (file format) */
    uint16_t version;     /* file version */
    uint16_t hdr_sz;      /* header size */
    uint32_t img_sz;      /* Size of image body (bytes). */
    uint32_t org_sz;      /* Size of origin data (bytes) */
    uint8_t datetime[16]; /* date & time (yymmdd-hhmmss) */
    uint16_t inc_uid;     /* unique id (auto increment) */
    uint16_t cpu_id;      /* cpu id (cortex-m4/cortex-m33) */
    uint8_t reserved[4];  /* reserved for extension */
    uint32_t img_chksum;  /* image body checksum */
    uint32_t hdr_chksum;  /* header checksum */
} actdump_head_t;

/* ramd region */
typedef struct actdump_region_s {
    uint32_t magic;       /* magic (file format) */
    uint16_t type;        /* file type */
    uint16_t hdr_sz;      /* header size */
    uint32_t img_sz;      /* Size of image body (bytes). */
    uint32_t org_sz;      /* Size of origin data (bytes) */
    uint32_t address;     /* memory/function address */
    uint8_t reserved[12]; /* reserved for extension */
} actdump_region_t;

/* compressed stream header */
typedef struct compr_head_s {
    uint32_t magic;    /* magic (file format) */
    uint32_t hdr_size; /* Size of header (bytes) */
    uint32_t img_sz;   /* Size of image body (bytes). */
    uint32_t org_sz;   /* Size of origin data (bytes) */
} compr_head_t;

/* mcpu dbg info */
typedef struct mcpu_dbg_s {
    uint32_t r[16];        /* R0~R15 */
    uint32_t xpsr;         /* XPSR */
    uint32_t msp;          /* main stack pointer */
    uint32_t psp;          /* process stack pointer */
    uint32_t exc_ret;      /* EXC_RETURN: bit2-SPSEL, bit4-frame type */
    uint32_t control;      /* CONTROL: bit1-SPSEL, bit2-FPCA */
    uint32_t reserved[11]; /* reserved for extension */
} mcpu_dbg_t;

/* btcpu dbg info */
typedef struct btcpu_dbg_s {
    uint8_t bt_info[128]; /* btcpu debug info (128bytes) */
} btcpu_dbg_t;

typedef struct dsp_dbg_s {
    uint32_t dsp_info[21]; /* btcpu debug info (128bytes) */
} dsp_dbg_t;

/* address info */
typedef struct actdump_addr_s {
    uintptr_t start; /* start address */
    uintptr_t next;  /* next address */
    uint32_t filter; /* filter type */
} actdump_addr_t;

// #define ACTDUMP_COMPR_BLK_SZ		(32*1024)
#define ACTDUMP_HEADER_BLK_SZ (64 * 1024)
#define ACTDUMP_ERASE_BLK_SZ  (64 * 1024)
#define ACTDUMP_XFER_BLK_SZ   (512)

#define ACTDUMP_AHB_START (0x40000000)

typedef struct {
    actdbg_backend_t *handle;
    // const struct actdbg_stgdev_reg *stgdev_reg;   /* flash device */
    uint16_t inc_uid; /* unique id (auto increment) */
    // uint16_t blk_off;                       /* block aligned offset */
    uint16_t file_id;
    actdump_head_t head;     /* ramdump header */
    actdump_region_t region; /* ramdump region header */
    compr_head_t compr_head; /* compress block header */
    mcpu_dbg_t mcpu_dbg;     /* maincpu debug info */
    btcpu_dbg_t btcpu_dbg;   /* btcpu debug info */
    dsp_dbg_t dsp_dbg;
    actdump_addr_t addr_dbg; /* debug address info */
} actdump_inst_t;

extern actdump_inst_t actdump_inst;

int actdump_init(actdbg_backend_t *handle);
int actdump_save(mcpu_dbg_t *mcpu_dbg, int btcpu_info, void *dsp_info);
int actdump_dump(void *priv_data, uint8_t *data_buf, int data_size,
                 int (*traverse_cb)(void *priv_data, uint8_t *data, uint32_t max_len));
void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf);
int actdump_clear(void);
#ifdef __cplusplus
}
#endif

#endif /* CONFIG_RAM_DUMP */
