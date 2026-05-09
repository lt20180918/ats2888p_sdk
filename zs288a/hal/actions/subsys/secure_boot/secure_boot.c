#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include "rsa.h"
#include "soc_boot.h"
#include "soc_atp.h"
#include <drivers/nvram_config.h>

#define IMAGE_TLV_KEYHASH           0x01   /* hash of the public key */
#define IMAGE_TLV_PUBKEY            0x02   /* public key */
#define IMAGE_TLV_SHA256            0x04   /* SHA256 of image hdr and body */
#define IMAGE_TLV_RSA2048_PSS       0x08   /* RSA2048 of hash output */
#define IMAGE_TLV_UUID_PSS          0x12   /* RSA2048 of hash output */

#define MBREC_HEAD 		            0x21008000
#define OTP_PUB_KEY_HASH_BENGIN		0x40
#define OTP_Read_32Bits(block, p_value) 	p_brom_api->p_OTP_Read_32Bits(block, p_value)

#if (CONFIG_ROM_START_OFFSET == 0)
typedef struct image_head {
    uint32_t ih_magic0;
    uint32_t ih_magic1;
    uint32_t ih_load_addr;      /*load addr, include header*/
    uint8_t  ih_name[8];
    uint32_t ih_entry;
    uint32_t ih_img_size;
    uint32_t ih_img_chksum;     /*if not sign, use check sum??ih_img_size not include header */
    uint32_t ih_hdr_chksum;     /* include header. */
    uint16_t ih_hdr_size;       /* Size of image header (bytes). */
    uint16_t ih_ptlv_size;      /* Size of protected TLV area (bytes). */
    uint16_t ih_tlv_size;       /*tlv size*/
    uint16_t ih_version;
    uint32_t ih_flags;
    uint8_t  ih_ext_ictype[7];
    uint8_t  ih_storage_type;   /* mbrec*/
}image_head_t;
extern const image_head_t app_head;
#define IMG_HEAD          (void *)&app_head
#else
extern long __rom_region_start; 
#define IMG_HEAD          &(__rom_region_start)
#endif

// unnecessary
#if 0
int verify_rotpk(void *rotpk)
{
    uint32_t hash[SHA256_DIGEST_SIZE / sizeof(uint32_t)];
    uint32_t efuse_hash;
    int i;

    /* check public key */
    SHA256_hash((const unsigned char *)rotpk,
        sizeof(RSAPublicKey),
        (unsigned char *)&hash[0]);
    for (i = 0; i < (SHA256_DIGEST_SIZE / sizeof(uint32_t)); i++) {
        OTP_Read_32Bits(OTP_PUB_KEY_HASH_BENGIN + i, &efuse_hash);//efuse 1023:768   768=blk24
        // if (hash[i] != efuse_hash) {
        //     return -1;
        // }
    }
    return 0;
}
#endif

static const uint8_t *get_client_pub_key(unsigned short *it_len)
{
    const uint8_t *p_pub_ley;
    //const boot_info_t *p_boot_info = soc_boot_get_info();

    p_pub_ley = p_brom_api->p_image_tlv_find(IMG_HEAD,
                                            IMAGE_TLV_PUBKEY, it_len, 0);
    if (it_len == 0 || p_pub_ley == NULL)
    {
        printk("no pub key\n");
        return NULL;
    }
    return p_pub_ley;
}

static uint8_t *get_uuid_sign(unsigned short *sig_len)
{
    static uint8_t p_sign[256];

    if (nvram_config_get_factory("uuid.bin", p_sign, sizeof(p_sign)) != 256)
    {
        return NULL;
    }
    *sig_len = 256;
    return p_sign;
}

static inline void hexdump(uint8_t *buf, uint32_t len, char *msg) {
    printk("%s", msg);
    for(int i = 0; i < len; i++) {
        printk("%02x ", buf[i]);
    }
    printk("\n");
}

unsigned char uuid_sign[256] = {
	0x0C, 0x71, 0x2D, 0xC1, 0x39, 0x94, 0x59, 0x3E, 0xE4, 0xD2, 0xDE, 0xBA, 0x43, 0x5C, 0x01, 0x18, 
	0x32, 0x5E, 0xA4, 0x61, 0xDA, 0x92, 0x2C, 0x2C, 0x9B, 0x7E, 0x5B, 0x15, 0x4C, 0x4C, 0x20, 0x1C, 
	0xA6, 0x58, 0x9B, 0x8D, 0x43, 0xA5, 0x9C, 0x37, 0xCA, 0x33, 0x47, 0x38, 0x30, 0x2F, 0x0F, 0x86, 
	0x53, 0x98, 0x4C, 0x89, 0x88, 0x2D, 0xF9, 0x1E, 0x97, 0xEF, 0x59, 0xBF, 0x0F, 0x79, 0x81, 0x4E, 
	0x62, 0x86, 0xD5, 0x00, 0x73, 0x9E, 0x07, 0x28, 0x89, 0xD0, 0x6D, 0x34, 0x05, 0xA9, 0x50, 0xD3, 
	0x8D, 0xBA, 0x57, 0x5E, 0x5B, 0xA4, 0x99, 0x9C, 0x9F, 0xCB, 0x6F, 0xC9, 0x06, 0x61, 0x8B, 0x5C, 
	0xFC, 0xD4, 0x4C, 0x49, 0x79, 0xA6, 0x4C, 0x60, 0xE9, 0xA7, 0x93, 0xFB, 0x35, 0xCF, 0x9C, 0xF4, 
	0x16, 0x81, 0xD3, 0x02, 0x71, 0xEF, 0x61, 0x21, 0x74, 0x16, 0xB8, 0x3D, 0x34, 0x6C, 0x66, 0xC4, 
	0xF8, 0x66, 0x41, 0xFE, 0x1A, 0x0A, 0x6E, 0x3F, 0xFE, 0x19, 0xE6, 0xB5, 0x87, 0x9A, 0x7D, 0x63, 
	0xFE, 0x0E, 0x55, 0xF0, 0x98, 0x44, 0x21, 0xDD, 0x1F, 0x70, 0xC1, 0xF5, 0x01, 0x41, 0x55, 0x2D, 
	0x2F, 0xD2, 0xA1, 0x55, 0x06, 0x00, 0x23, 0xD9, 0xEF, 0x53, 0x30, 0xC0, 0x1A, 0xDB, 0xFB, 0xF0, 
	0x76, 0x07, 0xA9, 0xFC, 0x75, 0x14, 0x18, 0x1A, 0xDB, 0x96, 0x6A, 0xD9, 0x80, 0x69, 0x52, 0x76, 
	0x97, 0x7C, 0xE0, 0x04, 0x6F, 0x68, 0xC8, 0x74, 0xF4, 0xC2, 0xB4, 0x6C, 0xC6, 0xB3, 0xCE, 0x69, 
	0xF3, 0xBC, 0x8F, 0x73, 0xE4, 0xE7, 0x90, 0x79, 0x15, 0xEC, 0xB7, 0xE7, 0x40, 0x87, 0x9C, 0x37, 
	0x79, 0xDD, 0x8A, 0x62, 0xF8, 0xD3, 0x15, 0x1F, 0x6B, 0x09, 0x7C, 0xF9, 0x9F, 0x9F, 0x6D, 0xD8, 
	0x45, 0xCD, 0x57, 0x43, 0x64, 0x4A, 0x52, 0x45, 0x52, 0x21, 0x26, 0x93, 0xF7, 0x9E, 0xEC, 0x7F
};

int uuid_security_data_check(void)
{
    uint32_t uuid[2];
    const uint8_t *pub_key;
    unsigned short pub_key_len;
    uint8_t *sig_data;
    unsigned short sig_len;

    printk("enter uuid check process\r\n");

    soc_atp_get_uuid(&uuid[0], &uuid[1]);
    uint8_t *pd = (uint8_t *)uuid;
    printk("%x, %x, %x, %x, %x, %x, %x, %x\r\n", pd[0], pd[1], pd[2], pd[3], pd[4], pd[5], pd[6], pd[7]);

    sig_data = get_uuid_sign(&sig_len);
    if(sig_data == NULL) {
        printk("no uuid sig\n");
        goto uuid_check_failed;
    }
    printk("sign bin len=%d\r\n", sig_len);
    hexdump(sig_data, sig_len, "UUID SIG: ");

    pub_key = get_client_pub_key(&pub_key_len);
    if(pub_key == NULL) {
        printk("no pub key\n");
        goto uuid_check_failed;
    }

    int ret = RSA_verify((const RSAPublicKey *)pub_key, sig_data, 256, 
                        (const uint8_t *)uuid, 8);
            
    printk("RSA_verify function result=%d\r\n", ret);
    if (ret == 1)
    {
        printk("rsa verify uuid successfully !!!\r\n");
        return 0;
    }

uuid_check_failed:
    printk("uuid security data check error, cpu block here\r\n");
    while (1);
}
//SYS_INIT(uuid_security_data_check, APPLICATION, 2);

static int cmd_uuid_test_w(const struct shell *shell, size_t argc, char **argv)
{
    printk("write test \r\n");
    nvram_config_set_factory("uuid.bin", uuid_sign, sizeof(uuid_sign));
    return 0;
}

SHELL_CMD_REGISTER(uuid_write, NULL, "Actions uuid wtest commands", cmd_uuid_test_w);

static int cmd_enable_uuid_check(const struct shell *shell, size_t argc, char **argv)
{
    uuid_security_data_check();
    return 0;
}

SHELL_CMD_REGISTER(uuid_check, NULL, "Actions uuid check test commands", cmd_enable_uuid_check);