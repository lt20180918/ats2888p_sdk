/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt log interface
 */
#include "bt_utils.h"
#include <ctype.h>

static int32_t bt_utils_toupper(int32_t chr)
{
    return (chr >= 'a' && chr <= 'z') ? (chr - 32) : (chr);
}

void bt_utils_str2hex(char *pbDest, char *pszSrc, int32_t nLen)
{
    char h1, h2;
    char s1, s2;
    for (int i = 0; i < nLen; i++) {
        h1 = pszSrc[2 * i];
        h2 = pszSrc[2 * i + 1];

        s1 = bt_utils_toupper(h1) - 0x30;
        if (s1 > 9) s1 -= 7;

        s2 = bt_utils_toupper(h2) - 0x30;
        if (s2 > 9) s2 -= 7;

        pbDest[i] = ((s1 << 4) | s2);
    }
}

int32_t bt_utils_isdigit(char c)
{
	return isdigit(c);
}

int32_t bt_utils_isalpha(char c)
{
	return isalpha(c);
}

bool bt_utils_char2hex(char c, uint8_t *x)
{
	if (c >= '0' && c <= '9') {
		*x = c - '0';
	} else if (c >= 'a' && c <= 'f') {
		*x = c - 'a' + 10;
	} else if (c >= 'A' && c <= 'F') {
		*x = c - 'A' + 10;
	} else {
		return false;
	}
	return true;
}

bool bt_utils_hex2char(uint8_t x, char *c)
{
	if (x <= 9) {
		*c = x + '0';
	} else if (x <= 15) {
		*c = x - 10 + 'a';
	} else {
		return false;
	}
	return true;
}

int32_t bt_utils_hex2bin(const char *hex, int32_t hexlen, uint8_t *buf, int32_t buflen)
{
	uint8_t dec;

	if (buflen < (hexlen / 2U + hexlen % 2U)) {
		return 0;
	}

	/* if hexlen is uneven, insert leading zero nibble */
	if ((hexlen % 2U) != 0) {
		if (!bt_utils_char2hex(hex[0], &dec)) {
			return 0;
		}
		buf[0] = dec;
		hex++;
		buf++;
	}

	/* regular hex conversion */
	for (int32_t i = 0; i < (hexlen / 2U); i++) {
		if (!bt_utils_char2hex(hex[2U * i], &dec)) {
			return 0;
		}
		buf[i] = dec << 4;

		if (!bt_utils_char2hex(hex[2U * i + 1U], &dec)) {
			return 0;
		}
		buf[i] += dec;
	}

	return hexlen / 2U + hexlen % 2U;
}

