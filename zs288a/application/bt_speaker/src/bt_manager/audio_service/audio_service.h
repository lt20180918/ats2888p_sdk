#ifndef __BT_AUDIO_SERVICE_H
#define __BT_AUDIO_SERVICE_H

#include <acts_bluetooth/gatt.h>
#include <zephyr/kernel.h>

#ifdef CONFIG_BT_LE_AUDIO_ENCRYPT
#define BT_AUDIO_GATT_PERM_READ	BT_GATT_PERM_READ_ENCRYPT
#define BT_AUDIO_GATT_PERM_WRITE	BT_GATT_PERM_WRITE_ENCRYPT
#else
#define BT_AUDIO_GATT_PERM_READ	BT_GATT_PERM_READ
#define BT_AUDIO_GATT_PERM_WRITE	BT_GATT_PERM_WRITE
#endif

/** @def BT_GATT_SERVICE_DEFINE
 *  @brief Statically define and register a service.
 *
 *  Helper macro to statically define and register a service.
 *
 *  @param _name Service name.
 */
#define BT_GATT_SERVICE_DEFINE(_name, ...)				\
	const struct bt_gatt_attr attr_##_name[] = { __VA_ARGS__ };	\
	const STRUCT_SECTION_ITERABLE(bt_gatt_service_static, _name) =\
						BT_GATT_SERVICE(attr_##_name)

#endif /* __BT_AUDIO_SERVICE_H */
