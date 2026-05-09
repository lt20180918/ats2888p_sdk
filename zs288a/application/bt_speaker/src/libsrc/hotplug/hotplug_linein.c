
#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "hotpug_manager"
#endif

#include <os_common_api.h>
#include <msg_manager.h>
#include <string.h>
#include "hotplug_manager_private.h"
#include <drivers/input/input_dev.h>

typedef struct detect_state{
	uint8_t prev_state;
	uint8_t stable_state;
	uint8_t detect_cnt;
}detect_state_t;

struct linein_det_context{
	detect_state_t aux_state;
	detect_state_t earphone_state;
	detect_state_t guitar_state;
	detect_state_t mic_state;

	struct device* linein_det_dev;
};

enum{
	AUX_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_AUX_MASK,
	AUX_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_AUX_MASK,

	EARPHONE_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_EARPHONE_MASK,
	EARPHONE_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_EARPHONE_MASK,

	GUITAR_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_GUITAR_MASK,
	GUITAR_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_GUITAR_MASK,
	
	MIC_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_MIC_MASK,
	MIC_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_MIC_MASK,
};

static struct linein_det_context linein_det_context = {0};

/******************************************************************************************/
/*Aux hotplug detect*/
/******************************************************************************************/
static int _aux_get_state(void *hotplug_device)
{
	int state = HOTPLUG_NONE;
	uint32_t ret = 0;

	struct input_value det_val = {0};

	if(!linein_det_context.linein_det_dev)
		return state;

	input_dev_inquiry(linein_det_context.linein_det_dev, &det_val);

	ret = det_val.linein.state & LINEIN_DET_AUX_MASK;
	if(AUX_PLUGIN == ret)
		state = HOTPLUG_IN;
	else if(AUX_PLUGOUT == ret)
		state = HOTPLUG_OUT;
	
	return state;
}

int _aux_hotplug_detect(void *hotplug_device)
{
	int report_state = HOTPLUG_NONE;
	int state = HOTPLUG_NONE;

	state = _aux_get_state(hotplug_device);

	if (HOTPLUG_NONE == state) {
		goto exit;
	}

	if (state == linein_det_context.aux_state.prev_state) 
	{	
		linein_det_context.aux_state.detect_cnt++;
		if (linein_det_context.aux_state.detect_cnt == 3) 
		{
			linein_det_context.aux_state.detect_cnt = 0;
			if (state != linein_det_context.aux_state.stable_state) 
			{	/*连续检测到3次则记录为stable state*/
				linein_det_context.aux_state.stable_state = state;
				report_state = linein_det_context.aux_state.stable_state;
			}
		}
	}
	else 
	{
		linein_det_context.aux_state.detect_cnt = 0;
		linein_det_context.aux_state.prev_state = state;
	}

exit:
	return report_state;
}

static const struct hotplug_device_t aux_hotplug_device = {
	.type = HOTPLUG_AUX,
	.inst_index = 0,
	.get_state = _aux_get_state,
	.hotplug_detect = _aux_hotplug_detect,
};

__unused static int _hotplug_aux_init(void)
{
	int state =  _aux_get_state((void *)&aux_hotplug_device);
	if(HOTPLUG_NONE == state)
	{
		SYS_LOG_ERR("aux hotplug dev not found\n");
		return -ENODEV;
	}

	if (state == HOTPLUG_IN) {
		linein_det_context.aux_state.stable_state = HOTPLUG_IN;
	} 
	else if (state == HOTPLUG_OUT) {
		linein_det_context.aux_state.stable_state = HOTPLUG_OUT;
	} 
	SYS_LOG_INF("aux init state: %d\n", linein_det_context.aux_state.stable_state);
	return hotplug_device_register(&aux_hotplug_device);
}


/******************************************************************************************/
/*Earphone hotplug detect*/
/******************************************************************************************/
static int _earphone_get_state(void *hotplug_device)
{
	int state = HOTPLUG_NONE;
	uint32_t ret = 0;

	struct input_value det_val = {0};

	if(!linein_det_context.linein_det_dev)
		return state;

	input_dev_inquiry(linein_det_context.linein_det_dev, &det_val);

	ret = det_val.linein.state & LINEIN_DET_EARPHONE_MASK;
	if(EARPHONE_PLUGIN == ret)
		state = HOTPLUG_IN;
	else if(EARPHONE_PLUGOUT == ret)
		state = HOTPLUG_OUT;
	
	return state;
}
int _earphone_hotplug_detect(void *hotplug_device)
{
	int report_state = HOTPLUG_NONE;
	int state = HOTPLUG_NONE;

	state = _earphone_get_state(hotplug_device);

	if (HOTPLUG_NONE == state) {
		goto exit;
	}

	if (state == linein_det_context.earphone_state.prev_state) 
	{	
		linein_det_context.earphone_state.detect_cnt++;
		if (linein_det_context.earphone_state.detect_cnt == 3) 
		{
			linein_det_context.earphone_state.detect_cnt = 0;
			if (state != linein_det_context.earphone_state.stable_state) 
			{	/*连续检测到3次则记录为stable state*/
				linein_det_context.earphone_state.stable_state = state;
				report_state = linein_det_context.earphone_state.stable_state;
			}
		}
	}
	else 
	{
		linein_det_context.earphone_state.detect_cnt = 0;
		linein_det_context.earphone_state.prev_state = state;
	}

exit:
	return report_state;
}

static const struct hotplug_device_t earphone_hotplug_device = {
	.type = HOTPLUG_EARPHONE,
	.inst_index = 0,
	.get_state = _earphone_get_state,
	.hotplug_detect = _earphone_hotplug_detect,
};

__unused static int _hotplug_earphone_init(void)
{
	int state =  _earphone_get_state((void *)&earphone_hotplug_device);
	if(HOTPLUG_NONE == state)
	{
		SYS_LOG_ERR("earphone hotplug dev not found\n");
		return -ENODEV;
	}

	if (state == HOTPLUG_IN) {
		linein_det_context.earphone_state.stable_state = HOTPLUG_IN;
	} 
	else if (state == HOTPLUG_OUT) {
		linein_det_context.earphone_state.stable_state = HOTPLUG_OUT;
	} 
	SYS_LOG_INF("earphone init state: %d\n", linein_det_context.earphone_state.stable_state);
	return hotplug_device_register(&earphone_hotplug_device);
}


/******************************************************************************************/
/*Guitar hotplug detect*/
/******************************************************************************************/
static int _guitar_get_state(void *hotplug_device)
{
	int state = HOTPLUG_NONE;
	uint32_t ret = 0;

	struct input_value det_val = {0};

	if(!linein_det_context.linein_det_dev)
		return state;

	input_dev_inquiry(linein_det_context.linein_det_dev, &det_val);

	ret = det_val.linein.state & LINEIN_DET_GUITAR_MASK;
	if(GUITAR_PLUGIN == ret)
		state = HOTPLUG_IN;
	else if(GUITAR_PLUGOUT == ret)
		state = HOTPLUG_OUT;
	
	return state;
}

int _guitar_hotplug_detect(void *hotplug_device)
{
	int report_state = HOTPLUG_NONE;
	int state = HOTPLUG_NONE;

	state = _guitar_get_state(hotplug_device);

	if (HOTPLUG_NONE == state) {
		goto exit;
	}

	if (state == linein_det_context.guitar_state.prev_state) 
	{	
		linein_det_context.guitar_state.detect_cnt++;
		if (linein_det_context.guitar_state.detect_cnt == 3) 
		{
			linein_det_context.guitar_state.detect_cnt = 0;
			if (state != linein_det_context.guitar_state.stable_state) 
			{	/*连续检测到3次则记录为stable state*/
				linein_det_context.guitar_state.stable_state = state;
				report_state = linein_det_context.guitar_state.stable_state;
			}
		}
	}
	else 
	{
		linein_det_context.guitar_state.detect_cnt = 0;
		linein_det_context.guitar_state.prev_state = state;
	}

exit:
	return report_state;
}

static const struct hotplug_device_t guitar_hotplug_device = {
	.type = HOTPLUG_GUITAR,
	.inst_index = 0,
	.get_state = _guitar_get_state,
	.hotplug_detect = _guitar_hotplug_detect,
};

__unused static int _hotplug_guitar_init(void)
{
	int state =  _guitar_get_state((void *)&guitar_hotplug_device);
	if(HOTPLUG_NONE == state )
	{
		SYS_LOG_ERR("guitar hotplug dev not found\n");
		return -ENODEV;
	}

	if (state == HOTPLUG_IN) {
		linein_det_context.guitar_state.stable_state = HOTPLUG_IN;
	} 
	else if (state == HOTPLUG_OUT) {
		linein_det_context.guitar_state.stable_state = HOTPLUG_OUT;
	} 
	SYS_LOG_INF("guitar init state: %d\n", linein_det_context.guitar_state.stable_state);
	return hotplug_device_register(&guitar_hotplug_device);
}

/******************************************************************************************/
/*Mic hotplug detect*/
/******************************************************************************************/
static int _mic_get_state(void *hotplug_device)
{
	int state = HOTPLUG_NONE;
	uint32_t ret = 0;

	struct input_value det_val = {0};

	if(!linein_det_context.linein_det_dev)
		return state;

	input_dev_inquiry(linein_det_context.linein_det_dev, &det_val);

	ret = det_val.linein.state & LINEIN_DET_MIC_MASK;
	if(MIC_PLUGIN == ret)
		state = HOTPLUG_IN;
	else if(MIC_PLUGOUT == ret)
		state = HOTPLUG_OUT;
	
	return state;
}

int _mic_hotplug_detect(void *hotplug_device)
{
	int report_state = HOTPLUG_NONE;
	int state = HOTPLUG_NONE;

	state = _mic_get_state(hotplug_device);

	if (HOTPLUG_NONE == state) {
		goto exit;
	}

	if (state == linein_det_context.mic_state.prev_state) 
	{	
		linein_det_context.mic_state.detect_cnt++;
		if (linein_det_context.mic_state.detect_cnt == 3) 
		{
			linein_det_context.mic_state.detect_cnt = 0;
			if (state != linein_det_context.mic_state.stable_state) 
			{	/*连续检测到3次则记录为stable state*/
				linein_det_context.mic_state.stable_state = state;
				report_state = linein_det_context.mic_state.stable_state;
			}
		}
	}
	else 
	{
		linein_det_context.mic_state.detect_cnt = 0;
		linein_det_context.mic_state.prev_state = state;
	}

exit:
	return report_state;
}

static const struct hotplug_device_t mic_hotplug_device = {
	.type = HOTPLUG_MIC,
	.inst_index = 0,
	.get_state = _mic_get_state,
	.hotplug_detect = _mic_hotplug_detect,
};

__unused static int _hotplug_mic_init(void)
{
	int state =  _mic_get_state((void *)&mic_hotplug_device);
	if(HOTPLUG_NONE == state )
	{
		SYS_LOG_ERR("mic hotplug dev not found\n");
		return -ENODEV;
	}

	if (state == HOTPLUG_IN) {
		linein_det_context.mic_state.stable_state = HOTPLUG_IN;
	} 
	else if (state == HOTPLUG_OUT) {
		linein_det_context.mic_state.stable_state = HOTPLUG_OUT;
	} 
	SYS_LOG_INF("mic init state: %d\n", linein_det_context.mic_state.stable_state);
	return hotplug_device_register(&mic_hotplug_device);
}

/******************************************************************************************/
/*module init*/
/******************************************************************************************/
int hotplug_linein_det_init(void)
{
	memset(&linein_det_context, 0, sizeof(struct linein_det_context));

	linein_det_context.linein_det_dev = (struct device *)DEVICE_DT_GET_OR_NULL(LINEINDET_NODE); 
	if (!linein_det_context.linein_det_dev) {
		SYS_LOG_ERR("linein hotplug dev not found\n");
		return -ENODEV;
	}
	input_dev_enable(linein_det_context.linein_det_dev);
	
#ifdef CONFIG_AUX_HOTPLUG
	_hotplug_aux_init();
#endif
#ifdef CONFIG_EARPHONE_HOTPLUG
	_hotplug_earphone_init();
#endif
#ifdef CONFIG_GUITAR_HOTPLUG
	_hotplug_guitar_init();
#endif
#ifdef CONFIG_MIC_HOTPLUG
	_hotplug_mic_init();
#endif
	
	return 0;
}


