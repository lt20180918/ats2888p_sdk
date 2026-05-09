/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file os work_q interface
 */

#ifndef __OS_SYS_WORK_Q_API_H__
#define __OS_SYS_WORK_Q_API_H__


int os_low_prio_work_schedule(struct k_work_delayable *dwork, int delay);

int os_low_prio_work_reschedule(struct k_work_delayable *dwork, int delay);

int os_low_prio_work_submit(struct k_work *work);

int os_low_prio_work_reschedule(struct k_work_delayable *dwork, int delay);

#endif /*__OS_SYS_WORK_Q_API_H__*/
