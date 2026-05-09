/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for SD subsystem
 */

#ifndef ZEPHYR_INCLUDE_SD_SD_H_
#define ZEPHYR_INCLUDE_SD_SD_H_

#include <zephyr/device.h>
#include <drivers/sdhc_acts.h>
#include <zephyr/kernel.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CARD_INVALID_OFFSET               (-1)
#define MMC_SLEEP_AWAKE                   (5)

/**
 * @brief card status. Used interally by subsystem.
 */
enum card_status {
	CARD_UNINITIALIZED = 0, /*!< card has not been initialized */
	CARD_ERROR = 1, /*!< card state is error */
	CARD_INITIALIZED = 2, /*!< card is in valid state */
};

/**
 * @brief card type. Used interally by subsystem.
 */
enum card_type {
	CARD_SDMMC = 0, /*!< SD memory card */
	CARD_SDIO = 1, /*!< SD I/O card */
	CARD_COMBO = 2, /*!< SD memory and I/O card */
	CARD_MMC = 3, /*!< MMC memory card */
};

/**
 * @brief SD card structure
 *
 * This structure is used by the subsystem to track an individual SD
 * device connected to the system. The application may access these
 * fields, but use caution when changing values.
 */
struct sd_card {
	const struct device *sdhc; /*!< SD host controller for card */
	struct sdhc_io bus_io; /*!< Current bus I/O props for SDHC */
	enum sd_voltage card_voltage; /*!< Card signal voltage */
	struct k_mutex lock; /*!< card mutex */
	struct k_mutex rw_lock;
	struct sdhc_host_props host_props; /*!< SDHC host properties */
	uint32_t ocr; /*!< Raw card OCR content */
	struct sd_switch_caps switch_caps; /*!< SD switch capabilities */
	struct mmc_ext_csd ext_csd;	/* mmc v4 extended card specific */
	uint32_t num_io; /*!< I/O function count. 0 for SD cards */
	uint32_t relative_addr; /*!< Card relative address */
	uint32_t block_count; /*!< Number of blocks in SD card */
	uint32_t block_size; /*!< SD block size */
	uint32_t sd_version; /*!< SD specification version */
	uint32_t card_speed; /*!< Card timing mode */
	enum card_status status; /*!< Card status */
	enum card_type type; /*!< Card type */
	uint32_t flags; /*!< Card flags */
	bool     mutex_init_flag;
	bool     insert; /*!< Card insert or not */
	bool     info_seg_off; /* close segments of info to avoid log scrolling screen when sending cmd to check card status */
	uint32_t next_rw_offs; /* record the next read/write block offset for high performance mode */
	uint8_t  on_high_performance : 1; /* indicates that sdcard works on high performance mode */
	uint8_t  prev_is_write : 1; /* record the previous command is read or write for high performance mode */
#ifdef CONFIG_PM_DEVICE
	struct k_work_q sd_workq;
	struct k_work work;
#ifdef CONFIG_SD_SLEEP_ENABLE
	struct k_work_delayable timer;
	bool     sleep_pending;
	bool     is_low_power;
#endif
	bool     suspend;
	bool     resume;
#endif
	uint8_t card_buffer[CONFIG_SD_BUFFER_SIZE]
		__aligned(CONFIG_SDHC_BUFFER_ALIGNMENT); /* Card internal buffer */
};

/* used for sd pm control and flash sd */
struct sd_data {
	const struct device *host_controller;
	struct sd_card *card;
	bool   used_flag;
};

/**
 * @brief Initialize an SD device
 *
 * Initializes an SD device to use with the subsystem. After this call,
 * only the SD card structure is required to access the card.
 * @param sdhc_dev SD host controller device for this card
 * @param card SD card structure for this card
 * @retval 0 card was initialized
 * @retval -ETIMEDOUT: card initialization timed out
 * @retval -EBUSY: card is busy
 * @retval -EIO: IO error while starting card
 */
int sd_init(const struct device *sdhc_dev, struct sd_card *card);

/**
 * @brief checks to see if card is present in the SD slot
 *
 * @param sdhc_dev SD host controller to check for card presence on
 * @retval true card is present
 * @retval false card is not present
 */
bool sd_is_card_present(const struct device *sdhc_dev);

/**
 * @brief Polling sdcard status, contains insert status and comm status.
 * If card has actions of plug in or out, print info.
 * If card error, start card self recovery.
 *
 * @param sdhc_dev SD host controller to check for card presence on
 * @param card SD card structure for this card
 * @retval true card can be access
 * @retval false card is not access, may be plug out or error
 */
bool sd_poll_card_status(const struct device *sdhc_dev, struct sd_card *card);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_SD_SD_H_ */
