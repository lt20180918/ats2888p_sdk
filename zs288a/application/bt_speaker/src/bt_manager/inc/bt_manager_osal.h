#ifndef __BT_MANAGER_OSAL_H__
#define __BT_MANAGER_OSAL_H__

#include <zephyr/kernel.h>

typedef struct k_work_delayable bt_manager_osal_work_delayable_t;
typedef struct k_work			bt_manager_osal_work_t;
typedef struct k_work_q 		bt_manager_osal_work_q_t;

#define bt_manager_osal_delayed_work_init(dwork, handler) k_work_init_delayable(dwork, handler)

static inline int bt_manager_osal_delayed_work_submit(bt_manager_osal_work_delayable_t *dwork, int32_t delay)
{
	return k_work_reschedule(dwork, SYS_TIMEOUT_MS(delay));
}

static inline int bt_manager_osal_delayed_work_cancel(bt_manager_osal_work_delayable_t *dwork)
{
	struct k_work_sync work_sync;
	k_work_cancel_delayable_sync(dwork, &work_sync);
	//k_work_cancel_delayable(dwork)
	return 0;
}

#define bt_manager_osal_work_init(work, handler) k_work_init(work, handler)

static inline int bt_manager_osal_delayed_work_submit_to_queue(bt_manager_osal_work_q_t *work_q, bt_manager_osal_work_delayable_t *dwork, int32_t delay)
{
	return k_work_reschedule_for_queue(work_q, dwork, SYS_TIMEOUT_MS(delay));
}


static inline int32_t bt_manager_osal_delayed_work_remaining_get(bt_manager_osal_work_delayable_t *dwork)
{
	k_ticks_t rem = k_work_delayable_remaining_get(dwork);

	/* Probably should be ceil32, but was floor32 */
	return k_ticks_to_ms_floor32(rem);
}


#endif
