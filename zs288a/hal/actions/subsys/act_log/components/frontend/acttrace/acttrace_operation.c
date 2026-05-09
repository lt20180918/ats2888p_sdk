#include "actdbg_operation.h"

extern void acttrace_test(uint32_t delay, uint32_t max_count);
int acttrace_selftest(size_t argc, char **argv)
{
#if defined(CONFIG_ACTTRACE_TEST)
    uint32_t delay, max_count;
    if (argc < 3) {
		CONFIG_ACTDBG_PRINTK("set default delay and max_count\n");
        CONFIG_ACTDBG_PRINTK("usage: test delay(0-100000ms) max_count(1-4294967295)\n");
        delay = 100;
        max_count = 20;
		
	} else {
        delay = strtoul(argv[1], NULL, 10);
        max_count = strtoul(argv[2], NULL, 10);
    }

    acttrace_test(delay, max_count);
#endif
    return 0;
}