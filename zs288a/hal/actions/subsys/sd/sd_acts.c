/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <drivers/sdhc_acts.h>
#include <sd/sd_acts.h>
#include <sd/sdmmc_acts.h>
#include <zephyr/sd/sd_spec.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/pm/device.h>

#include "sd_utils_acts.h"
#include "sd_init_acts.h"
#include "sd_ops_acts.h"

LOG_MODULE_REGISTER(sd, CONFIG_SD_LOG_LEVEL);

#ifdef CONFIG_PM_DEVICE
#define MAX_SD_NUM                        DT_NUM_INST_STATUS_OKAY(actions_acts_sdhc)
#define SD_WORKQ_STACK_SIZE               1536

static K_KERNEL_STACK_DEFINE(sd_workq_stack, (MAX_SD_NUM * SD_WORKQ_STACK_SIZE));
static struct sd_data sd_data_acts[MAX_SD_NUM] = {0};
static int sd_acts_register_pm_data(const struct device *sdhc_dev,
                                    struct sd_card *card);
extern int sdhc_acts_pm_control(const struct device *dev,
                                enum pm_device_action action);
#ifdef CONFIG_SD_SLEEP_ENABLE
extern int card_read_status(struct sd_card *card, uint32_t *status);
extern int card_stop_block_transmission(struct sd_card *card, bool is_write);
extern int sd_support_sleep(struct sd_card *card);
#endif
#endif

/* Idle all cards on bus. Can be used to clear errors on cards */
static inline int sd_idle(struct sd_card *card)
{
	struct sdhc_command cmd = {0};

	/* Reset card with CMD0 */
	cmd.opcode = SD_GO_IDLE_STATE;
	cmd.arg = 0x0;
	cmd.response_type = (SD_RSP_TYPE_NONE | SD_SPI_RSP_TYPE_R1);
	cmd.timeout_ms = CONFIG_SD_CMD_TIMEOUT;
	return sdhc_request(card->sdhc, &cmd, NULL);
}

/* Sends CMD8 during SD initialization */
static int sd_send_interface_condition(struct sd_card *card)
{
	struct sdhc_command cmd = {0};
	int ret;
	uint32_t resp;

	cmd.opcode = SD_SEND_IF_COND;
	cmd.arg = SD_IF_COND_VHS_3V3 | SD_IF_COND_CHECK;
	cmd.response_type = (SD_RSP_TYPE_R7 | SD_SPI_RSP_TYPE_R7);
	cmd.timeout_ms = CONFIG_SD_CMD_TIMEOUT;
	ret = sdhc_request(card->sdhc, &cmd, NULL);
	if (ret) {
		LOG_DBG("SD CMD8 failed with error %d", ret);
		/* Retry */
		return SD_RETRY;
	}
	if (card->host_props.is_spi) {
		resp = cmd.response[1];
	} else {
		resp = cmd.response[0];
	}
	if ((resp & 0xFF) != SD_IF_COND_CHECK) {
		LOG_INF("Legacy card detected, no CMD8 support");
		/* Retry probe */
		return SD_RETRY;
	}
	if ((resp & SD_IF_COND_VHS_MASK) != SD_IF_COND_VHS_3V3) {
		/* Card does not support 3.3V */
		return -ENOTSUP;
	}
	LOG_DBG("Found SDHC with CMD8 support");
	card->flags |= SD_SDHC_FLAG;
	return 0;
}

/* Sends CMD59 to enable CRC checking for SD card in SPI mode */
static int sd_enable_crc(struct sd_card *card)
{
	struct sdhc_command cmd = {0};

	/* CMD59 for CRC mode is only valid for SPI hosts */
	__ASSERT_NO_MSG(card->host_props.is_spi);
	cmd.opcode = SD_SPI_CRC_ON_OFF;
	cmd.arg = 0x1; /* Enable CRC */
	cmd.response_type = SD_SPI_RSP_TYPE_R1;
	cmd.timeout_ms = CONFIG_SD_CMD_TIMEOUT;
	return sdhc_request(card->sdhc, &cmd, NULL);
}

/*
 * Perform init required for both SD and SDIO cards.
 * This function performs the following portions of SD initialization
 * - CMD0 (SD reset)
 * - CMD8 (SD voltage check)
 */
static int sd_common_init(struct sd_card *card)
{
	int ret;

	/* Reset card with CMD0 */
	ret = sd_idle(card);
	if (ret) {
		LOG_ERR("Card error on CMD0");
		return ret;
	}
	/* Perform voltage check using SD CMD8 */
	ret = sd_retry(sd_send_interface_condition, card, CONFIG_SD_RETRY_COUNT);
	if (ret == -ETIMEDOUT) {
		if (!card->info_seg_off)
			LOG_INF("Card does not support CMD8, assuming legacy card");
		return sd_idle(card);
	} else if (ret) {
		LOG_ERR("Card error on CMD 8");
		return ret;
	}
	if (card->host_props.is_spi &&
		IS_ENABLED(CONFIG_SDHC_SUPPORTS_SPI_MODE)) {
		/* Enable CRC for spi commands using CMD59 */
		ret = sd_enable_crc(card);
	}
	return ret;
}

static int sd_init_io(struct sd_card *card)
{
	struct sdhc_io *bus_io = &card->bus_io;
	int ret;

	/* SD clock should start gated */
	bus_io->clock = 0;
	/* SPI requires SDHC PUSH PULL, and open drain buses use more power */
	bus_io->bus_mode = SDHC_BUSMODE_PUSHPULL;
	bus_io->power_mode = SDHC_POWER_ON;
	bus_io->bus_width = SDHC_BUS_WIDTH1BIT;
	/* Cards start with legacy timing and 3.3V signalling at power on */
	bus_io->timing = SDHC_TIMING_LEGACY;
	bus_io->signal_voltage = SD_VOL_3_3_V;

	/* Toggle power to card to reset it */
	LOG_DBG("Resetting power to card");
	bus_io->power_mode = SDHC_POWER_OFF;
	ret = sdhc_set_io(card->sdhc, bus_io);
	if (ret) {
		LOG_ERR("Could not disable card power via SDHC");
		return ret;
	}
	sd_delay(card->host_props.power_delay);
	bus_io->power_mode = SDHC_POWER_ON;
	ret = sdhc_set_io(card->sdhc, bus_io);
	if (ret) {
		LOG_ERR("Could not disable card power via SDHC");
		return ret;
	}
	/* After reset or init, card voltage should be 3.3V */
	card->card_voltage = SD_VOL_3_3_V;
	/* Reset card flags */
	card->flags = 0U;
	/* Delay so card can power up */
	sd_delay(card->host_props.power_delay);
	/* Start bus clock */
	bus_io->clock = SDMMC_CLOCK_400KHZ;
	ret = sdhc_set_io(card->sdhc, bus_io);
	if (ret) {
		LOG_ERR("Could not start bus clock");
		return ret;
	}
	return 0;
}

/* check card insert by sending status cmd */
static bool sd_card_is_inserted_by_cmd(struct sd_card *card)
{
	int retries;

	k_mutex_lock(&card->lock, K_FOREVER);

	for (retries = 0; retries < CONFIG_SD_STATUS_RETRY_COUNT; retries++) {
		if (sdmmc_check_status(card) == 0) {
			k_mutex_unlock(&card->lock);
			return true;
		} else {
			LOG_DBG("card status err");
		}
	}

	k_mutex_unlock(&card->lock);

	return false;
}

/* check card insert or not */
static bool sd_card_insert_state(const struct device *sdhc_dev, struct sd_card *card)
{
	bool ret = false;
	int  cd_gpios_sta = sdhc_card_present(sdhc_dev);

	/* assume emmc always insert state */
	if (card->type == CARD_MMC)
		return true;

	/* if cd_gpios is not configed, use status cmd to check insert */
	if (cd_gpios_sta < 0) {

		/* check sdcard insert by status cmd */
		if (sd_card_is_inserted_by_cmd(card)) {
			return true;
		} else {

			/* when card has actions from plugout to insert,
			 * status cmd cannot check insert state due to not initailized.
			 * So need reinitailized it.
			 */
			card->info_seg_off = true;
			if (sd_init(sdhc_dev, card) == 0) {
				LOG_INF("%s: %s init ok", __func__, sdhc_dev->name);
				ret = true;
			}
			card->info_seg_off = false;
		}
	}

	/* if cd_gpios is configed, use cd_gpios to check insert */
	if (cd_gpios_sta == 1)
		return true;

	return ret;
}

/*
 * Performs init flow described in section 3.6 of SD specification.
 */
static int sd_command_init(struct sd_card *card)
{
	int ret;

	/*
	 * We must wait 74 clock cycles, per SD spec, to use card after power
	 * on. At 400000KHz, this is a  185us delay. Wait 1ms to be safe.
	 */
	sd_delay(1);


	/*
	 * Start card initialization and identification
	 * flow described in section 3.6 of SD specification
	 * Common to SDIO and SDMMC. Some eMMC chips break the
	 * specification and expect something like this too.
	 */
	ret = sd_common_init(card);
	if (ret) {
		return ret;
	}

#ifdef CONFIG_SDIO_STACK
	/* Attempt to initialize SDIO card */
	if (!sdio_card_init(card)) {
		return 0;
	}
#endif /* CONFIG_SDIO_STACK */
#ifdef CONFIG_SDMMC_STACK
	/* Attempt to initialize SDMMC card */
	if (!sdmmc_card_init(card)) {
		return 0;
	}
#endif /* CONFIG_SDIO_STACK */
#ifdef CONFIG_MMC_STACK
	ret = sd_idle(card);
	if (ret) {
		LOG_ERR("Card error on CMD0");
		return ret;
	}
	if (!mmc_card_init(card)) {
		return 0;
	}
#endif /* CONFIG_MMC_STACK */
#ifdef CONFIG_SDMMC_STACK_ACTS
	/* Attempt to initialize SDMMC card */
	if (!sdmmc_card_init(card)) {
		return 0;
	}
#endif /* CONFIG_SDMMC_STACK_ACTS */
#ifdef CONFIG_MMC_STACK_ACTS
	ret = sd_idle(card);
	if (ret) {
		LOG_ERR("Card error on CMD0");
		return ret;
	}
	if (!mmc_card_init(card)) {
		return 0;
	}
#endif /* CONFIG_MMC_STACK_ACTS */
	/* Unknown card type */
	return -ENOTSUP;
}

/* Initializes SD/SDIO card */
int sd_init(const struct device *sdhc_dev, struct sd_card *card)
{
	int ret;

	if ((!sdhc_dev) || (!card)) {
		return -ENODEV;
	}
	card->sdhc = sdhc_dev;
	ret = sdhc_get_host_props(card->sdhc, &card->host_props);
	if (ret) {
		LOG_ERR("SD host controller returned invalid properties");
		return ret;
	}

	if (!card->mutex_init_flag) {
		/* init card mutex */
		ret  = k_mutex_init(&card->lock);
		ret |= k_mutex_init(&card->rw_lock);
		if (ret) {
			LOG_DBG("Could not init card mutex");
			return ret;
		}
		card->mutex_init_flag = true;
	}
	ret = k_mutex_lock(&card->lock, K_MSEC(CONFIG_SD_INIT_TIMEOUT));
	if (ret) {
		LOG_ERR("Timeout while trying to acquire card mutex");
		return ret;
	}

	/* Initialize SDHC IO with defaults */
	ret = sd_init_io(card);
	if (ret) {
		k_mutex_unlock(&card->lock);
		return ret;
	}

#ifdef CONFIG_PM_DEVICE
	/* register data structure and functions for sd pm control */
	sd_acts_register_pm_data(sdhc_dev, card);
#endif

	/*
	 * SD protocol is stateful, so we must account for the possibility
	 * that the card is in a bad state. The return code SD_RESTART
	 * indicates that the initialization left the card in a bad state.
	 * In this case the subsystem takes the following steps:
	 * - set card status to error
	 * - re init host I/O (will also toggle power to the SD card)
	 * - retry initialization once more
	 * If initialization then fails, the sd_init routine will assume the
	 * card is inaccessible
	 */
	ret = sd_command_init(card);
	if (ret == SD_RESTART) {
		/* Reset I/O, and retry sd initialization once more */
		card->status = CARD_ERROR;
		/* Reset I/O to default */
		ret = sd_init_io(card);
		if (ret) {
			LOG_ERR("Failed to reset SDHC I/O");
			k_mutex_unlock(&card->lock);
			return ret;
		}
		ret = sd_command_init(card);
		if (ret) {
			LOG_ERR("Failed to init SD card after I/O reset");
			k_mutex_unlock(&card->lock);
			return ret;
		}
	} else if (ret != 0) {
		/* Initialization failed */
		k_mutex_unlock(&card->lock);
		card->status = CARD_ERROR;
		return ret;
	}
	/* Card initialization succeeded. */
	card->status = CARD_INITIALIZED;
	card->on_high_performance = false;
	card->next_rw_offs = CARD_INVALID_OFFSET;
#ifdef CONFIG_SD_SLEEP_ENABLE
	card->sleep_pending = false;
	card->is_low_power = false;

	/* if not in rw state, go to sleep */
	if (sd_support_sleep(card)) {
		k_work_reschedule_for_queue(&card->sd_workq,
	                                &card->timer,
	                                K_MSEC(CONFIG_SD_IDLE_SLEEP_MS));
	}
#endif

	/* Unlock card mutex */
	ret = k_mutex_unlock(&card->lock);
	if (ret) {
		LOG_DBG("Could not unlock card mutex");
		return ret;
	}
	return ret;
}

/* Return true if card is present, false otherwise */
bool sd_is_card_present(const struct device *sdhc_dev)
{
	if (!sdhc_dev) {
		return false;
	}
	return sdhc_card_present(sdhc_dev) != 0;
}

/*
 * @brief Polling sdcard status, contains insert status and comm status.
 * If card has actions of plug in or out, print info.
 * If card error, start card self recovery.
 *
 * @param sdhc_dev SD host controller to check for card presence on
 * @param card SD card structure for this card
 * @retval true card can be access
 * @retval false card is not access, may be plug out or error
 */
bool sd_poll_card_status(const struct device *sdhc_dev, struct sd_card *card)
{
	/* sdhc_dev need be first registed in card, then can use it */
	if ((!sdhc_dev) || (!card) || (card->sdhc != sdhc_dev)) {
		return false;
	}

	if (!sd_card_insert_state(sdhc_dev, card)) {
		/* when card is plugged out, print info */
		if (card->insert) {
			LOG_INF("%s plug out", sdhc_dev->name);
		}
		card->insert = false;
		card->status = CARD_ERROR;

		return false;
	} else {
		/* when card is inserted, print info */
		if (card->insert == false) {
			LOG_INF("%s plug in", sdhc_dev->name);
		}
		card->insert = true;
	}

	if ((card->insert) && (card->status == CARD_ERROR)) {
		if (sd_init(sdhc_dev, card) == 0) {
			LOG_INF("%s init ok", sdhc_dev->name);
		} else {
			LOG_ERR("%s init failed", sdhc_dev->name);
		}
	}

	if (card->status == CARD_INITIALIZED)
		return true;
	else
		return false;
}

#ifdef CONFIG_PM_DEVICE
static bool sd_acts_check_data_registered(const struct device *sdhc_dev,
                                          struct sd_card *card)
{
	struct sd_data *p_sd_data = &sd_data_acts[0];

	for (int i = 0; i < MAX_SD_NUM; i++) {
		if ((p_sd_data->card == card) &&
			(p_sd_data->host_controller == sdhc_dev) &&
			(p_sd_data->used_flag)) {
			return true;
		}
		p_sd_data++;
	}

	return false;
}

static int sd_acts_find_available_data_struct(void)
{
	struct sd_data *p_sd_data = &sd_data_acts[0];

	for (int i = 0; i < MAX_SD_NUM; i++) {
		if (p_sd_data->used_flag == 0) {
			return i;
		}
		p_sd_data++;
	}

	return -1;
}

static bool sd_card_resume_is_permitted(const struct device *sdhc_dev, struct sd_card *card)
{
	bool ret = false;
	int  cd_gpios_sta = sdhc_card_present(sdhc_dev);

	/* assume emmc always permitted state */
	if (card->type == CARD_MMC)
		return true;

	if (cd_gpios_sta != 0)
		return true;

	return ret;
}

static void sd_acts_resume_work(struct k_work *work)
{
	int ret;
	unsigned int cyc;
	struct sd_card *card = CONTAINER_OF(work, struct sd_card, work);

	if (card->suspend){
		card->resume = true;
		cyc = k_cycle_get_32();
		sdhc_acts_pm_control(card->sdhc, PM_DEVICE_ACTION_RESUME);
		if (sd_card_resume_is_permitted(card->sdhc, card) == true) {
			ret = sd_init(card->sdhc, card);
			if (ret < 0) {
				LOG_ERR("resume card failed, sdhc=%p, card=%p", card->sdhc, card);
			}
		}
		cyc = k_cycle_get_32() - cyc;
		LOG_INF("sd card resume use =%d ms\n", k_cyc_to_ms_ceil32(cyc));
		card->resume = false;
		card->suspend = false;
	}
}

#ifdef CONFIG_SD_SLEEP_ENABLE
int sd_support_sleep(struct sd_card *card)
{
	return (card->type == CARD_MMC && card->ext_csd.rev >= 3);
}

static int sd_sleep_awake(struct sd_card *card, int is_sleep)
{
	int ret;
	struct sdhc_command cmd = {0};

	cmd.opcode = MMC_SLEEP_AWAKE;
	cmd.response_type = SD_RSP_TYPE_R1b;
	cmd.timeout_ms = CONFIG_SD_CMD_TIMEOUT;
	cmd.arg = card->relative_addr << 16;
	if (is_sleep) {
		cmd.arg |= (1 << 15);
	}

	ret = sdhc_request(card->sdhc, &cmd, NULL);
	if (ret) {
		LOG_ERR("sleep/wakeup failed, err %d", ret);
	}

	return ret;
}

static int sd_select_card(struct sd_card *card, bool sel)
{
	struct sdhc_command cmd = {0};
	int ret;

	LOG_DBG("%s, sel=%d, rca=0x%x", __func__, sel, card->relative_addr);

	cmd.opcode = SD_SELECT_CARD;
	cmd.timeout_ms = CONFIG_SD_CMD_TIMEOUT;
	if (sel) {
		cmd.arg = ((card->relative_addr) << 16U);
		cmd.response_type = SD_RSP_TYPE_R1;
	} else {
		cmd.arg = 0;
		cmd.response_type = SD_RSP_TYPE_NONE;
	}

	ret = sdhc_request(card->sdhc, &cmd, NULL);
	if (ret) {
		LOG_ERR("CMD7 failed");
		return ret;
	}

	return 0;
}

static int sd_acts_enter_low_power(struct sd_card *card)
{
	int ret;
	uint32_t status = 0;

	card->is_low_power = true;

	if (card->on_high_performance) {
		ret = card_read_status(card, &status);
		if (!ret) {
			status = SD_R1_CURRENT_STATE(status);
			if ((status == SDMMC_R1_SEND_DATA) || (status == SDMMC_R1_RECIVE_DATA)) {
				LOG_DBG("stop trans then entering sleep, status:0x%x ", status);
				card_stop_block_transmission(card, (status == SDMMC_R1_SEND_DATA) ? true : false);
				card->next_rw_offs = CARD_INVALID_OFFSET;
			}
		} else {
			LOG_ERR("%s, card busy err=%d", __func__, ret);
			return ret;
		}
	}

	ret = sd_select_card(card, false);
	if (ret)
		return ret;

	LOG_DBG("%s", __func__);
	ret = sd_sleep_awake(card, 1);
	if (ret == 0) {
		LOG_INF("sd enter sleep success");
	}

	return ret;
}

int sd_acts_exit_low_power(struct sd_card *card)
{
	int ret;

	LOG_DBG("%s", __func__);

	/* if sd has slept, then we just need send cmd to wake */
	if (!card->is_low_power)
		return 0;

	card->is_low_power = false;

	ret = sd_sleep_awake(card, 0);
	if (ret)
		return ret;

	ret = sd_select_card(card, true);
	if (ret == 0) {
		LOG_INF("sd exit sleep success");
	}

	return ret;
}

static void sd_acts_sleep_work(struct k_work *work)
{
	struct sd_card *card = CONTAINER_OF((struct k_work_delayable *)work,
	                                    struct sd_card,
	                                    timer);
	LOG_DBG("%s", __func__);
	card->sleep_pending = true;
	k_mutex_lock(&card->lock, K_FOREVER);
	sd_acts_enter_low_power(card);
	card->sleep_pending = false;
	k_mutex_unlock(&card->lock);
}
#endif

static int sd_acts_register_pm_data(const struct device *sdhc_dev,
                                    struct sd_card *card)
{
	struct sd_data *p_sd_data;
	bool register_flag = sd_acts_check_data_registered(sdhc_dev, card);
	int idx = sd_acts_find_available_data_struct();
	struct k_work_queue_config wk_cfg = {
		.name = "sd_workq",
		.no_yield = false,
	};

	if (register_flag) {
		return 0; /* no need register again */
	}

	if (idx < 0) {
		LOG_ERR("MAX_SD_NUM is not enough");
		return -1;
	}

	p_sd_data = &sd_data_acts[idx];
	p_sd_data->used_flag = true;
	p_sd_data->host_controller = sdhc_dev;
	p_sd_data->card = card;

	k_work_queue_start(&card->sd_workq,
                       &sd_workq_stack[idx * SD_WORKQ_STACK_SIZE],
                       SD_WORKQ_STACK_SIZE,
                       1,
                       &wk_cfg);
	k_work_init(&card->work, sd_acts_resume_work);
#ifdef CONFIG_SD_SLEEP_ENABLE
	k_work_init_delayable(&card->timer, sd_acts_sleep_work);
#endif

	card->suspend = false;
	card->resume = false;

	return 0;
}

static int sd_acts_pm_control(const struct device *dev,
                              enum pm_device_action action)
{
	struct sd_data *sd = dev->data;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		for (int i = 0; i < MAX_SD_NUM; i++) {
			if (sd->used_flag) {
				k_work_submit_to_queue(&sd->card->sd_workq, &sd->card->work);
				sd++;
			}
		}
		break;

	case PM_DEVICE_ACTION_SUSPEND:
		for (int i = 0; i < MAX_SD_NUM; i++) {
			if (sd->used_flag) {
				if (sd->card->resume) /* if sd resume, can not suspend */
					return -1;
				if (sd->card->rw_lock.lock_count != 0U) { /* card read or write proccessing */
					return -2;
				}
				if (sd->card->lock.lock_count != 0U) { /* card other cmds proccessing */
					return -3;
				}
				#ifdef CONFIG_SD_SLEEP_ENABLE
				/* if card is in the process of sleep, can not suspend */
				if (sd->card->sleep_pending)
					return -4;
				#endif
				sdhc_acts_pm_control(sd->host_controller, PM_DEVICE_ACTION_SUSPEND);
				sd->card->suspend = true;
				sd->card->status = CARD_UNINITIALIZED;
				sd++;
			}
		}
		break;

	default:
		break;
	}

	return 0;
}

PM_DEVICE_DEFINE(sd_acts, sd_acts_pm_control);
DEVICE_DEFINE(sd_acts, "SD", NULL, PM_DEVICE_GET(sd_acts),
              sd_data_acts, NULL, POST_KERNEL, 35, NULL);
#endif
