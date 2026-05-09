/*
 * Copyright (c) 2020 Linaro Limited
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DEV_ACTS_H_
#define DEV_ACTS_H_

#if defined CONFIG_SOC_FALCON
#include <dev_falcon.h>
#elif defined CONFIG_SOC_EAGLE
#include <dev_eagle.h>
#endif

#endif /* DEV_ACTS_H_ */
