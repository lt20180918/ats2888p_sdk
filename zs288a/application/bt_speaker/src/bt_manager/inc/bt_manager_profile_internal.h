#ifndef __BT_MANAGER_PROFILE_INNER_H__
#define __BT_MANAGER_PROFILE_INNER_H__

struct mgr_pbap_result {
	uint8_t type;
	uint16_t len;
	uint8_t *data;
};

struct mgr_map_result {
	uint8_t type;
	uint16_t len;
	uint8_t *data;
};

struct btmgr_pbap_cb {
	void (*connect_failed)(uint8_t app_id);
	void (*connected)(uint8_t app_id);
	void (*disconnected)(uint8_t app_id);
	void (*result)(uint8_t app_id, struct mgr_pbap_result *result, uint8_t size);
};

struct btmgr_map_cb {
	void (*connect_failed)(uint8_t app_id);
	void (*connected)(uint8_t app_id);
	void (*disconnected)(uint8_t app_id);
	void (*set_path_finished)(uint8_t user_id);
	void (*result)(uint8_t app_id, struct mgr_map_result *result, uint8_t size);
};




/**
 * @brief hid send data on intr channel
 *
 * This routine provides to send data throug intr channel
 *
 * @param report_type input or output
 * @param data pointer of send data
 * @param len length of send data
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hid_send_intr_data(uint16_t hdl, uint8_t report_type, uint8_t *data, uint32_t len);

/**
 * @brief hid send data on ctrl channel
 *
 * This routine provides to send data throug ctrl channel
 *
 * @param report_type input or output
 * @param data pointer of send data
 * @param len length of send data
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hid_send_ctrl_data(uint16_t hdl, uint8_t report_type, uint8_t *data, uint32_t len);


/**
 * @brief bt manager lock stream pool
 *
 * This routine provides to unlock stream pool
 *
 * @return N/A
 */

void bt_manager_stream_pool_lock(void);
/**
 * @brief bt manager unlock stream pool
 *
 * This routine provides to unlock stream pool
 *
 * @return N/A
 */
void bt_manager_stream_pool_unlock(void);



/**
 * @brief PBAP get phonebook
 *
 * This routine provides to get phonebook
 *
 * @param bd device bluetooth address
 * @param path phonebook path
 * @param cb callback function
 *
 * @return 0 failed, others success with app_id
 */
uint8_t bt_manager_pbap_get_phonebook(bd_address_t *bd, char *path, struct btmgr_pbap_cb *cb);

/**
 * @brief abort phonebook get
 *
 * This routine provides to abort phonebook get
 *
 * @param app_id app_id
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_pbap_abort_get(uint8_t app_id);




uint8_t bt_manager_map_client_connect(bd_address_t *bd, char *path, struct btmgr_map_cb *cb);
uint8_t bt_manager_map_client_set_folder(uint8_t app_id,char *path, uint8_t flags);
int bt_manager_map_get_folder_listing(uint8_t app_id);
int bt_manager_map_get_messages_listing(uint8_t app_id,uint16_t max_cn,uint32_t mask);
int bt_manager_map_abort_get(uint8_t app_id);
int bt_manager_map_client_disconnect(uint8_t app_id);



#endif /*__BT_MANAGER_PROFILE_INNER_H__*/


