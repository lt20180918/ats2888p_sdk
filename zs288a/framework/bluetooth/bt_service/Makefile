ZEPHYRINCLUDE += -I$(srctree)/bt_service/inc
ZEPHYRINCLUDE += -I$(srctree)/ext/actions/bluetooth/bt_stack/src/inc
ZEPHYRINCLUDE += -I$(srctree)/ext/actions/bluetooth/bt_service

obj-y += base/
obj-y += dm/
obj-y += br_profiles/
obj-y += br_conn/
obj-y += le_conn/
obj-y += le_service/
obj-y += le_audio/
obj-$(CONFIG_BT_SERVICE_PTS) += pts/

ifneq ($(wildcard $(srctree)/ext/actions/bluetooth/bt_service/libbt_service/Makefile),)
obj-y += libbt_service/
endif
