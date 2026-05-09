#include <drivers/dvfs.h>
#include <dsp.h>
#include <dsp_hal.h>
#include <soc_clock.h>
#include <soc_dsp.h>
#include <soc_regs.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>
#include <zephyr/arch/cpu.h>
#include "dsp_test_inner.h"
#include "ipc.h"

extern ipc_handle_t ipchp_handle;

enum {
    DSP_CMD_CONSOLE_DSPLOAD = DSP_CMD_USER_DEFINED + 0x600, /* dsp load 	    : param1 1=start, 0=stop; param2 interval N ms */
    DSP_CMD_CONSOLE_MDW, /* mem dump words   : param1 dsp address; param2 words count */
    DSP_CMD_CONSOLE_MDH, /* mem dump halfs   : param1 dsp address; param2 halfs count */
    DSP_CMD_CONSOLE_MWW, /* mem write 1 word : param1 dsp address; param2 word value */
    DSP_CMD_CONSOLE_MWH, /* mem write 1 half : param1 dsp address; param2 half value */
    DSP_CMD_CONSOLE_RIN, /* register in      : param1 dsp register address */
    DSP_CMD_CONSOLE_ROUT, /* register out     : param1 dsp register address; param2 out value */
    DSP_CMD_CONSOLE_ENERGY, /* energy log       : param1 1=start,0=stop; param2 enable bitmap */
    DSP_CMD_CONSOLE_ASRC_TEST,
    DSP_CMD_CONSOLE_MAX,
};

static int dsp_console_set_cmd(uint16_t id, uint32_t param1, uint32_t param2)
{
    uint32_t data[2];

    data[0] = param1;
    data[1] = param2;
    // dsp_session_submit_command(session, id, 0, data, sizeof(data), NULL);
    ipc_send_cmd(ipchp_handle, id, (void *)data, sizeof(data));

    return 0;
}

int is_valid_dsp_data_address(unsigned long addr)
{
	return 1;
}

int shell_cmd_dsp_console(const struct shell *shell_p, size_t argc, char **argv)
{
	unsigned long writeval;
	unsigned long addr, count;
	int ret;

	if (argc < 2) {
		return -EINVAL;
	}

	if (!strcmp(argv[1], "help")) {
		printk("Dsp Console Commands:\n");
		printk("dsp mdw     : display memory by word: mdw address [count]\n");
		printk("dsp mdh     : display memory by half-word: mdh address [count]\n");
		printk("dsp mww     : memory write (fill) by word: mww address value [count]\n");
		printk("dsp mwh     : memory write (fill) by half-word: mwh address value [count]\n");
		printk("dsp rin     : register in: rin address\n");
		printk("dsp rout    : register out: rout address value\n");
		return 0;
	}

	if (!strcmp(argv[1], "mdw")) {
		if (argc < 4) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			return -EINVAL;
		}
		count = strtoul(argv[3], NULL, 0);
		if (count > 16) {
			count = 16;
		}
		if (count == 0) {
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MDW, addr, count);
	} else if (!strcmp(argv[1], "mdh")) {
		if (argc < 4) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			return -EINVAL;
		}
		count = strtoul(argv[3], NULL, 0);
		if (count > 16) {
			count = 16;
		}
		if (count == 0) {
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MDH, addr, count);
	} else if (!strcmp(argv[1], "mww")) {
		if (argc < 4) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MWW, addr, writeval);
	} else if (!strcmp(argv[1], "mwh")) {
		if (argc < 4) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MWH, addr, writeval);
	} else if (!strcmp(argv[1], "rin")) {
		if (argc < 3) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (addr & 0x03) {
			printk("invalid dsp register addr:%lx\n", addr);
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_RIN, addr, 0);
	} else if (!strcmp(argv[1], "rout")) {
		if (argc < 4) {
			return -EINVAL;
		}

		addr = strtoul(argv[2], NULL, 16);
		if (addr & 0x3) {
			printk("invalid dsp register addr:%lx\n", addr);
			return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_ROUT, addr, writeval);
	} else {
		return -EINVAL;
	}

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_dsp_console,
    SHELL_CMD(console, NULL, "console cmd", shell_cmd_dsp_console),
    SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(dsp, &sub_dsp_console, "dsp console commands", NULL);

