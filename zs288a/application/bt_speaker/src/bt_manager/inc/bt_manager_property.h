#ifndef __BT_MANAGER_PROPERTY_H__
#define __BT_MANAGER_PROPERTY_H__


#ifdef __cplusplus
extern "C" {
#endif

int bt_manager_property_set(const char *key, char *value, int value_len);

int bt_manager_property_get(const char *key, char *value, int value_len);

int bt_manager_property_get_int(const char *key, int default_value);

int bt_manager_property_set_int(const char *key, int value);

int bt_manager_property_set_factory(const char *key, char *value, int value_len);

int bt_manager_property_flush_req(const char *key);

#ifdef __cplusplus
}
#endif

#endif
