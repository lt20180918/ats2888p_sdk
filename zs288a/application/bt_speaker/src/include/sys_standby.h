#ifndef SYS_STANDBY_H
#define SYS_STANDBY_H



void wakelock_init(void);

void wakelock_deinit(void);

void wakelock_reset_counter(void);

void wakelock_change_remain_time(int index, int new_time);

void wakelock_set_auto_powerdown(bool activate);

#endif
