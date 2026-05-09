/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file dynamic voltage and frequency scaling interface
 */

#ifndef	_DVFS_H_
#define	_DVFS_H_

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#ifndef _ASMLANGUAGE

/* DTS config for DVFS */
#define DVFSNODE	DT_NODELABEL(dvfs)
#define DVFSPROP(prop)	DT_PROP(DVFSNODE, prop)
#define DVFS_HAS_PROP(prop)	DT_NODE_HAS_PROP(DVFSNODE, prop)

#define DVFS_LEVEL_CNT DVFSPROP(dvfs_level_num)
#define LEVELID_ARRAY DVFSPROP(level_id_array)
#define CPUFREQ_ARRAY DVFSPROP(cpu_freq_array)

#define DSP_DVFS_LEVEL_CNT DVFSPROP(dsp_dvfs_level_num)
#define DSP_LEVELID_ARRAY DVFSPROP(dsp_level_id_array)
#define DSPFREQ_ARRAY DVFSPROP(dsp_freq_array)

/*
 * dvfs levels
 */
#define DVFS_LEVEL_S2                   (10)
#define DVFS_LEVEL_SYS                  (20)
#define DVFS_LEVEL_NORMAL			    (30)
#define DVFS_LEVEL_PERFORMANCE		    (40)
#define DVFS_LEVEL_MID_PERFORMANCE		(50)
#define DVFS_LEVEL_HIGH_PERFORMANCE	    (60)
#define DVFS_LEVEL_ULTRA_PERFORMANCE  (70)

#define DVFS_EVENT_PRE_CHANGE		(1)
#define DVFS_EVENT_POST_CHANGE		(2)

#if defined CONFIG_SOC_FALCON
struct dvfs_freqs {
	uint8_t state; /* DVFS_EVENT_PRE_CHANGE / DVFS_EVENT_POST_CHANGE */
	uint8_t old_level;
	uint8_t new_level;
};
#else
struct dvfs_freqs {
	uint8_t state;
	uint16_t old_volt;
	uint16_t new_volt;
};
#endif

#if defined CONFIG_SOC_FALCON
struct dvfs_level {
	uint8_t level_id;
	uint8_t enable_cnt;
	uint16_t cpu_freq;
	uint16_t vdd_volt;
};
#else
struct dvfs_level {
	uint8_t level_id;
	uint8_t enable_cnt;
	uint16_t freq;
	uint16_t vdd_volt;
};
#endif

struct dvfs_manager {
#if defined CONFIG_SOC_FALCON
	struct k_sem lock;
#endif
	uint8_t cur_dvfs_idx;
	uint8_t default_dvfs_idx;
	struct dvfs_level *dvfs_level_tbl;
};

#if defined CONFIG_SOC_FALCON
struct dvfs_level_max {
	uint16_t cpu_freq;
	uint16_t vdd_volt;
};
#else
struct dvfs_level_max {
	uint16_t freq;
	uint16_t vdd_volt;
};
#endif

/**
 * struct dvfs_drv_data
 * @brief The meta data which related to Actions DVFS.
 */
#if defined CONFIG_SOC_FALCON
struct dvfs_drv_data {
	struct dvfs_level default_soc_dvfs_table[DVFS_LEVEL_CNT];
	struct dvfs_manager g_dvfs;
};
#else
struct dvfs_drv_data {
	struct k_sem lock;
	struct dvfs_level default_cpu_dvfs_table[DVFS_LEVEL_CNT];
	struct dvfs_manager g_dvfs_cpu;
	struct dvfs_level default_dsp_dvfs_table[DVFS_LEVEL_CNT];
	struct dvfs_manager g_dvfs_dsp;
};
#endif

/**
 * struct dvfs_config_data
 * @brief The hardware data that related to Actions DVFS
 */
#if defined CONFIG_SOC_FALCON
struct dvfs_config_data {
    uint32_t level_cnt;
    const uint8_t *levelid_array;
    const uint16_t *cpufreq_array;
};
#else
struct dvfs_config_data {
    uint32_t cpu_level_cnt;
    const uint8_t *cpu_levelid_array;
    const uint16_t *cpufreq_array;
    uint32_t dsp_level_cnt;
    const uint8_t *dsp_levelid_array;
	const uint16_t *dspfreq_array;
};
#endif

/**
 * @brief Type definition of DVFS API function for get info by level id.
 * See get_info() for argument descriptions.
 */
typedef struct dvfs_level *(*dvfs_api_get_info_by_id)(const struct device *dev, int level_id);


/**
 * @brief Type definition of DVFS API function for get current level.
 * See get_current_level() for argument descriptions.
 */
typedef int (*dvfs_api_get_current_level)(const struct device *dev);

/**
 * @brief Type definition of DVFS API function for set dvfs level.
 * See set_dvfs_level() for argument descriptions.
 */
typedef int (*dvfs_api_set_level)(const struct device *dev, int level_id, const char *user_info);

/**
 * @brief Type definition of DVFS API function for unset dvfs level.
 * See unset_dvfs_level() for argument descriptions.
 */
typedef int (*dvfs_api_unset_level)(const struct device *dev, int level_id, const char *user_info);


/**
 * @brief DVFS driver API
 *
 * This is the mandatory API any DVFS driver needs to expose.
 */
__subsystem struct dvfs_driver_api {
	dvfs_api_get_info_by_id get_info_by_id;
	dvfs_api_get_current_level get_current_level;
	dvfs_api_set_level set_level;
	dvfs_api_unset_level unset_level;
#ifdef CONFIG_SOC_EAGLE
	dvfs_api_get_info_by_id dsp_get_info_by_id;
	dvfs_api_get_current_level dsp_get_current_level;	
	dvfs_api_set_level dsp_set_level;
	dvfs_api_unset_level dsp_unset_level;
#endif
};

/**
 * @brief Get dvfs infor by dvfs level id.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param level_id  level id value.
 *
 * @retval dvfs level infor
 * @retval NULL If a parameter with an invalid value has been provided.
 */
static inline struct dvfs_level *get_info(const struct device *dev, int level_id)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->get_info_by_id(dev, level_id);
}

/**
 * @brief Get current dvfs level.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 *
 * @retval current dvfs level
 */
static inline int get_current_level(const struct device *dev)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->get_current_level(dev);
}

/**
 * @brief Set dvfs level.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param level_id  level id value.
 * @param user_info user info
 *
 * @retval 0 success, else fail
 */
static inline int set_dvfs_level(const struct device *dev, int level_id, const char *user_info)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->set_level(dev, level_id, user_info);
}

/**
 * @brief Unset dvfs level.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param level_id  level id value.
 * @param user_info user info
 *
 * @retval 0 success, else fail
 */
static inline int unset_dvfs_level(const struct device *dev, int level_id, const char *user_info)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->unset_level(dev, level_id, user_info);
}

#ifdef CONFIG_SOC_EAGLE
static inline struct dvfs_level *dsp_get_info(const struct device *dev, int level_id)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->dsp_get_info_by_id(dev, level_id);
}

static inline int dsp_get_current_level(const struct device *dev)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->dsp_get_current_level(dev);
}

static inline int dsp_set_dvfs_level(const struct device *dev, int level_id, const char *user_info)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->dsp_set_level(dev, level_id, user_info);
}

static inline int dsp_unset_dvfs_level(const struct device *dev, int level_id, const char *user_info)
{
	const struct dvfs_driver_api *api =
				(const struct dvfs_driver_api *)dev->api;

	return api->dsp_unset_level(dev, level_id, user_info);
}
#endif

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL

#ifdef CONFIG_DVFS_SECTION_CTX_IN_SRAM
#define __dvfs_notifier_data __in_section_unique(sleep.noinit)
#define __dvfs_notifier_func __in_section_unique(sleepfunc)
#else
#define __dvfs_notifier_data
#define __dvfs_notifier_func __ramfunc
#endif

struct dvfs_notifier {
	sys_dnode_t node;
	void (*dvfs_notify_func_t)(void *user_data, struct dvfs_freqs *dvfs_freq);
	void *user_data;
};

int dvfs_register_notifier(struct dvfs_notifier *notifier);
int dvfs_unregister_notifier(struct dvfs_notifier *notifier);

#if 0
#define dvfs_get_info_by_level_id(level_id) ((device_get_binding(DEVICE_DT_NAME(DVFSNODE)) != NULL)?get_info(device_get_binding(DEVICE_DT_NAME(DVFSNODE)), level_id):(NULL))
#define dvfs_get_current_level() ((device_get_binding(DEVICE_DT_NAME(DVFSNODE)) != NULL)?get_current_level(device_get_binding(DEVICE_DT_NAME(DVFSNODE))):(0))
#define dvfs_set_level(level_id, user_info) ((device_get_binding(DEVICE_DT_NAME(DVFSNODE)) != NULL)?set_dvfs_level(device_get_binding(DEVICE_DT_NAME(DVFSNODE)), level_id, user_info):(-1))
#define dvfs_unset_level(level_id, user_info) ((device_get_binding(DEVICE_DT_NAME(DVFSNODE)) != NULL)?unset_dvfs_level(device_get_binding(DEVICE_DT_NAME(DVFSNODE)), level_id, user_info):(-1))
#endif

extern struct dvfs_level *dvfs_get_info_by_level_id(int level_id);
extern int dvfs_get_current_level(void);
extern int dvfs_set_level(int level_id, const char *user_info);
extern int dvfs_unset_level(int level_id, const char *user_info);
extern void dvfs_dump_freqvolt_table(void);

#if defined CONFIG_SOC_EAGLE
extern struct dvfs_level *dsp_dvfs_get_info_by_level_id(int level_id);
extern int dsp_dvfs_get_current_level(void);
extern int dsp_dvfs_set_level(int level_id, const char *user_info);
extern int dsp_dvfs_unset_level(int level_id, const char *user_info);
#endif
#else

#define dvfs_get_current_level()							({ 0; })
#define dvfs_set_level(level_id, user_info)					({ 0; })
#define dvfs_unset_level(level_id, user_info)				({ 0; })
#define dvfs_get_info_by_level_id(level_id)					({ 0; })
#define dvfs_register_notifier(notifier)					({ 0; })
#define dvfs_unregister_notifier(notifier)					({ 0; })
#define dvfs_dump_freqvolt_table()							({ 0; })
#if defined CONFIG_SOC_EAGLE
#define dsp_dvfs_get_current_level()						({ 0; })
#define dsp_dvfs_set_level(level_id, user_info)				({ 0; })
#define dsp_dvfs_unset_level(level_id, user_info)			({ 0; })
#define dsp_dvfs_get_info_by_level_id(level_id)				({ 0; })
#endif

#endif	/* CONFIG_ACTS_DVFS_DYNAMIC_LEVEL */


#endif /* _ASMLANGUAGE */

#endif /* _DVFS_H_	*/
