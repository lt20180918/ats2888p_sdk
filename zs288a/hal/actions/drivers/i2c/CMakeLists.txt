# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_I2C_ACTS		i2c_acts.c)
zephyr_library_sources_ifdef(CONFIG_I2CMT_LARK		i2cmt_lark.c)
zephyr_library_sources_ifdef(CONFIG_I2CMT_LEOPARD		i2cmt_leopard.c)
