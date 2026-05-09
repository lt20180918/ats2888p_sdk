#ifndef __BTSRV_PTS_UTILS_H__
#define __BTSRV_PTS_UTILS_H__

#include "btsrv_pts_common.h"
#include <stdlib.h>

void btsrv_pts_utils_str2hex(char *pbDest, char *pszSrc, int nLen);
void btsrv_pts_utils_bytes_reverse(uint8_t *dst, uint8_t *src, uint8_t len);
void btsrv_pts_utils_print_addr(uint8_t val[6], bool revert);

int btsrv_pts_utils_command_handler(const struct shell *shell, uint32_t argc, char *argv[]);

#endif
