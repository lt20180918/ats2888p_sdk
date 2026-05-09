/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.

 * Author: wh<wanghui@actions-semi.com>
 *
 * Change log:
 *	2017/7/7: Created by wh.
 */
#include <zephyr/kernel.h>
#include <zephyr/init.h>


static K_KERNEL_STACK_DEFINE(sys_low_prio_work_q_stack,
			     CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE);

struct k_work_q k_sys_low_prio_work_q;

static int sys_low_prio_work_q_init(void)
{	
	struct k_work_queue_config cfg = {
		.name = "syslowprioworkq",
		.no_yield = IS_ENABLED(CONFIG_SYSTEM_WORKQUEUE_NO_YIELD),
	};

	k_work_queue_start(&k_sys_low_prio_work_q,
			    sys_low_prio_work_q_stack,
			    K_KERNEL_STACK_SIZEOF(sys_low_prio_work_q_stack),
			    14, &cfg);
	return 0;
}

SYS_INIT(sys_low_prio_work_q_init, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);


int os_low_prio_work_schedule(struct k_work_delayable *dwork, int delay)
{

	int ret = k_work_schedule_for_queue(&k_sys_low_prio_work_q, dwork, K_MSEC(delay));

	return ret;
}


int os_low_prio_work_submit(struct k_work *work)
{
   int ret = k_work_submit_to_queue(&k_sys_low_prio_work_q, work);

   return ret;
}


int os_low_prio_work_reschedule(struct k_work_delayable *dwork, int delay)
{
	return(k_work_reschedule_for_queue(&k_sys_low_prio_work_q, dwork, K_MSEC(delay)));
}



