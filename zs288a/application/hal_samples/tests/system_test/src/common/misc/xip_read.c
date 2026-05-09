

#include <zephyr/kernel.h>

#define XIP_TEST_BUF	(unsigned int *)0x10000000
#define XIP_TEST_LEN	0x80000
#define TEST_FAIL_DUMP_LEN  0x1000
static unsigned int g_ck_sum;


void hex_dump_str(unsigned int *buf, unsigned int len)
{
	int i;	
	for(i = 0; i < len/4; i++) {
		if((i&0x7)==0){
			printk("%08x:",(unsigned int)buf+i*4);
		}
		printk("%08x ", buf[i]);
		if( (i&0x7)==7 )
			printk("\n");
	}
	printk("\n");
}

unsigned int check_sum(unsigned int *pbuf, unsigned int len)
{
	unsigned int ck = 0, i;
	for(i = 0; i < len/4; i++)
		ck += pbuf[i];
	return ck;
}

int xip_check(void)
{
	unsigned int ck;
	ck = check_sum(XIP_TEST_BUF, XIP_TEST_LEN);
	if(ck != g_ck_sum){
		printk("xip check 0x%x!=0x%x:\n", ck, g_ck_sum);
		hex_dump_str(XIP_TEST_BUF, TEST_FAIL_DUMP_LEN);		
		return 0;
	}else{
		return 1;
	}
}

/* soc sleep init */
static int xip_init(void)
{
	g_ck_sum = check_sum(XIP_TEST_BUF, XIP_TEST_LEN);
	printk("xip_init=0x%x:\n", g_ck_sum);
	hex_dump_str(XIP_TEST_BUF, TEST_FAIL_DUMP_LEN);
	return 0;
}

SYS_INIT(xip_init, APPLICATION, 92);