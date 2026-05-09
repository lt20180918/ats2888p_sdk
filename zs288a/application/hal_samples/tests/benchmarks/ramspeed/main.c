#include <zephyr/kernel.h>

extern void printk(const char *fmt, ...);
int main(void)
{
    printk("RAMSPEED \n");

    while (1) {
        k_msleep(1000);
    }

    return 0;
}
