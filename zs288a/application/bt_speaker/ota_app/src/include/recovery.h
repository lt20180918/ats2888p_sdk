/**
 *  ***************************************************************************
 *  Copyright (c) 2003-2018 Actions Semiconductor. All rights reserved.
 *
 *  \file       
 *  \brief      
 *  \author     
 *  \version    
 *  \date       
 *  ***************************************************************************
 *
 */

#ifndef __RECOVERY_H__
#define __RECOVERY_H__

#include <stdbool.h>

#define CONFIG_XSPI_NOR_ACTS_DEV_NAME DEVICE_DT_NAME(DT_NODELABEL(spinor))
#define OTA_STORAGE_DEVICE_NAME		CONFIG_XSPI_NOR_ACTS_DEV_NAME
#define CONFIG_OTA_TEMP_PART_DEV_NAME	CONFIG_XSPI_NOR_ACTS_DEV_NAME

#define SYS_TEMP_PARTITION_NAME 	"fw0_temp"

/**
 *  \brief check ota package flag is true.
 */
bool ota_upgrade_is_allowed(void);


/**
 *  \brief recovery main function.
 */

int recovery_ota(void);

/**
 *  \brief ota main function.
 */

int ota_main(void);



#endif  /* __RECOVERY_H__ */

