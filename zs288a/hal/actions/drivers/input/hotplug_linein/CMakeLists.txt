# SPDX-License-Identifier: Apache-2.0

zephyr_library_sources_ifdef(CONFIG_INPUT_DEV_ACTS_LINEIN_DET  linein_acts.c)

zephyr_library_sources(aux_det.c)
zephyr_library_sources(earphone_det.c)
zephyr_library_sources(guitar_det.c)
zephyr_library_sources(mic_det.c)