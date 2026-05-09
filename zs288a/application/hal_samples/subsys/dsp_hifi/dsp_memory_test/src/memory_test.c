#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/sys_io.h>
#include <stdint.h>
#include <soc.h>

#define USED_SRAM_ID 7

#define TEST_SIZE 0x1000

static volatile uint32_t sharemem_addr = 0x2fd1e000;
static volatile uint32_t sram_addr = 0x210be000;

void memory_wr_test(void)
{
    volatile uint64_t total = 0;
    uint32_t t1, t2;

    volatile uint8_t *dest = (volatile uint8_t *)sharemem_addr;

    t1 = k_cycle_get_32();
    for (uint32_t i = 0; i < TEST_SIZE; i++) {
        dest[i] = i;
    }
    t2 = k_cycle_get_32();
    printk("uncache sharemem write test, cost:%d us\n", k_cyc_to_us_floor32(t2 - t1));

    soc_udelay(5);

    t1 = k_cycle_get_32();
    for (uint32_t i = 0; i < TEST_SIZE; i++) {
        total = dest[i];
    }
    t2 = k_cycle_get_32();
    printk("uncache sharemem read test, cost:%d us\n", k_cyc_to_us_floor32(t2 - t1));

    soc_udelay(5);

    dest = (volatile uint8_t *)sram_addr;
    t1 = k_cycle_get_32();
    for (uint32_t i = 0; i < TEST_SIZE; i++) {
        dest[i] = i;
    }
    t2 = k_cycle_get_32();
    printk("uncache sram write test, cost:%d us\n", k_cyc_to_us_floor32(t2 - t1));

    soc_udelay(5);

    t1 = k_cycle_get_32();
    for (uint32_t i = 0; i < TEST_SIZE; i++) {
        total = dest[i];
    }
    t2 = k_cycle_get_32();
    printk("uncache sram read test, cost:%d us\n", k_cyc_to_us_floor32(t2 - t1));
}

void test_memory_test(void)
{
    uint32_t reg_value = sys_read32(CMU_MEMCLKSRC0) | (1 << ((USED_SRAM_ID * 3) + 1));
    sys_write32(reg_value, CMU_MEMCLKSRC0);

    memory_wr_test();

    // reg_value &= ~(1 << ((USED_SRAM_ID * 3) + 1));
    // sys_write32(reg_value, CMU_MEMCLKSRC0);
}
