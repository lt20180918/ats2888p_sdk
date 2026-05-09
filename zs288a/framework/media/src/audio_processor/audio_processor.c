/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "audio_processor_inner.h"

typedef enum {
    PROCESS_TYPE_PRE,
    PROCESS_TYPE_POST,
    PROCESS_TYPE_KARAOKE,
} processor_type_e;

typedef struct processor_entry_t {
	uint8_t stream_type;
	const audio_processor_module_t *cur_module; /* current processor */
	const audio_processor_module_t *def_module; /* default processor */
} processor_entry_t;

extern const audio_processor_module_t btcall_preprocessor;
extern const audio_processor_module_t btcall_postprocessor;
extern const audio_processor_module_t music_postprocessor;
extern const audio_processor_module_t karaoke_processor;
extern const audio_processor_module_t uac_live_postprocessor;

static audio_processor_t post_handle;
static audio_processor_t uac_live_post_handle;
static audio_processor_t pre_handle;
static audio_processor_t karaoke_handle;

static processor_entry_t preprocessor_table[] = {
#ifdef CONFIG_VOICE_EFFECT
	{ AUDIO_STREAM_VOICE, &btcall_preprocessor, &btcall_preprocessor, },
#endif
	{ AUDIO_STREAM_DEFAULT, NULL, NULL, },
};

static processor_entry_t postprocessor_table[] = {
#ifdef CONFIG_VOICE_EFFECT
	{ AUDIO_STREAM_VOICE, &btcall_postprocessor, &btcall_postprocessor, },
#endif
#ifdef CONFIG_MUSIC_EFFECT
    { AUDIO_STREAM_USOUND_LIVE_DOWN, &uac_live_postprocessor, &uac_live_postprocessor, },
	{ AUDIO_STREAM_DEFAULT, &music_postprocessor, &music_postprocessor, },
#else
	{ AUDIO_STREAM_DEFAULT, NULL, NULL, },
#endif
};

static processor_entry_t karaoke_processor_table[] = {
#ifdef CONFIG_KARAOKE_EFFECT
	{ AUDIO_STREAM_KARAOKE, &karaoke_processor, &karaoke_processor, },
#endif
	{ AUDIO_STREAM_DEFAULT, NULL, NULL, },
};

static processor_entry_t *_find_processor_entry(processor_entry_t *table, unsigned int size, uint8_t stream_type)
{
	processor_entry_t *entry = NULL;
	unsigned int i;

	for (i = 0; i < size; i++) {
		if (table[i].stream_type == stream_type) {
			entry = &table[i];
			break;
		}
	}

	return entry;
}

static const audio_processor_module_t *_find_processor(processor_entry_t *table, unsigned int size, uint8_t stream_type)
{
	processor_entry_t *entry = _find_processor_entry(table, size, stream_type);
	const audio_processor_module_t *module = NULL;

	if (!entry && stream_type != AUDIO_STREAM_DEFAULT)
		entry = _find_processor_entry(table, size, AUDIO_STREAM_DEFAULT);

	if (entry)
		module = entry->cur_module ? entry->cur_module : entry->def_module;

	return module;
}

int audio_preprocessor_register(audio_processor_module_t *module, uint8_t stream_type)
{
	processor_entry_t *entry = _find_processor_entry(preprocessor_table, ARRAY_SIZE(preprocessor_table), stream_type);
	if (!entry)
		return -ENOENT;

	entry->cur_module = module;
	return 0;
}

int audio_preprocessor_unregister(audio_processor_module_t *module, uint8_t stream_type)
{
	processor_entry_t *entry = _find_processor_entry(preprocessor_table, ARRAY_SIZE(preprocessor_table), stream_type);
	if (!entry)
		return -ENOENT;

	if (entry->cur_module != module)
		return -EPERM;

	entry->cur_module = entry->def_module;
	return 0;
}

int audio_postprocessor_register(audio_processor_module_t *module, uint8_t stream_type)
{
	processor_entry_t *entry = _find_processor_entry(postprocessor_table, ARRAY_SIZE(postprocessor_table), stream_type);
	if (!entry)
		return -ENOENT;

	entry->cur_module = module;
	return 0;
}

int audio_postprocessor_unregister(audio_processor_module_t *module, uint8_t stream_type)
{
	processor_entry_t *entry = _find_processor_entry(postprocessor_table, ARRAY_SIZE(postprocessor_table), stream_type);
	if (!entry)
		return -ENOENT;

	if (entry->cur_module != module)
		return -EPERM;

	entry->cur_module = entry->def_module;
	return 0;
}

static void *_audio_processor_open(void *init_param, uint8_t stream_type, processor_type_e processor_type)
{
	audio_processor_t *handle = NULL;
	const audio_processor_module_t *module = NULL;
	int ret;

    switch(processor_type) {
    case PROCESS_TYPE_KARAOKE:
        module = _find_processor(karaoke_processor_table, ARRAY_SIZE(karaoke_processor_table), stream_type);
		handle = &karaoke_handle;
        break;
    case PROCESS_TYPE_PRE:
        module = _find_processor(preprocessor_table, ARRAY_SIZE(preprocessor_table), stream_type);
		handle = &pre_handle;
        break;
    default:
        module = _find_processor(postprocessor_table, ARRAY_SIZE(postprocessor_table), stream_type);
        if(stream_type == AUDIO_STREAM_USOUND_LIVE_DOWN) {
    		handle = &uac_live_post_handle;
        } else {
            handle = &post_handle;
        }
        break;
    }

	if (!module)
		return NULL;

	ret = module->initialize(handle, init_param);
	if (ret) {
		//SYS_LOG_ERR("processor (t=%d) of stream_type [%u] initialize failed (ret=%d)", processor_type, stream_type, ret);
		return NULL;
	}

	SYS_LOG_INF("id=0x%x, name=%s, version=%u.%u.%u",
			module->id, module->name,
			AUDIO_PROCESSOR_VER_MAJOR(module->version),
			AUDIO_PROCESSOR_VER_MINOR(module->version),
			AUDIO_PROCESSOR_VER_PATCHLEVEL(module->version));

	handle->module = module;
	return handle;
}

void *audio_preprocessor_open(audio_preprocessor_init_param_t *init_param)
{
	return _audio_processor_open(init_param, init_param->stream_type, PROCESS_TYPE_PRE);
}

void *audio_postprocessor_open(audio_postprocessor_init_param_t *init_param)
{
	return _audio_processor_open(init_param, init_param->stream_type, PROCESS_TYPE_POST);
}

void *audio_karaoke_processor_open(audio_postprocessor_init_param_t *init_param)
{
	return _audio_processor_open(init_param, init_param->stream_type, PROCESS_TYPE_KARAOKE);
}

int audio_processor_close(void *handle)
{
	audio_processor_t *processor_handle = handle;
	int ret;

	if (!processor_handle)
		return -EINVAL;

	ret = processor_handle->module->destroy(processor_handle);

	return ret;
}

int audio_processor_enable(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

#ifdef CONFIG_DSP
	if (processor_handle->module->enable)
		return processor_handle->module->enable(processor_handle);
#endif

	return 0;
}

int audio_processor_disable(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

#ifdef CONFIG_DSP
	if (processor_handle->module->disable)
		return processor_handle->module->disable(processor_handle);
#endif

	return 0;
}

int audio_processor_pause(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

#ifdef CONFIG_DSP
	if (processor_handle->module->pause)
		return processor_handle->module->pause(processor_handle);
#endif

	return 0;
}

int audio_processor_resume(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

#ifdef CONFIG_DSP
	if (processor_handle->module->resume)
		return processor_handle->module->resume(processor_handle);
#endif

	return 0;
}

int audio_processor_process(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return 0;

#ifdef CONFIG_DSP
	if (processor_handle->module->process)
		return processor_handle->module->process(handle);

	return 0;
#else
	return processor_handle->module->process(handle);
#endif
}

int audio_processor_flush(void *handle)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return 0;

#ifdef CONFIG_DSP
	if (processor_handle->module->flush)
		return processor_handle->module->flush(handle);

	return 0;
#else
	return processor_handle->module->flush(handle);
#endif
}

int audio_processor_get_parameter(void *handle, int pname, void *param, unsigned int psize)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

	if (processor_handle->module->get_parameter)
		return processor_handle->module->get_parameter(processor_handle, pname, param, psize);

	return -ENOSYS;
}

int audio_processor_set_parameter(void *handle, int pname, void *param, unsigned int psize)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

	if (processor_handle->module->set_parameter)
		return processor_handle->module->set_parameter(processor_handle, pname, param, psize);

	return -ENOSYS;
}

int audio_processor_dump(void *handle, int data_tag, struct acts_ringbuf *data_buf)
{
	audio_processor_t *processor_handle = handle;

	if (!processor_handle)
		return -EINVAL;

	if (processor_handle->module->dump)
		return processor_handle->module->dump(handle, data_tag, data_buf);

	return -ENOSYS;
}
