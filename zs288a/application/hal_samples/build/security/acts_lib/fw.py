#!/usr/bin/env python3
# -*- coding: utf-8 -*-
import os;
import sys;
import time;
import argparse;
import random;
import datetime;
import subprocess;
import shutil
import struct
import array
from ctypes import *;
from string import *;
from math   import *;

from acts_lib.fw_header import FW_HEADER
from acts_lib.io_file import ioFile
from acts_lib.tlv import FW_TLV
import argparse
import base64



class ActionFirmware:

    fw_name = 0
    fw_new_bin = "app.bin"

    # MAGIC0/1 OF HEADER
    IMAGE_HEADER_MG0=0x48544341
    IMAGE_HEADER_MG1=0x41435448

    DEF_NEW_HEADER_OFFSET = 0x0
    DEF_OLD_HEADER_OFFSET = 0x200
    DEF_IMAGE_HEAD_SIZE   = 512
    DEF_IMAGE_LEGACY_HEAD_SIZE = 56

    IMAGE_TLV_PUBKEY=0x2
    IMAGE_TLV_RSA2048_PSS=0x08
    IMAGE_TLV_ECDSA256_PSS=0x0A
    IMAGE_TLV_PUBKEY_BROM=0x10
    IMAGE_TLV_UUID_PSS=0x12
    IMAGE_TLV_CLIENT_PSS=0x14
    BINARY_BLOCK_SIZE_ALIGN = 512
    IMAGE_TLV_BOOTINI=0x1000
    IMAGE_TLV_NANDID=0x2000
    IMAGE_F_ENCRYPTED=0x04
    IMAGE_TLV_NORMAL = 0x5935
    IMAGE_TLV_PROTECT = 0x593a


 




    def __init__(self, FW_name):

        if not os.path.exists(FW_name):
            self.log("file not found", FW_name)
            sys.exit(1)
            return    

        self.fw_new_bin = FW_name
        self.fw_name = FW_name

        return
    
    def self_check(self):
        with open(self.fw_name, 'rb') as f:
            all_fw_data = f.read()
            f.close()

        flag_is_empty_header = True
        for i in all_fw_data[:512]:
            if i != 0x0:
                self.log("not all zero with 512 bytes of header")
                flag_is_empty_header = False
                break

        if flag_is_empty_header == True:
            self.log("found a empty bin, format right now")
            return True
        
        data = all_fw_data[:8]
        MG0,MG1 = struct.unpack('II', data)
        if MG0 != 0x48544341 or MG1 != 0x41435448 :
            self.log("there is no MAGIC0/1 in header, format right now")
            new_data = b'\0' * 512 + all_fw_data
            with open(self.fw_name, 'wb') as file:
                file.write(new_data)
                file.close()
            return True

        file_size = self.get_size()
        hd = FW_HEADER(self.fw_name)

        header_size = hd.h_header_size
        image_size = hd.h_img_size
        self.log("image_size=", hex(image_size+512))
        ptlv_part_size = hd.h_ptlv_size
        ptlv_part_start = header_size + image_size

        if ptlv_part_size != 0:
            if file_size == ptlv_part_start:
                self.log("pltv not 0, but no found ptlv part in bin file")
                return False

            if (file_size - ptlv_part_start) <= 4:
                self.log("ptlv part header occurr wrong")
                return False
            
            data = all_fw_data[ptlv_part_start:ptlv_part_start+4]
            PTLV_MG, PTLV_TOT_SIZE = struct.unpack('hh', data)
        
            if (PTLV_TOT_SIZE+4) != ptlv_part_size or self.IMAGE_TLV_PROTECT != PTLV_MG:
                self.log("ptlv occurr error", PTLV_TOT_SIZE, ptlv_part_size)
                return False

            if (ptlv_part_start+ptlv_part_size) == file_size:
                self.log("it is good bin with a good pltv part")
                return True

        else:
            if ptlv_part_start == file_size:
                self.log("it is good bin without pltv and tlv")
                return True

        tlv_part_start = ptlv_part_start + ptlv_part_size

        #self.log("tlv_part_start=", hex(tlv_part_start), hex(file_size))

        rest_size = file_size - tlv_part_start
        data = all_fw_data[tlv_part_start:tlv_part_start+4]
        TLV_MG, TLV_TOT_SIZE = struct.unpack('hh', data)
        #self.log(TLV_TOT_SIZE, rest_size, hex(tlv_part_start))
        if  self.IMAGE_TLV_NORMAL != TLV_MG:
            self.log("TLV PART could not found good MAGIC with address", hex(tlv_part_start))
            return False

        self.log("this is good bin with good header, do not format it again")
        return False

    def print_header(self):

        target_file = self.fw_name
        # Do not run with a unvalid FW like size smaller than HEAD.
        target_file_size = self.get_size()
        if  target_file_size <= self.DEF_IMAGE_HEAD_SIZE:
            self.log("this is not valid FW, size smaller than HEAD")
            return

        fwhd = FW_HEADER(target_file)

        if (fwhd.h_magic0 != self.IMAGE_HEADER_MG0 or fwhd.h_magic1 != self.IMAGE_HEADER_MG1):
            print("not found new version FW header.")
            return
        
        print("========================[BASIC INFO START]========================")
        print("MAGIC0:", hex(fwhd.h_magic0))
        print("MAGIC1:", hex(fwhd.h_magic1))
        print("LOAD RUN ADDR:", hex(fwhd.h_load_addr))
        print("HEADER NAME:", fwhd.h_name.decode("utf-8"))
        print("BIN FILE TOTAL SIZE:", fwhd.h_img_size,"Bytes", "(", hex(fwhd.h_img_size),")")
        print("BIN FILE CHECKSUM:", fwhd.h_img_chksum)
        print("HEADER CHECKSUM:", fwhd.h_hdr_chksum)
        print("HEADER TOTAL SIZE:", fwhd.h_header_size, "Bytes","[NEW]" if fwhd.h_header_size==512 else "[OLD]")
        print("VERSION:", fwhd.h_version)
        print("[PTLV OFFSET]", hex(fwhd.h_header_size + fwhd.h_img_size))
        print("[PTLV TOTAL SIZE]", fwhd.h_ptlv_size)
        print("[TLV OFFSET]", hex(fwhd.h_header_size + fwhd.h_img_size + fwhd.h_ptlv_size + 4))
        print("[TLV TOTAL SIZE]", fwhd.h_tlv_size, "Bytes")
        print("========================[BASIC INFO END]========================")
        return

    def __str__(self):
        self.print_header()
        return ""

    def format_header(self, head_size = "512"):
        fwhd = FW_HEADER(self.fw_new_bin)
        if self.self_check() == True:
            fwhd.format(head_size)
            self.log("format new bin done")
        else:
            self.log("format forbidden")
            fwhd.h_tlv_size = 65535
        fwhd.save()
        return
    
    def add_tlv(self, tlv_mode, tlv_file, tlv_type):

        with open(tlv_file, 'rb') as f:
            tlv_data = f.read()
            f.close()

        fwhd = FW_HEADER(self.fw_name)
   
        tlv_start = 0
        tlv_size  = 65535
        if tlv_mode == self.IMAGE_TLV_NORMAL:
            tlv_start = fwhd.get_tlv_start()
        else:
            tlv_start = fwhd.get_ptlv_start()
            tlv_size = fwhd.h_ptlv_size
            if tlv_size == 0:
                fwhd.h_ptlv_size = 4
            fwhd.h_ptlv_size += len(tlv_data)
            fwhd.h_ptlv_size += 4
            #print("h_ptlv_size", fwhd.h_ptlv_size)
            fwhd.save()
        tlv = FW_TLV(tlv_mode, self.fw_name, tlv_start, tlv_size)
        tlv.add(tlv_data, tlv_type)
        return
    
    def get_size(self):
        return os.path.getsize(self.fw_name)

    def log(self, *args):
        tuple_str = ' '.join(map(str, args))
        print("[",__class__.__name__,"]",tuple_str)
        return