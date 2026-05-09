#include "bt_property.h"
#include "bt_utils.h"

#include "btsrv_pts_utils.h"
#include "btsrv_pts_test.h"
#include "btif_dm.h"

static int btsrv_pts_utils_get_addr(size_t argc, char *argv[]);
static int btsrv_pts_utils_br_enable(size_t argc, char *argv[]);

btsrv_pts_subcmd_t s_btsrv_pts_utils_cmds[] = {
	{"getbdadr",   btsrv_pts_utils_get_addr},
	{"config",    btsrv_pts_utils_br_enable},
};

static inline int toupper(int chr)
{
	return (chr >= 'a' && chr <= 'z') ? (chr - 32) : (chr);
}

void btsrv_pts_utils_str2hex(char *pbDest, char *pszSrc, int nLen)
{
	bt_utils_str2hex(pbDest, pszSrc, nLen);
}

void btsrv_pts_utils_bytes_reverse(uint8_t *dst, uint8_t *src, uint8_t len)
{
    uint8_t i;
    if ( ((dst < src) && (dst + len <= src))
        || ((dst > src) && (dst - len >= src)) )
    {
        for (i = 0; i < len; i++)
        {
            dst[i] = src[len - 1 - i];
        }
    }
    else if (dst == src)
    {
        for (i = 0; i < len/2; i++)
        {
            dst[i] ^= src[len - 1 - i];
            src[len - 1 - i]  ^= dst[i];
            dst[i] ^= src[len - 1 - i];
        }
    }
    else
    {
        //QA
    }
}

void btsrv_pts_utils_print_addr(uint8_t val[6], bool revert)
{
    if (revert) {
        bt_printf("+---------------------------+\n");
        bt_printf("| IUT Address: %02X%02X%02X%02X%02X%02X |\n", val[5],val[4],val[3],val[2],val[1],val[0]);
        bt_printf("+---------------------------+\n");
    } else {
        bt_printf("+---------------------------+\n");
        bt_printf("| IUT Address: %02X%02X%02X%02X%02X%02X |\n", val[0],val[1],val[2],val[3],val[4],val[5]);
        bt_printf("+---------------------------+\n");
    }
}

static int btsrv_pts_utils_get_addr(size_t argc, char *argv[])
{
	uint8_t addr[6] = {0};
	char temp_data[16] = {0};
	int len = bt_property_get(CFG_BT_MAC, temp_data, sizeof(temp_data));
	if (len > 0) {
		if (len > (sizeof(addr) *2)) {
			len = sizeof(addr) * 2;
		}
		bt_utils_hex2bin(temp_data, len, addr, sizeof(addr));
	}

	btsrv_pts_utils_print_addr(addr, false);
	return 0;
}

static int btsrv_pts_utils_br_enable(size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_ERR("No Invalid <on/off>");
		return -1;
	}
	BT_LOG_INF("%s \n", argv[1]);
	if (!strcmp("on", argv[1])) {
		btsrv_pts_enable(true);
	} else if (!strcmp("off", argv[1])) {
		btsrv_pts_enable(false);
	}
	return 0;
}


int btsrv_pts_utils_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_utils_cmds)/sizeof(s_btsrv_pts_utils_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_utils_cmds[i].name)) {
			if (s_btsrv_pts_utils_cmds[i].handler) {
				return s_btsrv_pts_utils_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

