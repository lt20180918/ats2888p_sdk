#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <property_manager.h>

#define DEFAULT_CONTEXTS	(BT_AUDIO_CONTEXT_UNSPECIFIED | \
				BT_AUDIO_CONTEXT_CONVERSATIONAL | \
				BT_AUDIO_CONTEXT_MEDIA)

enum CFG_TYPE_LC3_INTERVAL  //CFG = CONFIG
{
    LC3_INTERVAL_10000US = 0,   // 10ms
    LC3_INTERVAL_7500US,     	// 7.5ms
};

#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
static uint8_t LC3_Interval = LC3_INTERVAL_7500US;//LC3_INTERVAL_10000US;
#else
static uint8_t LC3_Interval = LC3_INTERVAL_10000US;
#endif

static uint32_t sink_location = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;

static int leaudio_cap_init(void)
{
	struct bt_audio_capabilities_2 caps = {0};
	struct bt_audio_capability *cap;

	caps.source_cap_num = 1;
	caps.sink_cap_num = 1;

	/* Audio Source */
	cap = &caps.cap[0];
	cap->format = BT_AUDIO_CODEC_LC3;
	cap->channels = BT_AUDIO_CHANNEL_COUNTS_1;
	cap->frames = 1;

	if (LC3_Interval == LC3_INTERVAL_7500US) {
		cap->samples = bt_supported_sampling_from_khz(16)|
				bt_supported_sampling_from_khz(32)|
				bt_supported_sampling_from_khz(48);
		cap->octets_min = 30;
		cap->octets_max = 74;
		cap->durations = bt_supported_frame_durations_from_ms(7, false);
	} else{
		cap->samples = bt_supported_sampling_from_khz(16) |
				bt_supported_sampling_from_khz(32)|
				bt_supported_sampling_from_khz(48);
		cap->octets_min = 40;
		cap->octets_max = 120;
		cap->durations = BT_SUPPORTED_FRAME_DURATION_10MS;
	}
	cap->preferred_contexts = DEFAULT_CONTEXTS;
	caps.source_available_contexts = DEFAULT_CONTEXTS;
	caps.source_supported_contexts = DEFAULT_CONTEXTS;
	caps.source_locations = BT_AUDIO_LOCATIONS_FL;

	/* Audio Sink */
	cap = &caps.cap[1];
	cap->format = BT_AUDIO_CODEC_LC3;
	cap->channels = BT_AUDIO_CHANNEL_COUNTS_1;
	if ((sink_location == BT_AUDIO_LOCATIONS_FR) ||
		(sink_location == BT_AUDIO_LOCATIONS_FL)) {
		cap->frames = 1;
	}else {
		cap->frames = 2;
	}

	cap->samples = bt_supported_sampling_from_khz(16) |
			bt_supported_sampling_from_khz(24) |
			bt_supported_sampling_from_khz(32) |
			bt_supported_sampling_from_khz(48);

	if (LC3_Interval == LC3_INTERVAL_7500US) {
		cap->octets_min = 90;
		cap->octets_max = 90;
		cap->durations = bt_supported_frame_durations_from_ms(7, false);
	}else{
		cap->octets_min = 40;
		cap->octets_max = 155;
		cap->durations = BT_SUPPORTED_FRAME_DURATION_10MS;
	}
	cap->preferred_contexts = DEFAULT_CONTEXTS;
	caps.sink_available_contexts = DEFAULT_CONTEXTS;
	caps.sink_supported_contexts = DEFAULT_CONTEXTS;
	if ((sink_location == BT_AUDIO_LOCATIONS_FR) ||
		(sink_location == BT_AUDIO_LOCATIONS_FL)) {
		caps.sink_locations = sink_location;
	}else {
		caps.sink_locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
	}


	SYS_LOG_INF("samples: 0x%x, channels: %d, frames: %d, sink_locations: %d\n",
		cap->samples, cap->channels, cap->frames, caps.sink_locations);

	return bt_manager_umr_server_cap_init(&caps);
}

static int leaudio_qos_init(void)
{
	struct bt_audio_preferred_qos_default qos;
	uint32_t delay;

	qos.framing = BT_AUDIO_UNFRAMED_SUPPORTED;
	qos.phy = BT_AUDIO_PHY_2M;
	qos.rtn = 3;

	/* Audio Source */
	if (LC3_Interval == LC3_INTERVAL_7500US) {
		qos.latency = 8;
		delay = 7500;
	} else {
		qos.latency = 10;
		delay = 10000;
	}

	delay += 2000;	// TODO: optimize
	qos.delay_min = delay;
	qos.delay_max = 40000;	/* 40ms at most */
	qos.preferred_delay_min = delay;
	qos.preferred_delay_max = 40000;	/* 40ms at most */

	bt_manager_umr_server_qos_init(true, &qos);

	/* Audio Sink */
	delay = 10000;	// TODO: optimize
	qos.delay_min = delay;
	qos.delay_max = 40000;	/* 40ms at most */
	qos.preferred_delay_min = delay;
	qos.preferred_delay_max = 40000;	/* 40ms at most */

	bt_manager_umr_server_qos_init(false, &qos);

	return 0;
}

int bt_le_audio_init(void)
{
	struct bt_audio_role role = {0};
	char le_audio_name[16]="\0";
	int ret = 0;

	ret = property_get(CFG_BLE_AUDIO, le_audio_name, sizeof(le_audio_name));
	if (ret < 0) {
		strcpy(le_audio_name, "FALCON_LEA");
	}

	bt_manager_umr_set_name(le_audio_name);

#if 0
	/* master */
	role.num_master_conn = 1;
	role.unicast_client = 1;
	role.volume_controller = 1;
	role.media_device = 1;
	role.disable_name_match = 1;
#endif

#ifdef CONFIG_BT_LE_AUDIO
	/* slave */
	role.num_slave_conn = 1;
	role.unicast_server = 1;
	role.volume_renderer = 1;
	role.microphone_device = 1;
	role.media_controller = 1;
	role.call_terminal = 1;

	role.set_member = 1;
	role.set_rank = 1;
	role.set_size = 1;

	role.encryption = 1;

	role.adv_enable_when_disconnect = 1;

#ifdef CONFIG_BT_BLE
	role.adv_enable_by_TDM = 1;
#else
	role.adv_enable_by_TDM = 0;
#endif

#endif

	/*
	 * broadcast: support broadcast_source and broadcast_sink
	 */
	role.broadcast_sink = 1;
	role.broadcast_source = 1;

	SYS_LOG_INF("\n");

	bt_manager_lea_init(&role);

	leaudio_cap_init();
	leaudio_qos_init();

	bt_manager_umr_start();

	return 0;
}

int bt_le_audio_exit(void)
{
	SYS_LOG_INF("\n");

	bt_manager_umr_stop();

	bt_manager_lea_exit();

	return 0;
}
