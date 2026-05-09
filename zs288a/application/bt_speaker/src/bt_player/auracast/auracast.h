
#ifndef _AURACAST_H_
#define _AURACAST_H_

#include <bt_manager.h>



#define AURACAST_ENABLE_PADV	   1


int auracst_bmr_sink_start_scan(void);
int auracast_bmr_sink_init(void);
int auracast_bmr_sink_exit(void);
int auracast_bmr_handle_sink_config(struct bt_braodcast_configured *rep);
int auracst_bmr_handle_sink_base_config(struct bt_broadcast_base_cfg_info *rep);
int auracast_bmr_handle_sink_enable(struct bt_broadcast_report *rep);
int auracast_bmr_handle_sink_release(struct bt_broadcast_report *rep);
int auracast_bmr_handle_sink_disable(struct bt_broadcast_report *rep);
int auracast_bmr_handle_sink_sync(void *data);
int auracast_bmr_sink_inited(void);


int auracast_bms_source_init(void);
int auracast_bms_source_exit(void);
int auracast_bms_handle_source_config(struct bt_braodcast_configured *rep);
int auracast_bms_handle_source_enable(struct bt_broadcast_report *rep);
int auracast_bms_handle_source_disable(struct bt_broadcast_report *rep);
int auracast_bms_handle_source_release(struct bt_broadcast_report *rep);

int auracast_bms_source_inited(void);

#endif //_AURACAST_H_
