if(CONFIG_DISK_DRIVERS)

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_DISKIO_CACHE diskio_cache.c)

endif()