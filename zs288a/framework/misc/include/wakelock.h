

#ifndef __WAKELOCK_H__
#define __WAKELOCK_H__

typedef struct
{
    int lock_state;   	//不同的休眠状态  
    int level;         	//此状态的优先级别  ，数字越大优先级越高
    int remain_time;   	//在此状态的所有锁都释放的情况下还需要再此状态保留多长时间才能进入下一个休眠状态  (ms)
} wakelock_state_t;

typedef void(*wakelock_callback)(wakelock_state_t *cur_state, wakelock_state_t *tar_state);

int sys_wakelock_init(wakelock_state_t * states, int num_state, wakelock_callback cb);

int sys_wakelock_deinit(void);


/*锁定指定的state，并判断是否有state变化，如果有则提交delaywork*/
int sys_wakelock_lock(int lock_state);

/*解锁指定的state，并判断是否有state变化，如果有则提交delaywork*/
int sys_wakelock_unlock(int lock_state);

int sys_wakelock_check_lock_count(int lock_state);


enum STANDBY_STATE_E {
	STANDBY_NORMAL = 1,
	STANDBY_S1,
	STANDBY_S2,
	STANDBY_S3,
};

#endif
