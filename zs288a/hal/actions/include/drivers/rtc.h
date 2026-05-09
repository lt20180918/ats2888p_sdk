/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for RTC(Real Time Clock) Drivers
 */

#ifndef _RTC_H_
#define _RTC_H_
#include <zephyr/types.h>
#include <zephyr/device.h>
#include <zephyr/sys/util.h>

#ifdef __cplusplus
extern "C" {
#endif


/* DTS config for RTC */
#define RTCNODE	DT_NODELABEL(rtc0)
#define RTCPROP(prop)	DT_PROP(RTCNODE, prop)
#define RTC_HAS_PROP(prop)	DT_NODE_HAS_PROP(RTCNODE, prop)

#define RTC_REGISTER_BASE DT_REG_ADDR(RTCNODE)


#define RTC_DEFAULT_INIT_TIME	      (1483200000)	/* 2016.12.31  16:00:00 */

/* RTC Control Register */
#define	RTC_CTL_ALIP                  BIT(0)
#define	RTC_CTL_ALIE                  BIT(1)
#define RTC_CTL_4HZ_CLK_SEL_SHIFT     (2)
#define RTC_CTL_4HZ_CLK_SEL_MASK      (3 << RTC_CTL_4HZ_CLK_SEL_SHIFT)
#define RTC_CTL_4HZ_CLK_SEL(x)        ((x) << RTC_CTL_4HZ_CLK_SEL_SHIFT)
#define RTC_CTL_4HZ_CLK_HCL        	RTC_CTL_4HZ_CLK_SEL(0)
#define RTC_CTL_4HZ_CLK_32KHZ         RTC_CTL_4HZ_CLK_SEL(1)
#define RTC_CTL_4HZ_CLK_HOSC          RTC_CTL_4HZ_CLK_SEL(2)

#define	RTC_CTL_CALEN                 BIT(4)
#define	RTC_CTL_LEAP                  BIT(7)
#define RTC_CTL_32KHZ_SEL             BIT(16) /* 0: LOSC 32KHZ; 1 EXT_32KHZ */
#define RTC_CTL_CAL_CLK_SEL           BIT(17) /* 0: 4HZ; 1: 100HZ */
#define	RTC_CTL_TESTEN                BIT(18)

#define RTC_MS_SHIRT                  (0) /* millisecode x 10 */
#define RTC_MS_MASK                   (0x7f << RTC_MS_SHIRT)

#define RTC_MS(x)                     (((x) & RTC_MS_MASK) >> RTC_MS_SHIRT)
#define RTC_MS_MUL10(x)               (RTC_MS(x) * 10)
#define RTC_MS_DIV10(x)               (((x) / 10) << RTC_MS_SHIRT)

#define RTC_YMD_Y_SHIFT		          (16)
#define RTC_YMD_Y_MASK		          (0x7f << RTC_YMD_Y_SHIFT)
#define RTC_YMD_M_SHIFT		          (8)
#define RTC_YMD_M_MASK		          (0xf << RTC_YMD_M_SHIFT)
#define RTC_YMD_D_SHIFT		          (0)
#define RTC_YMD_D_MASK		          (0x1f << RTC_YMD_D_SHIFT)

#define RTC_YMD_Y(ymd)		          (((ymd) & RTC_YMD_Y_MASK) >> RTC_YMD_Y_SHIFT)
#define RTC_YMD_M(ymd)		          (((ymd) & RTC_YMD_M_MASK) >> RTC_YMD_M_SHIFT)
#define RTC_YMD_D(ymd)		          (((ymd) & RTC_YMD_D_MASK) >> RTC_YMD_D_SHIFT)
#define RTC_YMD_VAL(y, m, d)	      (((y) << RTC_YMD_Y_SHIFT) | ((m) << RTC_YMD_M_SHIFT) | ((d) << RTC_YMD_D_SHIFT))

#define RTC_HMS_H_SHIFT		          (16)
#define RTC_HMS_H_MASK		          (0x1f << RTC_HMS_H_SHIFT)
#define RTC_HMS_M_SHIFT		          (8)
#define RTC_HMS_M_MASK		          (0x3f << RTC_HMS_M_SHIFT)
#define RTC_HMS_S_SHIFT		          (0)
#define RTC_HMS_S_MASK		          (0x3f << RTC_HMS_S_SHIFT)

#define RTC_HMS_H(hms)		          (((hms) & RTC_HMS_H_MASK) >> RTC_HMS_H_SHIFT)
#define RTC_HMS_M(hms)		          (((hms) & RTC_HMS_M_MASK) >> RTC_HMS_M_SHIFT)
#define RTC_HMS_S(hms)		          (((hms) & RTC_HMS_S_MASK) >> RTC_HMS_S_SHIFT)

#define RTC_HMS_VAL(h, m, s)	      (((h) << RTC_HMS_H_SHIFT) | ((m) << RTC_HMS_M_SHIFT) | ((s) << RTC_HMS_S_SHIFT))

#define RTC_REGS_UPDATE_MAGIC         (0xA596)
#define RTC_REGS_UPDATE_OK	          (0x5A69)

#define RTC_CONFIG_PERIOD_ALARM_TIMEOUT_MS    (1000)

enum acts_rtc_clock_src {
	RTC_CLKSRC_HOSC_4HZ = 0,
	RTC_CLKSRC_HCL_LOSC_100HZ,
	RTC_CLKSRC_HCL_100HZ,
	RTC_CLKSRC_LOSC_100HZ,
};

struct acts_rtc_controller {
	volatile uint32_t ctrl;
	volatile uint32_t regupdata;
	volatile uint32_t ms_alarm;
	volatile uint32_t hms_alarm;
	volatile uint32_t ymd_alarm;
	volatile uint32_t ms; /* millisecond x 10 */
	volatile uint32_t hms;
	volatile uint32_t ymd;
};

/*!
 * struct rtc_time
 * @brief The structure to discribe TIME
 */
struct rtc_time {
	uint8_t tm_sec; /* rtc second 0-59 */
	uint8_t tm_min; /* rtc minute 0-59 */
	uint8_t tm_hour; /* rtc hour 0-23 */
	uint8_t tm_mday; /* rtc day 1-31 */
	uint8_t tm_mon; /* rtc month 1-12 */
	uint8_t tm_wday;  /* day of the week  */
	uint16_t tm_year; /* rtc year */
	uint16_t tm_ms; /* rtc milisecond 0 ~ 999 */
};

/* @brief The function to translate seconds time (UTC) to rtc time. */
void rtc_time_to_tm(uint32_t time, struct rtc_time *tm);
/* @brief Check the rtc time is valid or not. */
int rtc_valid_tm(struct rtc_time *tm);
/* @brief The function to translate the rtc time to seconds time (UTC). */
int rtc_tm_to_time(struct rtc_time *tm, uint32_t *time);
/* @brief The function to print the rtc time. */
void print_rtc_time(struct rtc_time *tm);
/* @brief The number of days in the month.*/
int rtc_month_days(unsigned int month, unsigned int year);

/*!
 * struct rtc_alarm_config
 * @brief The structure to configure the alarm function.
 */
struct rtc_alarm_config {
	struct rtc_time alarm_time;         /*!< The alarm time setting */
	void (*cb_fn)(const void *cb_data);	/*!< Pointer to function to call when alarm value matches current RTC value */
	const void *cb_data;                /*!< The callback data */
};

/*!
 * struct rtc_alarm_period_config
 * @brief The structure to configure the period alarm function.
 */
struct rtc_alarm_period_config {
	uint16_t tm_msec;                   /*!< period milliseconds */
	uint8_t tm_sec;                     /*!< period seconds */
	void (*cb_fn)(const void *cb_data);	/*!< Pointer to function to call when alarm value matches current RTC value */
	const void *cb_data;                /*!< The callback data */
};

/*!
 * struct rtc_alarm_config
 * @brief The current alarm status
 */
struct rtc_alarm_status {
	struct rtc_time alarm_time;         /*!< The alarm time setting */
	bool is_on;                         /*!< Alarm on status */
};


struct acts_rtc_data {
	struct acts_rtc_controller *base;
	void (*alarm_cb_fn)(const void *cb_data);
	const void *cb_data;
	struct rtc_alarm_period_config period_config;
	bool alarm_en;
	uint8_t alarm_wakeup : 1; /* System wakeup from RTC alarm indicator */
	uint8_t is_need_sync : 1; /* If 1 to sync ahb clock */
	uint8_t is_set_sync : 1; /* Set the RTC time to ensure that it waits for 3 rtc clk(30ms) before entering sleep mode */
	uint32_t syc_st_cycle;
	uint32_t set_st_ms;	
};

struct acts_rtc_config {
	struct acts_rtc_controller *base;
	uint8_t rtc_clk_source;
	void (*irq_config)(void);
};


struct rtc_driver_api {
	void (*enable)(const struct device *dev);
	void (*disable)(const struct device *dev);
	int (*get_time)(const struct device *dev, struct rtc_time *tm);
	int (*set_time)(const struct device *dev, const struct rtc_time *tm);
	int (*set_alarm)(const struct device *dev, struct rtc_alarm_config *config, bool enable);
	int (*set_period_alarm)(const struct device *dev, struct rtc_alarm_period_config *config, bool enable);
	int (*get_alarm)(const struct device *dev, struct rtc_alarm_status *sts);
	bool (*is_alarm_wakeup)(const struct device *dev);
};

/**
 * @brief Enable the RTC module
 *
 * @param dev: Pointer to the device structure for the driver instance.
 *
 *  @return  N/A
 */
static inline void rtc_enable(const struct device *dev)
{
	const struct rtc_driver_api *api = dev->api;

	api->enable(dev);
}

/**
 * @brief Disable the RTC module
 *
 * @param dev: Pointer to the device structure for the driver instance.
 *
 *  @return  N/A
 */
static inline void rtc_disable(const struct device *dev)
{
	const struct rtc_driver_api *api = dev->api;

	api->disable(dev);
}

/**
 * @brief Get the RTC time
 *
 * @param dev: Pointer to the device structure for the driver instance.
 * @param tm: Pointer to rtc time structure
 *
 *  @return  0 on success, negative errno code on fail.
 */
static inline int rtc_get_time(const struct device *dev, struct rtc_time *tm)
{
	const struct rtc_driver_api *api = dev->api;

	return api->get_time(dev, tm);
}

/**
 * @brief Set the RTC time
 *
 * @param dev: Pointer to the device structure for the driver instance.
 * @param tm: Pointer to rtc time structure
 *
 *  @return  0 on success, negative errno code on fail.
 */
static inline int rtc_set_time(const struct device *dev, const struct rtc_time *tm)
{
	const struct rtc_driver_api *api = dev->api;

	return api->set_time(dev, tm);
}

/**
 * @brief Set the alarm time
 *
 * @param dev: Pointer to the device structure for the driver instance.
 * @param config: Pointer to rtc alarm configuration
 *
 *  @return  0 on success, negative errno code on fail.
 */
static inline int rtc_set_alarm(const struct device *dev, struct rtc_alarm_config *config, bool enable)
{
	const struct rtc_driver_api *api = dev->api;

	return api->set_alarm(dev, config, enable);
}

/**
 * @brief Set the period alarm time
 *
 * @param dev: Pointer to the device structure for the driver instance.
 * @param config: Pointer to rtc period alarm configuration
 *
 *  @return  0 on success, negative errno code on fail.
 */
static inline int rtc_set_period_alarm(const struct device *dev,
					struct rtc_alarm_period_config *config, bool enable)
{
	const struct rtc_driver_api *api = dev->api;

	return api->set_period_alarm(dev, config, enable);
}

/**
 * @brief Get the alarm time setting
 *
 * @param dev: Pointer to the device structure for the driver instance.
 * @param tm: Pointer to rtc time structure
 *
 *  @return  0 on success, negative errno code on fail.
 */
static inline int rtc_get_alarm(const struct device *dev, struct rtc_alarm_status *sts)
{
	const struct rtc_driver_api *api = dev->api;

	return api->get_alarm(dev, sts);
}

/**
 * @brief Function to get the information that whether wakeup from RTC
 *
 * Moreover, user can distinguish the ALARM wake up event from this API.
 *
 * @param dev Pointer to the device structure for the driver instance.
 *
 * @retval 1 if the rtc interrupt is pending.
 * @retval 0 if no rtc interrupt is pending.
 */
static inline bool rtc_is_alarm_wakeup(const struct device *dev)
{
	struct rtc_driver_api *api = (struct rtc_driver_api *)dev->api;
	return api->is_alarm_wakeup(dev);
}

#ifdef __cplusplus
}
#endif

#endif
