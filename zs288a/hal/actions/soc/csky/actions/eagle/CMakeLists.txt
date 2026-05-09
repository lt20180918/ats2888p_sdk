# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(${ZEPHYR_BASE}/drivers)
zephyr_sources(
  soc.c
  soc_pm.c
  soc_reset.c
  soc_clock.c
  soc_pinmux.c
  soc_pmu.c
  spicache.c
  soc_boot.c
  soc_se_trng.c
  soc_memctrl.c
  soc_pstore.c
  soc_image_head.c
  soc_sleep.c
  soc_udelay.S
)
zephyr_sources_ifdef(CONFIG_CPU_PWRGAT soc_sleep.S) 
zephyr_sources_ifdef(CONFIG_PM power.c) 
zephyr_sources_ifdef(CONFIG_PM_POLICY_CUSTOM policy_sleep.c soc_sleep.c)
zephyr_sources_ifdef(CONFIG_SOC_SPICACHE_PROFILE_STAT cacheprofile_stat.c)
zephyr_sources_ifdef(CONFIG_ACTDUMP soc_actdump.c)

#message("add lib for libbt_test!\n\n")
#zephyr_library_import(libbt_test ${CMAKE_CURRENT_LIST_DIR}/libbt_test.a)

#message("CMAKE_CURRENT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}!\n\n")
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/socatp/CMakeLists.txt)
    add_subdirectory(socatp)
else()
    message("add lib for libsocatp!\n\n")
    zephyr_library_import(libsocatp ${CMAKE_CURRENT_LIST_DIR}/libsocatp.a)
endif()