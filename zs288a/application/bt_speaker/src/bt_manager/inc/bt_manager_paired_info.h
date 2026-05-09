#ifndef __BT_MANAGER_PAIRED_INFO_H__
#define __BT_MANAGER_PAIRED_INFO_H__

#include "bt_addr.h"
#include <stdbool.h>

#define BT_MANAGER_SAVE_AUTOCONN_NUM					(3)

enum {
	AUTOCONN_INFO_TWS      = 1,
	AUTOCONN_INFO_PHONE    = 2,
	AUTOCONN_INFO_ALL      = 3,
};
/*!
 * \brief
 *  bt_paired_info_t
 */
#define PHONE_PAIRED_LIST_MAX          (8)
/** paired device info */
typedef struct{
	/** bluetooth device address */
	bt_addr_t addr;
	/** bluetooth device need connect a2dp */
	uint8_t a2dp:1;
	/** bluetooth device need connect avrcp */
	uint8_t avrcp:1;
	/** bluetooth device need connect hfp */
	uint8_t hfp:1;
	/** bluetooth connect hfp first */
	uint8_t hfp_first:1;
	/** bluetooth device need connect hid */
	uint8_t hid:1;
} paired_dev_info_t;

/** device auto connect info */
struct autoconn_info {
	/** bluetooth device address */
	bt_addr_t addr;
	/** bluetooth device address valid flag*/
	uint8_t addr_valid:1;
	/** bluetooth device tws role */
	uint8_t tws_role:3;
	/** bluetooth device need connect a2dp */
	uint8_t a2dp:1;
	/** bluetooth device need connect avrcp */
	uint8_t avrcp:1;
	/** bluetooth device need connect hfp */
	uint8_t hfp:1;
	/** bluetooth connect hfp first */
	uint8_t hfp_first:1;
	/** bluetooth device need connect hid */
	uint8_t hid:1;
	/** last a2dp active dev */
	uint8_t active:1;
	/** last connected */
	uint8_t recent_connected:1;
};


typedef struct
{
    /*! paired dev list*/
    paired_dev_info_t dev[PHONE_PAIRED_LIST_MAX];
    /*! valid paired dev num*/
    uint8_t             dev_num;
} bt_phone_paired_info_t;

typedef struct
{
    /*! tws paired info*/
    paired_dev_info_t dev;
    /*! TWS ROLE: (TWS_MASTER,TWS_SLAVE)*/
    uint8_t             tws_role;
    /*! TWS paird dev num. if 0, no TWS paired info */
    uint8_t             dev_num;
} bt_tws_paired_info_t;

int bt_manager_paired_info_init();

int bt_manager_paired_info_deinit();


/**
 * @brief get tws paired info from bt service
 *
 * This routine get tws paired info from bt service.
 *
 * @param info pointer store the tws paired inf
 *
 * @return >=0, tws paired info numbers.  if 0, no tws paired info
 */

int bt_manager_get_tws_paired_info(bt_tws_paired_info_t* info);

/**
 * @brief get phone paired info from bt service
 *
 * This routine get phone paired info from bt service.
 *
 * @param info pointer store the phnoe paired inf
 *
 * @return >=0, phone paired info numbers.  if 0, no phone paired info
 */
int bt_manager_get_phone_paired_info(bt_phone_paired_info_t* info);


/**
 * @brief check tws paired info from bt service
 *
 * This routine check tws paired info from bt service.
 *
 * @return true ,others null
 */
bool bt_manager_check_tws_paired_info(void);


void bt_manager_clear_paired_info(int mode);

int bt_manager_get_auto_reconnect_info(struct autoconn_info *info, uint8_t max_cnt);
void bt_manager_auto_connection_clear_device(bt_addr_t *addr);
void bt_manager_paired_info_update(void);
int bt_manager_actived_device_paired_info_update(void);
int bt_manager_dev_connected_paired_info_update(bt_addr_t* addr);
int bt_manager_dev_disconnected_paired_info_update(bt_addr_t* addr);


#endif
