

#ifndef _MISC_H_
#define _MISC_H_

void hex_dump_str(unsigned int *buf, unsigned int len);
unsigned int check_sum(unsigned int *pbuf, unsigned int len);
int xip_check(void);

extern int dhry_main(void);
extern void coremark_main(void);

#endif