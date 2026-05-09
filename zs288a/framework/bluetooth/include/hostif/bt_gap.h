#ifndef __BT_GAP_H__
#define __BT_GAP_H__

#include <stdint.h>

/** EIR/AD data type definitions */
#define BT_DATA_FLAGS                   0x01 /* AD flags */
#define BT_DATA_UUID16_SOME             0x02 /* 16-bit UUID, more available */
#define BT_DATA_UUID16_ALL              0x03 /* 16-bit UUID, all listed */
#define BT_DATA_UUID32_SOME             0x04 /* 32-bit UUID, more available */
#define BT_DATA_UUID32_ALL              0x05 /* 32-bit UUID, all listed */
#define BT_DATA_UUID128_SOME            0x06 /* 128-bit UUID, more available */
#define BT_DATA_UUID128_ALL             0x07 /* 128-bit UUID, all listed */
#define BT_DATA_NAME_SHORTENED          0x08 /* Shortened name */
#define BT_DATA_NAME_COMPLETE           0x09 /* Complete name */
#define BT_DATA_TX_POWER                0x0a /* Tx Power */
#define BT_DATA_DEVICE_ID               0x10 /* Device ID (For BR) */
#define BT_DATA_SM_TK_VALUE             0x10 /* Security Manager TK Value */
#define BT_DATA_SM_OOB_FLAGS            0x11 /* Security Manager OOB Flags */
#define BT_DATA_PERIPHERAL_INT_RANGE    0x12 /* Peripheral Connection Interval Range */
#define BT_DATA_SOLICIT16               0x14 /* Solicit UUIDs, 16-bit */
#define BT_DATA_SOLICIT128              0x15 /* Solicit UUIDs, 128-bit */
#define BT_DATA_SVC_DATA16              0x16 /* Service data, 16-bit UUID */
#define BT_DATA_GAP_APPEARANCE          0x19 /* GAP appearance */
#define BT_DATA_LE_BT_DEVICE_ADDRESS    0x1b /* LE Bluetooth Device Address */
#define BT_DATA_LE_ROLE                 0x1c /* LE Role */
#define BT_DATA_SOLICIT32               0x1f /* Solicit UUIDs, 32-bit */
#define BT_DATA_SVC_DATA32              0x20 /* Service data, 32-bit UUID */
#define BT_DATA_SVC_DATA128             0x21 /* Service data, 128-bit UUID */
#define BT_DATA_LE_SC_CONFIRM_VALUE     0x22 /* LE SC Confirmation Value */
#define BT_DATA_LE_SC_RANDOM_VALUE      0x23 /* LE SC Random Value */
#define BT_DATA_URI                     0x24 /* URI */
#define BT_DATA_MESH_PROV               0x29 /* Mesh Provisioning PDU */
#define BT_DATA_MESH_MESSAGE            0x2a /* Mesh Networking PDU */
#define BT_DATA_MESH_BEACON             0x2b /* Mesh Beacon */
#define BT_DATA_BIG_INFO                0x2c /* BIGInfo */
#define BT_DATA_BROADCAST_CODE          0x2d /* Broadcast Code */
#define BT_DATA_CSIS_RSI                0x2e /* CSIS Random Set ID type */
#define BT_DATA_ADV_INT_LONG            0x2f /* Advertising Interval long */
#define BT_DATA_BROADCAST_NAME          0x30 /* Broadcast Name */
#define BT_DATA_3D_INFO                 0x3D /* 3D Information Data */

#define BT_DATA_MANUFACTURER_DATA       0xff /* Manufacturer Specific Data */

#define BT_LE_AD_LIMITED                  0x01 /* Limited Discoverable */
#define BT_LE_AD_GENERAL                  0x02 /* General Discoverable */
#define BT_LE_AD_NO_BREDR                 0x04 /* BR/EDR not supported */
#define BT_LE_AD_LE_EDR_SAME_DEVICE_CTRL  0x08 /* Simultaneous LE and BR/EDR to Same Device Capable (Controller) */
#define BT_LE_AD_LE_EDR_SAME_DEVICE_HOST  0x10 /* (Obsolete) Simultaneous LE and BR/EDR to Same Device Capable (Host)*/

/** Security level. */
#define BT_SECURITY_L0           0x00 /** Level 0: Only for BR/EDR special cases, like SDP */
#define BT_SECURITY_L1           0x01 /** Level 1: No encryption and no authentication. */
#define BT_SECURITY_L2           0x02 /** Level 2: Encryption and no authentication (no MITM). */
#define BT_SECURITY_L3           0x03 /** Level 3: Encryption and authentication (MITM). */
#define BT_SECURITY_L4           0x04 /** Level 4: Authenticated Secure Connections and 128-bit key. */
#define BT_SECURITY_FORCE_PAIR   0x80 /** Bit to force new pairing procedure, bit-wise OR with requested security level. */
typedef uint8_t bt_security_t;

/* Defined GAP timers */
#define BT_GAP_SCAN_FAST_INTERVAL               0x0060  /* 60 ms    */
#define BT_GAP_SCAN_FAST_WINDOW                 0x0030  /* 30 ms    */
#define BT_GAP_SCAN_SLOW_INTERVAL_1             0x0800  /* 1.28 s   */
#define BT_GAP_SCAN_SLOW_WINDOW_1               0x0012  /* 11.25 ms */
#define BT_GAP_SCAN_SLOW_INTERVAL_2             0x1000  /* 2.56 s   */
#define BT_GAP_SCAN_SLOW_WINDOW_2               0x0012  /* 11.25 ms */
#define BT_GAP_ADV_FAST_INT_MIN_1               0x0030  /* 30 ms    */
#define BT_GAP_ADV_FAST_INT_MAX_1               0x0060  /* 60 ms    */
#define BT_GAP_ADV_FAST_INT_MIN_2               0x00a0  /* 100 ms   */
#define BT_GAP_ADV_FAST_INT_MAX_2               0x00f0  /* 150 ms   */
#define BT_GAP_ADV_SLOW_INT_MIN                 0x0640  /* 1 s      */
#define BT_GAP_ADV_SLOW_INT_MAX                 0x0780  /* 1.2 s    */
#define BT_GAP_PER_ADV_FAST_INT_MIN_1           0x0018  /* 30 ms    */
#define BT_GAP_PER_ADV_FAST_INT_MAX_1           0x0030  /* 60 ms    */
#define BT_GAP_PER_ADV_FAST_INT_MIN_2           0x0050  /* 100 ms   */
#define BT_GAP_PER_ADV_FAST_INT_MAX_2           0x0078  /* 150 ms   */
#define BT_GAP_PER_ADV_SLOW_INT_MIN             0x0320  /* 1 s      */
#define BT_GAP_PER_ADV_SLOW_INT_MAX             0x03C0  /* 1.2 s    */
#define BT_GAP_INIT_CONN_INT_MIN                0x0018  /* 30 ms    */
#define BT_GAP_INIT_CONN_INT_MAX                0x0028  /* 50 ms    */

#define BT_GAP_ROLE_CENTRAL                      0x00
#define BT_GAP_ROLE_PERIPHERAL                   0x01
typedef uint8_t bt_gap_role_t;

#define BT_GAP_SCAN_DISABLED                  0x00
#define BT_GAP_SCAN_INQUIRY                   0x01
#define BT_GAP_SCAN_PAGE                      0x02
typedef uint8_t bt_gap_scan_t;

#define BT_GAP_LK_COMBINATION                       0x00
#define BT_GAP_LK_LOCAL_UNIT                        0x01
#define BT_GAP_LK_REMOTE_UNIT                       0x02
#define BT_GAP_LK_DEBUG_COMBINATION                 0x03
#define BT_GAP_LK_UNAUTH_COMBINATION_P192           0x04
#define BT_GAP_LK_AUTH_COMBINATION_P192             0x05
#define BT_GAP_LK_CHANGED_COMBINATION               0x06
#define BT_GAP_LK_UNAUTH_COMBINATION_P256           0x07
#define BT_GAP_LK_AUTH_COMBINATION_P256             0x08
typedef uint8_t bt_gap_link_key_type_t;

/* I/O capabilities */
#define BT_GAP_IO_DISPLAY_ONLY                      0x00
#define BT_GAP_IO_DISPLAY_YESNO                     0x01
#define BT_GAP_IO_KEYBOARD_ONLY                     0x02
#define BT_GAP_IO_NO_INPUT_OUTPUT                   0x03
typedef uint8_t bt_gap_io_capbilitiy_t;

#define BT_GAP_OOB_AUTH_NOT_PRESENT                 0x00
#define BT_GAP_OOB_AUTH_P_192_PRESENT               0x01
#define BT_GAP_OOB_AUTH_P_256_PRESENT               0x02
#define BT_GAP_OOB_AUTH_P_192_AND_256               0x03
typedef uint8_t bt_gap_oob_present_t;

#define BT_GAP_NO_BONDING                       0x00
#define BT_GAP_NO_BONDING_MITM                  0x01
#define BT_GAP_DEDICATED_BONDING                0x02
#define BT_GAP_DEDICATED_BONDING_MITM           0x03
#define BT_GAP_GENERAL_BONDING                  0x04
#define BT_GAP_GENERAL_BONDING_MITM             0x05
typedef uint8_t bt_gap_auth_requirement_t;

#define BT_GAP_SERVICE_TYPE_NO_TRAFFIC   0x00
#define BT_GAP_SERVICE_TYPE_BEST_EFFORT  0x01
#define BT_GAP_SERVICE_TYPE_GUARANTEED   0x02
typedef uint8_t bt_gap_service_type_t;

#define BT_GAP_CONN_TYPE_LE   0x01
#define BT_GAP_CONN_TYPE_BR   0x02
#define BT_GAP_CONN_TYPE_SCO  0x04
#define BT_GAP_CONN_TYPE_ISO  0x08
typedef uint8_t bt_gap_conn_type_t;

#endif
