/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <zephyr/kernel.h>
#include "mbedtls/aes.h"
#include "mbedtls/sha1.h"
#include "mbedtls/sha256.h"
#include "mbedtls/sha512.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"

/* Official site describe how to use Mbedtls to produce turly random data:
   https://mbed-tls.readthedocs.io/en/latest/kb/how-to/add-a-random-generator/
   Give an example as follows:
 */

int mbedtls_trng_test(void)
{
	int ret = 0;
	static uint8_t data_buf[16];
	const char *pers = "trng_test";
	mbedtls_entropy_context entropy;
	mbedtls_ctr_drbg_context ctr_drbg;

	/* init entropy structs and register actions entropy source.
	 * (entropy.c)      mbedtls_entropy_init  => mbedtls_entropy_add_source =>
	   (zephyr_init.c)  mbedtls_hardware_poll => entropy_get_entropy =>
	   (trng_hw_acts.c) trng_acts_get_entropy
	 */
	mbedtls_entropy_init(&entropy);

	/* init ctr drbg structs */
	mbedtls_ctr_drbg_init(&ctr_drbg);

	ret = mbedtls_ctr_drbg_seed(&ctr_drbg,
                                mbedtls_entropy_func,
                                &entropy,
                                pers,
                                strlen(pers));
	if (ret != 0) {
		goto exit;
	}

	ret = mbedtls_ctr_drbg_random(&ctr_drbg,
                                  data_buf,
                                  sizeof(data_buf));
	if (ret != 0) {
		goto exit;
	}

	printk("truly ramdom data:\n");
	for (int i = 0; i < sizeof(data_buf); i++) {
		printk("%02x ", data_buf[i]);
	}
	printk("\nyou can reset board to excute trng again to verify True or Pseudo\n");

exit:
	mbedtls_ctr_drbg_free(&ctr_drbg);
	mbedtls_entropy_free(&entropy);

	return ret;
}

int main(void)
{
	int ret;

	printk("Crypto test, %s\n", CONFIG_BOARD);
	printk("AES test: support HW-ECB/CBC/CTR and SW-XTS/OFB/CFB\n");
#if defined(CONFIG_SOC_FALCON) || defined(CONFIG_SOC_FALCON2) || defined(CONFIG_SOC_EAGLE2)
	ret = mbedtls_aes_self_test(1);
	if (ret != 0) {
		printk("AES test failed!\n");
	}
	printk("SHA1 test\n");
	ret = mbedtls_sha1_self_test(1);
	if (ret != 0) {
		printk("SHA1 test failed!\n");
	}
#endif
	printk("SHA256 test\n");
	ret = mbedtls_sha256_self_test(1);
	if (ret != 0) {
		printk("SHA256 test failed!\n");
	}
	printk("SHA224 test\n");
	ret = mbedtls_sha224_self_test(1);
	if (ret != 0) {
		printk("SHA224 test failed!\n");
	}
#if defined(CONFIG_SOC_FALCON) || defined(CONFIG_SOC_FALCON2) || defined(CONFIG_SOC_EAGLE2)
	printk("SHA512 test\n");
	ret = mbedtls_sha512_self_test(1);
	if (ret != 0) {
		printk("SHA512 test failed!\n");
	}
#endif
#if defined(CONFIG_SOC_FALCON2) || defined(CONFIG_SOC_EAGLE2)
	printk("SHA384 test\n");
	ret = mbedtls_sha384_self_test(1);
	if (ret != 0) {
		printk("SHA384 test failed!\n");
	}
#endif
	ret = mbedtls_trng_test();
	if (ret != 0) {
		printk("TRNG test failed!\n");
	}

	return 0;
}
