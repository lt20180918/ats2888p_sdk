# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0


target_sources_ifdef(CONFIG_TTS_MANAGER 
    app PRIVATE tts_manager.c m_stream.c
)