ZEPHYRINCLUDE += -I$(srctree)/ext/actions/private/libmedia/media_service
ZEPHYRINCLUDE += -I$(srctree)/ext/actions/private/libmedia/media_service/playback_service

obj-y += playback_decode_config.o
obj-y += playback_decode_mcu.o
obj-y += playback_decode.o
obj-y += playback_service.o
obj-y += playback_stream_parser.o
obj-$(CONFIG_TWS) += playback_decode_tws.o
obj-${CONFIG_DSP} += playback_decode_dsp.o
