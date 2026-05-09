/* hci_ecc.h - HCI ECC emulation */

/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_hci_buf.h"

void bt_hci_ecc_init(void);
int bt_hci_ecc_send(struct net_buf *buf);
void bt_hci_ecc_deinit(void);

