#include "components.h"
#include <drivers/rtc.h>

void actdbg_platform_get_device_info(actdbg_deviceinfo_t *info) {
    *info = (actdbg_deviceinfo_t){
      .device_serial = CONFIG_BOARD,
      .software_type = CONFIG_SOC_SERIES,
      .software_version = "1.0.0",
      .hardware_version = CONFIG_BOARD_REVISION,
    };
  }
  
bool actdbg_platform_time_get_current(ACTDBG_UNUSED actdbg_currenttime_t *time) 
{
    const struct device *rtc_dev = (const struct device *)DEVICE_DT_GET(RTCNODE);
    // get date & time
    struct rtc_time rct_tm;
    if (rtc_dev) {
      rtc_get_time(rtc_dev, &rct_tm);
      printk("rtc_time: %02d-%02d-%02d  %02d:%02d:%02d:%03d\n", 1900 + rct_tm.tm_year, rct_tm.tm_mon + 1, rct_tm.tm_mday, 
        rct_tm.tm_hour, rct_tm.tm_min, rct_tm.tm_sec, rct_tm.tm_ms);
    }

    uint32_t time_now;
    rtc_tm_to_time(&rct_tm, &time_now);

    if (time_now == 0xFFFFFFFF) {
      printk("Error converting time");
      return false;
    }

    printk("Setting event time %llu\n", (uint64_t)time_now);
    // load the timestamp and return true for a valid timestamp
    *time = (actdbg_currenttime_t){
      .type = kActdbgCurrentTimeType_UnixEpochTimeSec,
      .info = {
        .unix_timestamp_secs = (uint64_t)time_now,
      },
    };
    return true;
}
  