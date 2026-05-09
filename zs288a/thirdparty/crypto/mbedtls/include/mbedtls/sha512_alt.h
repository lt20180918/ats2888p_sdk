/* sha512_alt.h with dummy types for MBEDTLS_SHA512_ALT */
/*
 *  Copyright The Mbed TLS Contributors
 *  SPDX-License-Identifier: Apache-2.0 OR GPL-2.0-or-later
 */

#ifndef SHA512_ALT_H
#define SHA512_ALT_H

typedef struct mbedtls_sha512_context {
    uint64_t MBEDTLS_PRIVATE(total)[2];          /*!< The number of Bytes processed. */
    uint64_t MBEDTLS_PRIVATE(state)[8];          /*!< The intermediate digest state. */
    unsigned char MBEDTLS_PRIVATE(buffer)[128];  /*!< The data block being processed. */
    int MBEDTLS_PRIVATE(is384);          /*!< Determines which function to use:
                                                   0: Use SHA-512, or 1: Use SHA-384. */
}
mbedtls_sha512_context;


#endif /* sha512_alt.h */
