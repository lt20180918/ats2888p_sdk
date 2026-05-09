#include <gcc_include.h>
#include <soc.h>
#include <att_debug.h>


/*!
 * \brief get the HOSC capacitance
 * \n  capacitance is x10 fixed value
 */
extern int soc_get_hosc_cap(void)
{
    int cap = 0;

    uint32_t hosc_ctl = sys_read32(HOSC_CTL);

    cap = (hosc_ctl >> 17) & 0xff;  //bit17~24

    return cap;
}


/*!
 * \brief set the HOSC capacitance
 * \n  capacitance is x10 fixed value
 */
extern void soc_set_hosc_cap(int cap)
{
	int val;
    LOG_I("set hosc cap:%d.%d pf\n", cap / 10, cap % 10);

	val = sys_read32(HOSC_CTL);
	val &= ~(0xFF<<17);
	val |= (cap << 17);
	sys_write32(val, HOSC_CTL);

    udelay(100);

	LOG_I("HOSC_CTL = 0x%x HOSCLDO_CTL = 0x%x\n", sys_read32(HOSC_CTL), sys_read32(HOSCLDO_CTL));

}

#if 0
void soc_cmu_init(void)
{
	sys_write32(0x80100218, HOSCLDO_CTL);

	sys_write32(0x04c86e75, HOSC_CTL);

	LOG_I("HOSC_CTL = 0x%x HOSCLDO_CTL = 0x%x\n", sys_read32(HOSC_CTL), sys_read32(HOSCLDO_CTL));

}
#endif

