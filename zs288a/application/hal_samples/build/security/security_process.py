#!/usr/bin/env python3
#-*- coding: utf-8 -*-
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
from acts_lib.fw import ActionFirmware
from acts_lib.tlv import FW_TLV
import argparse
import base64
import atexit

_sebox_source_exists = False
# _sebox_source_exists = True

if _sebox_source_exists:
    from  acts_lib.sebox import ActionsSeBox
else:
    curr_path=os.path.dirname(os.path.realpath(__file__))
    path=os.path.join(curr_path, "acts_lib")
    sys.path.append(path)
    from sebox import ActionsSeBox

def create_sebox_with_key(key_dir, algo):

    algo = algo.lower()
    if algo == "rsa2048":
        box = ActionsSeBox("RSA")
        box.load_key(key_dir + "./public2048.pem", key_dir + "./prikey2048.pem", None)
        box.transfor_bin(key_dir + "./public2048.pem")
    elif algo == 'ecdsa':
        box = ActionsSeBox(algorithm = "ECDSA")
        box.load_key(key_dir + "./secp256k1_public.pem", key_dir + "./secp256k1_prikey.pem", None)
        box.transfor_bin(key_dir + "./secp256k1_public.pem")
    else :
        box = None

    print(box.get_version())

    return box

def args_process():
    parser = argparse.ArgumentParser()
    subp = parser.add_subparsers(help="sub cmd help")

    build = subp.add_parser("build", help="build FW")
    build.set_defaults(subcmd="build")
    build.add_argument("--bin", help="", required=True)
    build.add_argument("--key_dir", help="", required=True)
    build.add_argument("--algo", help="", required=False, default= "rsa2048")

    sign = subp.add_parser("sign", help="sign a bin file with private key")
    sign.set_defaults(subcmd="sign")
    sign.add_argument("--bin", help="", required=True)
    sign.add_argument("--key", help="", required=True)

    trans = subp.add_parser("trans", help="sign a bin file with private key")
    trans.set_defaults(subcmd="trans")
    trans.add_argument("--file", help="", required=True)

    info = subp.add_parser("info", help="print the detail info about FW")
    info.set_defaults(subcmd="info")
    info.add_argument("--bin", help="", required=True)

    add = subp.add_parser("add", help="FW")
    add.set_defaults(subcmd="add")
    add.add_argument("--bin", help="", required=True)
    add.add_argument("--file", help="", required=True)
    add.add_argument("--mode", help="tlv or ptlv", required=True)
    add.add_argument("--type", help="type number", required=True)

    format = subp.add_parser("format", help="FW")
    format.set_defaults(subcmd="format")
    format.add_argument("--bin", help="", required=True)

    vfy = subp.add_parser("verify", help="FW")
    vfy.set_defaults(subcmd="verify")
    vfy.add_argument("--bin", help="", required=True)
    vfy.add_argument("--sign", help="", required=True)
    vfy.add_argument("--key", help="", required=True)

    tlvcmd = subp.add_parser("tlv", help="FW")
    tlvcmd.set_defaults(subcmd="tlv")
    tlvcmd.add_argument("--bin", help="", required=True)
    tlvcmd.add_argument("--type", help="", required=True)

    gen_key = subp.add_parser("gen_key", help="FW")
    gen_key.set_defaults(subcmd="gen_key")
    gen_key.add_argument("--pubkey", help="", required=False, default="public2048.pem")
    gen_key.add_argument("--prikey", help="", required=False, default="prikey2048.pem")


    args = parser.parse_args()

    if not vars(args):
        return

    if args.subcmd == "build":
        box = create_sebox_with_key("client_key", args.algo)
        box.transfor_bin(box.public_key_file)
        bin_file = args.bin
        FW = ActionFirmware(bin_file)
        FW.format_header()
        box.sign_bin(bin_file)
        if args.algo == "ecdsa":
            FW.add_tlv(FW.IMAGE_TLV_NORMAL, "sign.bin", FW.IMAGE_TLV_ECDSA256_PSS)
        else:
            FW.add_tlv(FW.IMAGE_TLV_NORMAL, "sign.bin", FW.IMAGE_TLV_RSA2048_PSS)
        FW.add_tlv(FW.IMAGE_TLV_NORMAL, "public.bin", FW.IMAGE_TLV_PUBKEY)
    elif args.subcmd == "sign":
        print("enter sign process")
        bin = args.bin
        key = args.key
        box = ActionsSeBox()
        box.sign_bin_with_key(bin, key)
    elif args.subcmd == "trans":
        print("enter trans process")
        file = args.file
        box = ActionsSeBox()
        box.transfor_bin(file)
        print("bin file transform done", file)
    elif args.subcmd == "info":
        print("enter info process")
        bin = args.bin
        print(ActionFirmware(bin))
    elif args.subcmd == "add":
        print("enter add process")
        bin  = args.bin
        file = args.file
        type = int(args.type, 16)
        mode = args.mode
        FW = ActionFirmware(bin)
        if mode == "tlv":
            print("add tlv data")
            FW.add_tlv(FW.IMAGE_TLV_NORMAL, file, type)
        else:
            print("add ptlv data")
            FW.add_tlv(FW.IMAGE_TLV_PROTECT, file, type)
        return
    elif args.subcmd == "format":
        bin  = args.bin
        FW = ActionFirmware(bin)
        FW.format_header()
        return
    elif args.subcmd == "verify":
        bin  = args.bin
        sign = args.sign
        key  = args.key
        box = ActionsSeBox()
        box.verify_bin(sign, bin, key)
        return
    elif args.subcmd == "tlv":
        bin  = args.bin
        ttype = args.type
        fwhd = FW_HEADER(bin)
        print(ttype)
        if ttype == "tlv":
            tlv_start = fwhd.get_tlv_start()
            tlv = FW_TLV(0x5935, bin, tlv_start, 65535)
        else:
            tlv_start = fwhd.get_ptlv_start()
            tlv = FW_TLV(0x593a, bin, tlv_start, fwhd.h_ptlv_size)
        tlv.get_tlv_info()
        return
    elif args.subcmd == "gen_key":
        pubkey = args.pubkey
        prikey = args.prikey
        print(pubkey, prikey)
        box = ActionsSeBox()
        box.gen_key(pubkey, prikey)
        return

def se_load_key(key_dir, algo = "rsa2048"):
    box = create_sebox_with_key(key_dir, algo)
    box.transfor_bin(box.public_key_file)
    return box

def se_main(box, bin_file, algo = "rsa2048", head_size = "512"):
    FW = ActionFirmware(bin_file)
    FW.format_header(head_size)

    box.sign_bin(bin_file)
    if algo == "ecdsa":
        FW.add_tlv(FW.IMAGE_TLV_NORMAL, "sign.bin", FW.IMAGE_TLV_ECDSA256_PSS)
    else:
        FW.add_tlv(FW.IMAGE_TLV_NORMAL, "sign.bin", FW.IMAGE_TLV_RSA2048_PSS)
    FW.add_tlv(FW.IMAGE_TLV_NORMAL, "public.bin", FW.IMAGE_TLV_PUBKEY)
    print(FW)
    return

def se_mbrec(box, bin_file, client_id):
    FW = ActionFirmware(bin_file)
    box.sign_client_bin(client_id)
    FW.add_tlv(FW.IMAGE_TLV_NORMAL, "sign.bin", FW.IMAGE_TLV_CLIENT_PSS)
    return

def __del__():
    if os.path.exists("sign.bin"):
        os.remove("sign.bin")
    if os.path.exists("public.bin"):
        os.remove("public.bin")
    pass

atexit.register(__del__)

if __name__ == '__main__':
    args_process()

