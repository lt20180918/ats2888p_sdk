
#ifndef BT_DRV_MANAGER_H_
#define BT_DRV_MANAGER_H_

extern uint32_t bt_runing_cnt;

void bt_drv_manager_start(void);
void bt_drv_manager_stop(void);

int btdrv_vs_write_bb_reg(uint32_t addr, uint32_t val);
int btdrv_vs_read_bb_reg(uint32_t addr, uint8_t size);
int btdrv_vs_write_rf_reg(uint16_t addr, uint16_t val);
int btdrv_vs_read_rf_reg(uint16_t addr, uint8_t size);

#endif // BT_DRV_MANAGER_H_
