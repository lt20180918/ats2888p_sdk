# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0



target_sources(app PRIVATE  hotplug_manager.c)

target_sources_ifdef(CONFIG_LINEIN_HOTPLUG
   app PRIVATE  hotplug_linein.c
)

target_sources_ifdef(CONFIG_CARD_HOTPLUG
    app PRIVATE  hotplug_card.c
)

target_sources_ifdef(CONFIG_CHARGER_HOTPLUG
    app PRIVATE  hotplug_charger.c
)

target_sources_ifdef(CONFIG_USB_HOTPLUG
    app PRIVATE  hotplug_usb.c
)

