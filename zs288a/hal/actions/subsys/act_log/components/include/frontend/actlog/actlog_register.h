/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTLOG_REGISTER_H
#define __ACTLOG_REGISTER_H

#include "actlog_util.h"

#ifndef CONFIG_ACTLOG2
#define CONFIG_ACTLOG_COMPILE_LEVEL 0U
#endif

struct actlog_source_const_data {
	const char *name;
	uint8_t level;
};

ACTLOG_TYPE_SECTION_START_EXTERN(struct actlog_source_const_data, actlog_const);
ACTLOG_TYPE_SECTION_END_EXTERN(struct actlog_source_const_data, actlog_const);

#define _ACTLOG_LEVEL_RESOLVE(...) \
	ACTLOG_EVAL(ACTLOG_LEVEL, \
		  (ACTLOG_GET_ARG_N(2, __VA_ARGS__, ACTLOG_LEVEL)), \
		  (ACTLOG_GET_ARG_N(2, __VA_ARGS__, CONFIG_ACTLOG_COMPILE_LEVEL)))

#define _ACTLOG_MODULE_CONST_DATA_CREATE(_name, _level)			       \
	const ACTLOG_STRUCT_SECTION_ITERABLE_ALTERNATE(actlog_const,		       \
		actlog_source_const_data,					       \
		ACTLOG_ITEM_CONST_DATA(_name)) =				       \
	{								       \
		.name = ACTLOG_STRINGIFY(_name),				       \
		.level = _level						       \
	}

#define ACTLOG_MODULE_DATA_CREATE(_name, _level)			\
	_ACTLOG_MODULE_CONST_DATA_CREATE(_name, _level);	

#define ACT_DO_LOG_MODULE_REGISTER(...) \
		ACTLOG_EVAL(_ACTLOG_LEVEL_RESOLVE(__VA_ARGS__), (1), (0))

#define ACTLOG_MODULE_REGISTER(...)					\
	ACTLOG_FLAG(							\
		ACT_DO_LOG_MODULE_REGISTER(__VA_ARGS__),			\
		(ACTLOG_MODULE_DATA_CREATE(ACTLOG_GET_ARG_N(1, __VA_ARGS__),	\
				      _ACTLOG_LEVEL_RESOLVE(__VA_ARGS__))),\
		() \
	)								\
	ACTLOG_MODULE_DECLARE(__VA_ARGS__)


#define ACTLOG_MODULE_DECLARE(...)						      \
	extern const struct actlog_source_const_data			      \
			ACTLOG_ITEM_CONST_DATA(ACTLOG_GET_ARG_N(1, __VA_ARGS__));     \
									      \
	static const struct actlog_source_const_data *			      \
		__actlog_current_const_data __unused =			      \
			ACT_DO_LOG_MODULE_REGISTER(__VA_ARGS__) ?		      \
			&ACTLOG_ITEM_CONST_DATA(ACTLOG_GET_ARG_N(1, __VA_ARGS__)) :   \
			NULL;						      \
									      \
	static const uint32_t __actlog_level __unused =			      \
					_ACTLOG_LEVEL_RESOLVE(__VA_ARGS__)


static inline uint32_t actlog_const_source_id(const struct actlog_source_const_data *data)
{
	return ((const uint8_t *)data - (uint8_t *)ACTLOG_TYPE_SECTION_START(actlog_const))/
			sizeof(struct actlog_source_const_data);
}

static inline uint32_t actlog_sources_count(void)
{
    return actlog_const_source_id(ACTLOG_TYPE_SECTION_END(actlog_const));
}

static inline const char *actlog_name_get(uint32_t src_id)
{
    const struct actlog_source_const_data *data = ACTLOG_TYPE_SECTION_START(actlog_const);
	return data[src_id].name;
}

static inline const char *actlog_source_name_get(uint8_t src_id)
{
    return src_id < actlog_sources_count() ? actlog_name_get(src_id) : NULL;
}

static inline int actlog_module_num_get(void)
{
    return actlog_sources_count();
}

static inline uint8_t actlog_compiled_level_get(uint8_t src_id)
{
    const struct actlog_source_const_data *data = ACTLOG_TYPE_SECTION_START(actlog_const);
	return data[src_id].level;
}

#endif /* __ACTLOG_REGISTER_H */
