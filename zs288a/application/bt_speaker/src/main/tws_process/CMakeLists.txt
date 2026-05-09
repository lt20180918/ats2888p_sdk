# SPDX-License-Identifier: Apache-2.0

if(DEFINED CONFIG_AURACAST_INTEROP)
target_sources(app PRIVATE L2_tws_event_process.c)

else()
target_sources(app PRIVATE tws_event_process.c)

endif()






