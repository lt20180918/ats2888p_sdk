#include "bluetooth.h"
#include "crypto.h"
#include "storage.h"
#include <gfp/fast_pair.h>


/*
ACTIONS ATS3019
Public Key
5QVl4DXB9cNLJNm4QrDyx6pnH2BNMDNmg0o0QMcVSIyKlkrpuXZeYlX5SoytVjgX6bJdtOcqO9P2JjqK4eoBFw==
Private Key
O9/5shPDmgB7OVcptel8cUmwLH61iWH3vSDs46Qb8cw=
0x7DF7A9
*/

#if 1
	const uint8 MODEL_ID_ATS3019_WHITE[3] = {0x1E, 0x89, 0xA7};//{ 0x7D, 0xF7, 0xA9 };
	const uint8 PRIVATE_ANTI_SPOOFING_KEY_ATS3019_WHITE[32] = {
//		0x3b, 0xdf, 0xf9, 0xb2, 0x13, 0xc3, 0x9a, 0x00, 0x7b, 0x39, 0x57, 0x29, 0xb5, 0xe9, 0x7c, 0x71, 
//		0x49, 0xb0, 0x2c, 0x7e, 0xb5, 0x89, 0x61, 0xf7, 0xbd, 0x20, 0xec, 0xe3, 0xa4, 0x1b, 0xf1, 0xcc,
    0x0b, 0xfa, 0x93, 0x46, 0xcb, 0x1e, 0x27, 0x5f, 0x78, 0x01, 0x49, 0x36, 0x6c, 0x78, 0xdf, 0x42,
    0xb2, 0xaf, 0x0b, 0x79, 0xe4, 0x30, 0xc7, 0x20, 0x51, 0x9a, 0xc1, 0xfb, 0x6c, 0xba, 0x54, 0x6a
	};
#endif


FastPair* fastpair_handle = NULL;

/** Initializes the interfaces with the proper values. */
FastPair* init(BluetoothProvider** bluetooth,StorageProvider** storage,CryptoProvider** crypto) 
{
    init_bluetooth(bluetooth);
    init_storage(storage);
    init_crypto(crypto);
    return fast_pair(MODEL_ID_ATS3019_WHITE, PRIVATE_ANTI_SPOOFING_KEY_ATS3019_WHITE, *bluetooth, *storage, *crypto);
}

extern void fastpair_init(void)
{
    CryptoProvider *crypto;
    StorageProvider *storage;
    BluetoothProvider *bluetooth;
        
    fastpair_handle = init(&bluetooth, &storage, &crypto);
}

extern void fastpair_exit(void)
{
    if(fastpair_handle){
        fastpair_handle->exit();
    }
}


int ble_fastpair_service_exit(void)
{
    fastpair_exit();
    return 0;
}

