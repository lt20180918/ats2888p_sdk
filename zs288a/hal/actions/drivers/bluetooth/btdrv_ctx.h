#ifndef _BTDRV_CONTEXT_H_
#define _BTDRV_CONTEXT_H_


extern int bt_stack_vs_write_bb_reg(uint32_t addr, uint32_t val);
extern int bt_stack_vs_read_bb_reg(uint32_t addr, uint8_t size);
extern int bt_stack_vs_write_rf_reg(uint16_t addr, uint16_t val);
extern int bt_stack_vs_read_rf_reg(uint16_t addr, uint8_t size);
int bt_bqb_vs_write_bb_reg(uint32_t addr, uint32_t val);
int bt_bqb_vs_read_bb_reg(uint32_t addr, uint8_t size);
int bt_bqb_vs_write_rf_reg(uint16_t addr, uint16_t val);
int bt_bqb_vs_read_rf_reg(uint16_t addr, uint8_t size);

bool bt_bqb_is_in_test(void);

bool bt_bqb_is_test_cpu1(void);

void btdrv_run_fcc(void * p1, void * p2, void * p3);

int btdrv_fcc_init(void);
int btdrv_fcc_exit(void);


#endif /*_BTDRV_CONTEXT_H_*/

