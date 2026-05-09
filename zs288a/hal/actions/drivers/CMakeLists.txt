# SPDX-License-Identifier: Apache-2.0

add_subdirectory_ifdef(CONFIG_ADC                       adc)
add_subdirectory_ifdef(CONFIG_AUDIO_ACTS                audio)
add_subdirectory_ifdef(CONFIG_BT_DRV                    bluetooth)
add_subdirectory_ifdef(CONFIG_DISPLAY                   display)
add_subdirectory_ifdef(CONFIG_DMA                       dma)
add_subdirectory_ifdef(CONFIG_DSP      	                dsp)
add_subdirectory_ifdef(CONFIG_ASRC                      asrc)
add_subdirectory_ifdef(CONFIG_DVFS                      dvfs)
add_subdirectory_ifdef(CONFIG_FLASH_HAS_DRIVER_ENABLED  flash)
add_subdirectory_ifdef(CONFIG_GPIO                      gpio)

add_subdirectory_ifdef(CONFIG_INPUT_DEV                 input)
add_subdirectory_ifdef(CONFIG_IPMSG_ACTS                ipmsg)
add_subdirectory_ifdef(CONFIG_SDHC                      sdhc)
add_subdirectory_ifdef(CONFIG_PWM                       pwm)
add_subdirectory_ifdef(CONFIG_NVRAM_CONFIG              nvram)
add_subdirectory_ifdef(CONFIG_PINCTRL                   pinctrl)
add_subdirectory_ifdef(CONFIG_POWER_SERVICE             power_service)
add_subdirectory_ifdef(CONFIG_POWER_CHARGER             charger)
add_subdirectory_ifdef(CONFIG_FUEL_GAUGE                fuel_gauge)

add_subdirectory_ifdef(CONFIG_SERIAL_HAS_DRIVER         serial)
add_subdirectory_ifdef(CONFIG_SPI                       spi)
add_subdirectory_ifdef(CONFIG_SYS_CLOCK_EXISTS          timer)

add_subdirectory_ifdef(CONFIG_WATCHDOG                  watchdog)
add_subdirectory_ifdef(CONFIG_RESET                     reset)

add_subdirectory_ifdef(CONFIG_PMU						pm)
add_subdirectory_ifdef(CONFIG_CMU						clock_control)

add_subdirectory_ifdef(CONFIG_RTC_ACTS          		rtc)
add_subdirectory_ifdef(CONFIG_MPU_ACTS          mpu)
add_subdirectory_ifdef(CONFIG_SE                        se)

if (CONFIG_AES_ACTS OR CONFIG_SHA_ACTS OR CONFIG_TRNG_ACTS)
add_subdirectory(crypto)
endif()

add_subdirectory(usb)
add_subdirectory(disk)
add_subdirectory(stub)
add_subdirectory_ifdef(CONFIG_DC5V_UART	dc5v_uart)
add_subdirectory_ifdef(CONFIG_I2C                       i2c)
add_subdirectory_ifdef(CONFIG_SEG_LED                   seg_led)
add_subdirectory_ifdef(CONFIG_ACT_LED                   led)
add_subdirectory_ifdef(CONFIG_SENSOR_DRV                sensor)

add_subdirectory_ifdef(CONFIG_COMPENSATION      compensation)
add_subdirectory_ifdef(CONFIG_TEMPCOMP          temp_compensation)
add_subdirectory_ifdef(CONFIG_DISKIO_CACHE      disk_cache)
add_subdirectory_ifdef(CONFIG_CEC_ACTS      cec)