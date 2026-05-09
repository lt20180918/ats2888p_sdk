/* Porting for zephyr */
#include <stdio.h>
#include <zephyr/kernel.h>

#define NUM_OF_RUNS		5000000

#define MSC_CLOCK
#define CLK_TCK		1000
#define REG			register

typedef	unsigned int	tick_t;

static __INLINE tick_t clock(void)
{
	return k_uptime_get_32();
}
