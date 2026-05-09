#ifndef _BROADCAST_H_
#define _BROADCAST_H_

#include <app_tws.h>

#define CONFIG_AURACAST_POWER_OPTIMIZE


#ifdef CONFIG_AURACAST_POWER_OPTIMIZE
#define BCST_QOS_DELAY   (20000)
#else
#define BCST_QOS_DELAY   (12000)
#endif


#define FILTER_LOCAL_NAME	0
#define FILTER_BROADCAST_NAME	1
#define FILTER_BROADCAST_ID	1

#define BIS_SYNC_LOCATIONS	1	/* NOT support encryption yet */
#if BIS_SYNC_LOCATIONS
#define ENABLE_ENCRYPTION	0
#else
#define ENABLE_ENCRYPTION	1
#endif


#define COMPANY_ID	CONFIG_BT_COMPANY_ID


/* 0: VS with SERIVCE_UUID; 1: VS with COMPANY_ID */
#define VS_COMPANY_ID	1
#if VS_COMPANY_ID
#define VS_ID	COMPANY_ID
#define FILTER_COMPANY_ID	1
#define FILTER_UUID16	0
#else
#define VS_ID	SERIVCE_UUID
#define FILTER_COMPANY_ID	0
#define FILTER_UUID16	1
#endif


void broadcast_set_effect_type(uint8_t type);

char *broadcast_get_local_name(void);
char *broadcast_get_broadcast_name(void);
char *broadcast_get_tws_broadcast_name(void);

int broadcast_get_broadcast_id(void);

u8_t padv_volume_map(u8_t vol, u8_t to_adv);

int padv_tx_init(u32_t handle, u8_t stream_type);
int padv_tx_deinit(void);
int padv_tx_data(u8_t vol100);

#endif
