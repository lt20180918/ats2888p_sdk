#ifndef __BTSRV_DM_INTERNAL_H__
#define __BTSRV_DM_INTERNAL_H__

#include "btif_dm.h"

int btsrv_storage_init(void);
int btsrv_storage_get_linkkey(struct bt_link_key_info *info, uint8_t cnt);
int btsrv_storage_update_linkkey(struct bt_link_key_info *info, uint8_t cnt);
int btsrv_storage_write_ori_linkkey(bt_addr_t *addr, uint8_t *link_key);
int btsrv_storage_clear_linkkey(const bt_addr_t *addr);
void btsrv_storage_clean_all_linkkey(void);
bt_status_t btsrv_dm_br_write_local_device_name(char* name, uint8_t len);

void btsrv_get_local_mac(bt_addr_t *addr);

#endif /*__BTSRV_DM_INTERNAL_H__*/

