subdir-ccflags-y += -I${ZEPHYR_BASE}/samples/bt_speaker/src/include
subdir-ccflags-y += -I${ZEPHYR_BASE}/include/drivers

ifdef CONFIG_OTA_RECOVERY_APP
obj-y += ota_recovery/

else
subdir-ccflags-y += -I${ZEPHYR_BASE}/samples/bt_speaker/src/tool/
subdir-ccflags-$(CONFIG_OTA_APP) += -I${ZEPHYR_BASE}/samples/bt_speaker/src/ota/

obj-y += main.o
obj-y += common/
obj-y += main/
obj-y += btmusic/
obj-y += lemusic/
obj-y += broadcast_br/
obj-y += bmr/
#obj-y += lea_broadcast/
obj-$(CONFIG_TOOL) += tool/
obj-$(CONFIG_ACTIONS_FCC) += fcc/
obj-$(CONFIG_OTA_APP) += ota/
obj-$(CONFIG_USOUND_APP) += usound/
obj-$(CONFIG_DEMO_APP) += demo/

endif
