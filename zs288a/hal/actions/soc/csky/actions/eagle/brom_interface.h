
#ifndef _BROM_INTERFACE_H_
#define _BROM_INTERFACE_H_

#include <stdarg.h>
#include <stddef.h>
#include <sys/types.h>
#include <tinycrypt/constants.h>
#include <tinycrypt/hmac_prng.h>
#include <tinycrypt/ecc.h>
#include <tinycrypt/ecc_dh.h>
#include <tinycrypt/aes.h>
#include <tinycrypt/ccm_mode.h>
#include <tinycrypt/cmac_mode.h>
#include <tinycrypt/ctr_prng.h>
#include <zephyr/sys/cbprintf.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/kernel.h>
#include "printk_dma.h"
#include "cbuf.h"
typedef enum
{
    BOOT_TYPE_NULL = 0,
    BOOT_TYPE_SNOR,
    BOOT_TYPE_SNAND,
    BOOT_TYPE_SDMMC,
    BOOT_TYPE_UART,
    BOOT_TYPE_USB,
    BOOT_TYPE_POWERON,
    BOOT_TYPE_EFUSE,
	BOOT_TYPE_NOT_XIP_SNOR, /* Boot from SPI NOR that support NOT XIP solution. */
    BOOT_TYPE_MAX,
} boot_type_e;

#define  BROM_API_ADDR      0x300
#define BROM_LIB_API_ADDR   0x9000


typedef struct
{
    //for boot
    unsigned int (*p_mbrc_brec_data_check)(unsigned char* buf, unsigned char digital_sign); /* У�麯��*/
    unsigned int (*p_brom_nor_read)(unsigned int, unsigned int, unsigned char*);            /* spi nor read ����*/
    unsigned int (*p_brom_snand_read) (unsigned int, unsigned int, unsigned char*);         /* spi nand read ����*/
    unsigned int (*p_brom_card_read)(unsigned int,unsigned int,unsigned char*);             /* card read ����*/
    void (*p_brom_uart_launcher)(int);                                                      /* UART launcher ����*/
    void (*p_adfu_launcher)(void);                                                          /* adfu launcher ����*/
    void (*p_launch)(boot_type_e type, unsigned int run_addr, unsigned int phy_addr);       /* launcher ����*/
    void* p_spinor_api;
    void* (*p_memset)(void *dst, int val, unsigned int count);
    void* (*p_memcpy)(void *dest, const void *src, unsigned int count);
    int (*p_memcmp)(const void *s1, const void *s2, unsigned int len);
    int (*p_vsnprintf)(char * s, size_t len, uint32_t type,const char * format, va_list vargs);
    unsigned int (*p_calculate_crc32)(unsigned char *buffer, unsigned int buf_len,	unsigned int crc_initial, bool last);
    int reserved0;
    unsigned char * (*p_image_tlv_find)(void * image_head, unsigned short it_type, unsigned short *it_len, int is_prot);
    const uint8_t*  (*p_SHA256_hash)(const void *input, int len,uint8_t* digest);
    unsigned int (*p_image_checksum32)(void *data, unsigned int len);
    unsigned int (*p_brom_card_write)(unsigned int,unsigned int,unsigned char*);             /* card write ����*/
    int reserved1;
    int reserved2;//int (*p_se_aes_init)(struct se_aes_ctx *ctx);
    int reserved3;//int (*p_se_aes_encrypt)(struct se_aes_ctx *ctx, unsigned char *out,const unsigned char *in, int length);
    int reserved4;//int (*p_se_aes_decrypt)(struct se_aes_ctx *ctx, unsigned char *out,const unsigned char *in, int length);
    int (*p_se_sha256_init)(void);
    int (*p_se_sha256_update)(const void* data, int len, int is_last,int dma_ch);
    int (*p_se_sha256_final)(unsigned char output[32]);
    int (*p_verify_signature_cpu)(const unsigned char *key, const unsigned char *sig, const unsigned char *data, unsigned int len);
    int (*p_verify_signature_dsp)(const unsigned char *key, const unsigned char *sig, const unsigned char *data, unsigned int len);
    int (*p_RSA_verify_cpu)(void *key,const uint8_t *signature,const uint32_t len,const uint8_t *hash,const uint32_t hash_len);
    int (*p_RSA_verify_dsp)(void *key,const uint8_t *signature,const uint32_t len,const uint8_t *hash,const uint32_t hash_len);
    int reserved[10];
}brom_api_t;



#define p_brom_api ((brom_api_t *)BROM_API_ADDR)



typedef struct 
{
	char * (*p_strcpy)(char * d, const char * s);
	char * (*p_strncpy)(char * d, const char * s, size_t n);
	char * (*p_strchr)(const char *s, int c);
	char * (*p_strrchr)(const char *s, int c);
	size_t (*p_strlen)(const char *s);
	size_t (*p_strnlen)(const char *s, size_t maxlen);
	int    (*p_strcmp)(const char *s1, const char *s2);
	int    (*p_strncmp)(const char *s1, const char *s2, size_t n);
	char * (*p_strtok_r)(char *str, const char *sep, char **state);
	char * (*p_strcat)(char * dest,const char * src);
	char * (*p_strncat)(char * d, const char * s,size_t n);
	char * (*p_strstr)(const char *s, const char *find);
	size_t (*p_strspn)(const char *s, const char *accept);
	size_t (*p_strcspn)(const char *s, const char *reject);
	int    (*p_memcmp)(const void *m1, const void *m2, size_t n);
	void * (*p_memmove)(void *d, const void *s, size_t n);
	void * (*p_memcpy)(void * d, const void * s,size_t n);
	void * (*p_memset)(void *buf, int c, size_t n);
	void * (*p_memchr)(const void *s, int c, size_t n);
}lib_str_api_t;

typedef struct 
{
	void (*p_exit)(int status);
	unsigned long (*p_strtoul)(const char *nptr, char **endptr, int base);
	long (*p_strtol)(const char *nptr, char **endptr, int base);
	unsigned long long (*p_strtoull)(const char *nptr, char **endptr, int base);
	long long (*p_strtoll)(const char *nptr, char **endptr, int base);
	int (*p_atoi)(const char *s);
	void * (*p_bsearch)(const void *key, const void *array,
			size_t count, size_t size, int (*cmp)(const void *key, const void *element));
	void (*p_qsort_r)(void *base, size_t nmemb, size_t size,
			int (*compar)(const void *, const void *, void *), void *arg);
	void (*p_qsort)(void *base, size_t nmemb, size_t size,
			int (*compar)(const void *, const void *));

	int  (*p_char2hex)(char c, uint8_t *x);
	int  (*p_hex2char)(uint8_t x, char *c);
	size_t (*p_bin2hex)(const uint8_t *buf, size_t buflen, char *hex, size_t hexlen);
	size_t (*p_hex2bin)(const char *hex, size_t hexlen, uint8_t *buf, size_t buflen);
}lib_std_api_t;


typedef struct 
{
	int  (*p_cbvprintf)(cbprintf_cb out, void *ctx, const char *format, va_list ap);
	int (*p_snprintf)(char * str, size_t len, const char * format, ...);
	int (*p_sprintf)(char * str, const char * format, ...);
	int  (*p_vsnprintf)(char * str, size_t len,  const char * format, va_list list);
	int  (*p_vsprintf)(char * str, const char * format, va_list list);
}lib_stdout_api_t;

#define USE_BROM_PRINTK

#ifdef USE_BROM_PRINTK
typedef struct {
	int (*dma_send_stop)(void *dev);
	int (*dma_send)(void *dev, char *s, int len);
	int (*dma_send_complete)(void *dev);
	int64_t (*soc_uptime_get_ms)(void);
	
}printk_dma_cb_t;


#define CTX_TMP_BUF_LEN 64
typedef struct
{
	void *uart_dev;
	uint32_t dma_buf_len;
	cbuf_t   cbuf;
	uint8_t  init;
	uint8_t  panic;
    uint8_t  last_char;
	uint8_t	 isprint_time;
	uint32_t  drop_bytes;
	cbuf_dma_t dma_setting;
	const printk_dma_cb_t * cb;

	/*std dma out*/
	uint8_t std_count;
	char std_buf[CTX_TMP_BUF_LEN];	
} printk_ctx_t;
#endif

typedef struct 
{
	int (*p_get_adSBC_operations)(void **p_ops_base, uint32_t *ops_length, uint32_t *version);
	/*ringbuf*/
	uint32_t (*p_ring_buf_put_claim)(struct ring_buf *buf, uint8_t **data,  uint32_t size);
	int (*p_ring_buf_put_finish)(struct ring_buf *buf, uint32_t size);
	uint32_t (*p_ring_buf_put)(struct ring_buf *buf, const uint8_t *data, uint32_t size);
	uint32_t (*p_ring_buf_get_claim)(struct ring_buf *buf,  uint8_t **data, uint32_t size);
	int (*p_ring_buf_get_finish)(struct ring_buf *buf, uint32_t size);
	uint32_t (*p_ring_buf_get)(struct ring_buf *buf, uint8_t *data, uint32_t size);
	uint32_t (*p_ring_buf_peek)(struct ring_buf *buf, uint8_t *data, uint32_t size);
	int (*p_ring_buf_item_put)(struct ring_buf *buf, uint16_t type, uint8_t value, uint32_t *data, uint8_t size32);
	int (*p_ring_buf_item_get)(struct ring_buf *buf, uint16_t *type, uint8_t *value, uint32_t *data, uint8_t *size32);
#ifdef USE_BROM_PRINTK
	/*cbuf*/
	void (*p_cbuf_init)(cbuf_t *cbuf, void *buffer, int32_t size);
	void (*p_cbuf_reset)(cbuf_t *cbuf);
	int (*p_cbuf_read)(cbuf_t *cbuf, void *buffer, int32_t len);
	int (*p_cbuf_write)(cbuf_t *cbuf, void *buffer, int32_t len);
	int (*p_cbuf_dma_read)(cbuf_t *cbuf, cbuf_dma_t *dma, int32_t read_len);
	int (*p_cbuf_dma_update_read_ptr)(cbuf_t *cbuf, int32_t read_len);
	void (*p_cbuf_copy_write_ptr)(cbuf_t *src, cbuf_t *dest, uint32_t len);
	void (*p_cbuf_deinit)(cbuf_t *cbuf);
	int (*p_cbuf_prepare_read)(cbuf_t *cbuf, void *buffer, int32_t len);
	/*printk_dma*/
	void (*p_brom_dma_callback)(printk_ctx_t *ctx);
	void (*p_brom_dma_send_sync)(printk_ctx_t *ctx);
	void (*p_brom_vprintk)(printk_ctx_t *pctx, const char *fmt, va_list args);
	int (*p_brom_dma_send_buf)(printk_ctx_t *pctx, const uint8_t *buf, int len);
	int (*p_brom_dma_send_buf_ex)(printk_ctx_t *pctx, const uint8_t *buf, int len);
	int (*p_brom_dma_std_out)(printk_ctx_t *pctx, int c);
#endif
}lib_misc_api_t;

typedef struct 
{
	const lib_str_api_t *p_fun_str;
	const lib_std_api_t *p_fun_std;
	const lib_stdout_api_t *p_fun_stdout;
	const lib_misc_api_t *p_fun_misc;

}lib_all_api_t;


#define p_brom_lib ((lib_all_api_t *)BROM_LIB_API_ADDR)
#define  pbrom_libc_api (p_brom_lib->p_fun_str)

#endif /* _BROM_INTERFACE_H_ */
