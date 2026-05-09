# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources_ifdef(CONFIG_BT_DRV bt_drv.c)
zephyr_library_sources_ifdef(CONFIG_BT_HCI_ACTS hci_shell.c)
zephyr_library_sources_ifdef(CONFIG_BT_ECC_ACTS ecc_acts.c)
zephyr_library_sources_ifdef(CONFIG_BT_CTRL_BQB bqb_acts.c)
zephyr_library_sources_ifdef(CONFIG_BT_DRV_MANAGER bt_drv_manager.c)

if (CONFIG_BT_DRV)
add_subdirectory_ifdef(CONFIG_SOC_SERIES_FALCON	falcon)
add_subdirectory_ifdef(CONFIG_SOC_SERIES_EAGLE eagle)
endif()


