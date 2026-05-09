#include <version.h>
#if (KERNELVERSION >= 0x3070000)
#include <zephyr/shell/shell.h>
#else
#include <shell/shell.h>
#endif

#if CONFIG_CHERRYUSB_HOST
#include "usbh_core.h"
static void shell_lsusb_handle(const struct shell *sh, size_t argc, char **argv)
{
    ARG_UNUSED(sh);
    lsusb(argc, argv);
}

SHELL_CMD_REGISTER(lsusb, NULL, "Usage: lsusb [options]...\r\n", shell_lsusb_handle);
#endif