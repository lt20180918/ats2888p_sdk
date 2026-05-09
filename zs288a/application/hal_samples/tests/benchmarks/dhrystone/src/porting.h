
#include <string.h>
#include <stdio.h>

#define NUM_OF_RUNS		500000//0
#define REG			register
typedef	unsigned int	tick_t;

extern void printk(const char *fmt, ...);
#define printf(fmt, args...) printk(fmt "\n", ## args)
