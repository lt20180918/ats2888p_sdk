#ifndef __BT_MANAGER_LE_AUDIO_INTERNAL_H__
#define __BT_MANAGER_LE_AUDIO_INTERNAL_H__

#define CFG_BT_PUBLIC_SIRK                 "BT_PUBLIC_SIRK"
#define CFG_BT_PRIVATE_SIRK                "BT_PRIVATE_SIRK"
#define CFG_BT_LEA_RANK                    "BT_LEA_RANK"
#define SIRK_LEN   16


/* Connectable advertisement parameter for LE Audio Slave */
int bt_manager_le_audio_adv_param_init(struct bt_le_adv_param *param);


int bt_manager_le_audio_vnd_register_rx_cb(uint16_t handle,
				bt_audio_vnd_rx_cb rx_cb);

int bt_manager_le_audio_vnd_send(uint16_t handle, uint8_t *buf, uint16_t len);

int bt_manager_le_audio_adv_cb_register(bt_audio_adv_cb start,
				bt_audio_adv_cb stop);



int bt_manager_lea_stream_prefer_qos_default(uint16_t handle, uint8_t id, uint8_t dir, uint8_t target_latency);


int bt_manager_le_audio_dir_adv_param_init(bt_addr_le_t *peer);
int bt_manager_le_audio_get_peer_addr(bt_addr_le_t* peer);
int bt_manager_le_audio_save_peer_addr(bt_addr_le_t* peer);

int bt_manager_le_audio_get_rank_and_size(uint8_t* rank, uint8_t* size);
int bt_manager_le_audio_get_sirk(char* sirkbuf, int sirkbuf_size);
int bt_manager_le_audio_set_public_sirk(char* sirkbuf, int sirkbuf_size);
int bt_manager_le_audio_get_public_sirk(char* sirkbuf, int sirkbuf_size);
int bt_manager_le_audio_set_rank(uint8_t rank);

int bt_manager_le_audio_base_init(void);

int bt_manager_le_audio_set_connect(bool connected);

bool bt_manager_le_audio_is_connected(void);

int bt_manager_le_audio_set_foreground_dev(bool enable);

#endif
