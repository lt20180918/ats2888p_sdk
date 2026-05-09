#!/usr/bin/env python
#
# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0
#

import os
import sys
import glob
import time
import argparse
import platform
import shutil
import subprocess
import re
import xml.etree.ElementTree as ET

#use media production tool or not
CFG_FIRMWARE_NEED_MEDIA_PRODUCT = 0

sdk_arch = "csky"

sdk_build_dir = os.getcwd()
sdk_root = os.path.join(sdk_build_dir, "../")        # hal_samples
sdk_root_parent = os.path.join(sdk_root, "../../")
rtos_root_parent = os.path.join(sdk_root_parent, "zephyr")

sdk_boards_dir = os.path.join(sdk_root, "boards", sdk_arch)

sdk_application_dir=""
sdk_app_dir = os.path.join(sdk_root_parent, "application")
hal_samples_dir = os.path.join(sdk_app_dir, "hal_samples")


soc_root_dir = sdk_root
board_root_dir = sdk_root

sdk_samples_dir = os.path.join(rtos_root_parent, "samples")    # zephyr/samples
sdk_tests_dir = os.path.join(rtos_root_parent, "tests")    # zephyr/tests


sdk_script_dir = sdk_build_dir
sdk_script_prebuilt_dir = os.path.join(sdk_script_dir, "prebuilt")


sdk_product_dir = os.path.join(sdk_script_dir, "product")
#sdk_product_file_dir = os.path.join(sdk_product_dir, "file")


build_config_file = os.path.join(sdk_root, "build/.build_config")

application = ""
sub_app = ""
board_conf = ""
app_conf = ""


def run_cmd(cmd):
    #print(cmd)
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    output, _ = p.communicate()
    #print("%s" % (output.rstrip()))
    return (output, p.returncode)


def is_windows():
    sysstr = platform.system()
    if (sysstr.startswith('Windows') or \
       sysstr.startswith('MSYS') or     \
       sysstr.startswith('MINGW') or    \
       sysstr.startswith('CYGWIN')):
        return True
    else:
        return False

def to_int(str):
    try:
        int(str)
        return int(str)
    except ValueError:
        try:
            float(str)
            return int(float(str))
        except ValueError:
            return False

def read_choice(  tip, path):
    print("")
    print(" %s" %(tip))
    print("")
    dirs = next(os.walk(path))[1]
    i = 0

    dirs_true = []
    filter_dir_list = ['boards', 'build', 'zephyr']
    for file in dirs:
        if file.startswith('.'):
            continue
        if file in filter_dir_list:
            continue
        file_path = os.path.join(path, file)
        if os.path.isdir(file_path):
            i += 1
            dirs_true.append(file)
            print("    %d. %s" %(i, file))

    print("")
    input_prompt = "Which would you like? [" + dirs_true[0] + "] "
    str = ""
    try:
        str = input(input_prompt)
    except Exception as ex:
        print("")
    if to_int(str) != False:
        j = to_int(str)
    else:
        j = 1

    if j > i:
        j = i
    j -= 1
    return dirs_true[j]


def run_cmd(cmd):
    """Echo and run the given command.

    Args:
    cmd: the command represented as a list of strings.
    Returns:
    A tuple of the output and the exit code.
    """
#    print("Running: ", " ".join(cmd))
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    output, _ = p.communicate()
    #print("%s" % (output.rstrip()))
    return (output, p.returncode)

def build_nvram_bin(out_dir, board_dir, app_dir, app_cfg_dir):
    nvram_path = os.path.join(out_dir, "nvram.bin")
    app_cfg_path =  os.path.join(app_cfg_dir, "nvram.prop")
    if os.path.exists(app_cfg_path) == False:
        app_cfg_path =  os.path.join(app_dir, "nvram.prop")
    board_cnf_path =  os.path.join(board_dir, "nvram.prop")
    print("\n build_nvram \n")
    if not os.path.isfile(board_cnf_path):
        print("\n  board nvram %s not exists\n" %(board_cnf_path))
        return
    if not os.path.isfile(app_cfg_path):
        print("\n  app nvram %s not exists\n" %(app_cfg_path))
        #return
    script_nvram_path = os.path.join(sdk_script_dir, 'build_nvram_bin.py')
    cmd = ['python', '-B', script_nvram_path,  '-o', nvram_path, app_cfg_path, board_cnf_path]
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print('make build_nvram_bin error')
        print(outmsg.decode('utf-8'))
        sys.exit(1)
    print("\n build_nvram  finshed\n\n")

def dir_cp(out_dir, in_dir):
    print(" cp dir %s  to dir %s"  %(in_dir, out_dir))
    if os.path.exists(in_dir) == True:
        if os.path.exists(out_dir) == True:
            for parent, dirnames, filenames in os.walk(in_dir):
                for filename in filenames:
                    pathfile = os.path.join(parent, filename)
                    shutil.copyfile(pathfile, os.path.join(out_dir, filename))
        else:
            shutil.copytree(in_dir, out_dir)

def dir_tree_cp(out_dir, in_dir):
    # keep directory structure
    print(" cp dir %s  to dir %s"  %(in_dir, out_dir))
    if os.path.exists(in_dir):
        if os.path.exists(out_dir):
            for parent, dirnames, filenames in os.walk(in_dir):
                for filename in filenames:
                    copy_to_dir = os.path.join(out_dir, os.path.relpath(parent, in_dir))
                    if not os.path.isdir(copy_to_dir):
                        os.mkdir(copy_to_dir)
                    pathfile = os.path.join(parent, filename)
                    shutil.copyfile(pathfile, os.path.join(copy_to_dir, filename))
        else:
            shutil.copytree(in_dir, out_dir)

def check_cp(out_dir, in_dir, name):
    in_cp = os.path.join(in_dir, name)
    out_cp = os.path.join(out_dir, name)
    if os.path.exists(in_cp):
        if os.path.isfile(in_cp) == True:
            print(" cp file %s  to dir %s" %(in_cp,out_cp))
            shutil.copyfile(in_cp, out_cp)
        else :
            dir_tree_cp(out_dir, in_cp)

def build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir, sdfs_name):
    board_sdfs_dir = os.path.join(board_dir, sdfs_name)
    app_sdfs_dir = os.path.join(app_dir, sdfs_name)
    app_cfg_sdfs_dir = os.path.join(app_cfg_dir, sdfs_name)
    #print("\n build_sdfs : app_sdfs_dir %s, board dfs %s\n\n" %(app_sdfs_dir, board_sdfs_dir))
    if (os.path.exists(board_sdfs_dir) == False) \
        and (os.path.exists(app_sdfs_dir) == False) \
        and (os.path.exists(app_cfg_sdfs_dir) == False):
        print("\n build_sdfs :  %s not exists\n\n" %(sdfs_name))
        return

    sdfs_dir = os.path.join(out_dir, sdfs_name)
    if os.path.exists(sdfs_dir) == True:
        shutil.rmtree(sdfs_dir)
        time.sleep(0.1)

    if os.path.exists(board_sdfs_dir) ==  True:
        dir_cp(sdfs_dir, board_sdfs_dir)

    if os.path.exists(app_sdfs_dir) == True:
        dir_cp(sdfs_dir, app_sdfs_dir)

    if os.path.exists(app_cfg_sdfs_dir) == True:
        dir_cp(sdfs_dir, app_cfg_sdfs_dir)

    print("\n build_sdfs : sdfs_dir %s, sdfs_name %s\n\n" %(sdfs_dir, sdfs_name))
    if (sdfs_name == 'fonts') or (sdfs_name == 'res') or (sdfs_name == 'res_b'):
        txtdir = os.path.join(sdfs_dir, "txt")
        if os.path.exists(txtdir) == True:
            shutil.rmtree(txtdir)
        for infile in glob.glob(os.path.join(sdfs_dir, '*.txt')):
            print(" remove file :  %s\n" %(infile))
            os.remove(infile)

    if (sdfs_name == 'ksdfs') or (sdfs_name == 'sdfs'):
        ksym_bin = os.path.join(out_dir, "ksym.bin")
        if os.path.exists(ksym_bin):
            shutil.move(ksym_bin, os.path.join(sdfs_dir, "ksym.bin"))

    script_sdfs_path = os.path.join(sdk_script_dir, 'build_sdfs.py')
    sdfs_bin_path = os.path.join(out_dir, sdfs_name+".bin")
    cmd = ['python', '-B', script_sdfs_path,  '-o', sdfs_bin_path, '-d', sdfs_dir]
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print('make build_sdfs_bin error')
        print(outmsg.decode('utf-8'))
        sys.exit(1)
    print("\n build_sdfs %s finshed\n\n" %(sdfs_name))

def build_sdfs_bin_bydir(out_dir, board_dir, app_dir, app_cfg_dir):
    bpath = os.path.join(board_dir, "fs_sdfs");
    apath = os.path.join(app_cfg_dir, "fs_sdfs");
    if os.path.exists(apath) == False:
        apath = os.path.join(app_dir, "fs_sdfs");
    if (os.path.exists(bpath) == False) and (os.path.exists(apath) == False):
        print('not fs_sdfs')
        return
    all_dirs = {}
    if os.path.exists(bpath) == True:
        for file in os.listdir(bpath):
            print("board list %s ---\n" %(file))
            if os.path.isdir(os.path.join(bpath,file)):
                all_dirs[file] = file
    if os.path.exists(apath) == True:
        for file in os.listdir(apath):
            print("app list %s ---\n" %(file))
            if os.path.isdir(os.path.join(apath,file)):
                all_dirs[file] = file
    for dir in all_dirs.keys():
        print("--build_sdfs %s ---\n" %(dir))
        build_sdfs_bin_name(out_dir, bpath, apath, app_cfg_dir, dir)


def build_sdfs_bin(out_dir, board_dir, app_dir, app_cfg_dir):
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"ksdfs")
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"sdfs")
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"fatfs")
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"res")
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"fonts")
    build_sdfs_bin_name(out_dir, board_dir, app_dir, app_cfg_dir,"res_b")
    build_sdfs_bin_bydir(out_dir, board_dir, app_dir, app_cfg_dir)

def file_link(filename, file_add):
    if not os.path.exists(filename):
        return
    if not os.path.exists(file_add):
        return
    print("file %s, link %s \n" %(filename, file_add))
    with open(file_add, 'rb') as fa:
        file_data = fa.read()
        fa.close()
    fsize = os.path.getsize(filename)
    with open(filename, 'rb+') as f:
        f.seek(fsize, 0)
        f.write(file_data)
        f.close()

def is_config_KALLSYMS(cfg_path):
    bret = False
    print("\n cfg_path =%s\n" %cfg_path)
    fp = open(cfg_path,"r")
    lines = fp.readlines()
    for elem in lines:
        if elem[0] != '#':
            _c = elem.strip().split("=")
            if _c[0] == "CONFIG_KALLSYMS":
                print("CONFIG_KALLSYMS");
                bret = True
                break;
    fp.close
    print("\nCONFIG_KALLSYMS=%d\n" %bret )
    return bret


def build_datafs_bin(out_dir, app_dir, app_cfg_dir, fw_cfgfile):
    script_datafs_path = os.path.join(sdk_script_dir, 'build_datafs.py')

    tree = ET.ElementTree(file=fw_cfgfile)
    root = tree.getroot()
    if (root.tag != 'firmware'):
        sys.stderr.write('error: invalid firmware config file')
        sys.exit(1)

    part_list = root.find('partitions').findall('partition')
    for part in part_list:
        part_prop = {}
        for prop in part:
            part_prop[prop.tag] = prop.text.strip()
        if ('storage_id' in part_prop.keys()) and (part_prop['name'] == 'udisk'):
            app_datafs_dir = os.path.join(app_cfg_dir, part_prop['name'])
            if os.path.exists(app_datafs_dir) == False:
                app_datafs_dir = os.path.join(app_dir, part_prop['name'])
                if os.path.exists(app_datafs_dir) == False:
                    print("\n build_datafs : app config datafs %s not exists\n\n" %(app_datafs_dir))
                    continue
            datafs_cap = int(part_prop['size'], 0)
            datafs_bin_path = os.path.join(out_dir, part_prop['file_name'])
            print('DATAFS (%s) capacity => 0x%x' %(datafs_bin_path, datafs_cap))
            cmd = ['python', '-B', script_datafs_path,  '-o', datafs_bin_path, '-s', str(datafs_cap), '-d', app_datafs_dir]
            (outmsg, exit_code) = run_cmd(cmd)
            if exit_code !=0:
                print('make build_datafs_bin %s error' %(datafs_bin_path))
                print(outmsg.decode('utf-8'))
                sys.exit(1)

    print("\n build_datafs finshed\n\n")


def read_val_by_config(cfg_path, cfg_name):
    val = "0"
    fp = open(cfg_path,"r")
    lines = fp.readlines()
    for elem in lines:
        if elem[0] != '#':
            _c = elem.strip().split("=")
            if _c[0] == cfg_name:
                val = _c[1].strip('"')
                break;
    fp.close
    return val

def read_soc_by_config(cfg_path):
    soc = "falcon"
    fp = open(cfg_path,"r")
    lines = fp.readlines()
    for elem in lines:
        if elem[0] != '#':
            _c = elem.strip().split("=")
            if _c[0] == "CONFIG_SOC_SERIES":
                soc = _c[1].strip('"')
                break;
    fp.close
    return soc

def image_add_checksum(fw_dir_bin, img_bin):
    img_bin_file = os.path.join(fw_dir_bin, img_bin)
    if os.path.exists(img_bin_file) == False:
        return
    print("\nFW: Post build %s\n"%img_bin)
    script_firmware_path = os.path.join(sdk_script_dir, 'pack_app_image.py')
    cmd = ['python', '-B', script_firmware_path, img_bin_file]
    print("\n build cmd : %s\n\n" %(cmd))
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print("pack %s error\n"%img_bin)
        print(outmsg)
        sys.exit(1)


def build_firmware(board, out_dir, board_dir, app_dir, app_cfg_dir, gen_fw):
    print("\n build_firmware : out %s, board %s, app_dir %s cfg_dir %s\n\n" %(out_dir, board_dir, app_dir, app_cfg_dir))

    FW_DIR = os.path.join(out_dir, "_firmware")
    OS_OUTDIR = os.path.join(out_dir, "zephyr")
    if os.path.exists(FW_DIR) == False:
        os.mkdir(FW_DIR)
    FW_DIR_BIN = os.path.join(FW_DIR, "bin")
    if os.path.exists(FW_DIR_BIN) == False:
        os.mkdir(FW_DIR_BIN)

    if is_config_KALLSYMS(os.path.join(OS_OUTDIR, ".config")):
        print("cpy ksym.bin- to fw dir-");
        check_cp(FW_DIR_BIN , OS_OUTDIR, "ksym.bin")


    build_nvram_bin(FW_DIR_BIN, board_dir, app_dir, app_cfg_dir)
    build_sdfs_bin(FW_DIR_BIN, board_dir, app_dir, app_cfg_dir)
    soc = read_soc_by_config(os.path.join(OS_OUTDIR, ".config"))
    print(f"\n build_firmware : soc name= {soc} need_gen_fw={gen_fw}\n")
    dir_cp(FW_DIR_BIN, os.path.join(sdk_script_prebuilt_dir, soc, "common", "bin"))
    dir_cp(FW_DIR_BIN, os.path.join(sdk_script_prebuilt_dir, soc, "bin"))

    production_media_mode = 0
    if gen_fw == '1':
        dir_tree_cp(FW_DIR_BIN, os.path.join(sdk_script_prebuilt_dir, soc, "prebuild"))
        if CFG_FIRMWARE_NEED_MEDIA_PRODUCT == 0:
            product_source_dir = os.path.join(sdk_script_prebuilt_dir, soc, "prebuild", "product")
            check_cp(FW_DIR_BIN, product_source_dir, "")
            production_media_mode = 0
        else:
            product_source_dir = os.path.join(sdk_script_prebuilt_dir, soc, "prebuild", "product_media")
            check_cp(FW_DIR_BIN, product_source_dir, "")
            production_media_mode = 1

    fw_cfgfile = os.path.join(FW_DIR, "firmware.xml")

    #check copy firmware.xml
    check_cp(FW_DIR, board_dir, "firmware.xml")
    check_cp(FW_DIR, app_dir, "firmware.xml")
    check_cp(FW_DIR, app_cfg_dir, "firmware.xml")
    if not os.path.exists(fw_cfgfile):
        print("failed to find out firmware.xml")
        sys.exit(1)

    # check override files
    check_cp(FW_DIR_BIN, board_dir, "adfus_u.bin")
    check_cp(FW_DIR_BIN, board_dir, "adfus.bin")
    check_cp(FW_DIR_BIN, board_dir, "mbrec.bin")
    check_cp(FW_DIR_BIN, board_dir, "afi.bin")
    check_cp(FW_DIR_BIN, board_dir, "bootloader.ini")
    check_cp(FW_DIR_BIN, board_dir, "nand_id.bin")
    check_cp(FW_DIR_BIN, board_dir, "bloader.bin")
    check_cp(FW_DIR_BIN, board_dir, "fw_product.cfg")

    #check_cp(FW_DIR_BIN, app_dir, "prebuild")
    #check_cp(FW_DIR_BIN, app_cfg_dir, "prebuild")
    #check_cp(FW_DIR_BIN, app_cfg_dir, "E_CHECK.FW")
    #check_cp(FW_DIR_BIN, app_cfg_dir, "fwimage.cfg")
    check_cp(FW_DIR_BIN, board_dir, "E_CHECK.FW")
    check_cp(FW_DIR_BIN, board_dir, "encrypt.bin")
    check_cp(FW_DIR_BIN, board_dir, "fw_configuration.cfg")

    print("\nFW: Post build mbrec.bin\n")
    script_firmware_path = os.path.join(sdk_script_dir, 'build_boot_image.py')
    cmd = ['python', '-B', script_firmware_path, os.path.join(FW_DIR_BIN, "mbrec.bin"), \
            os.path.join(FW_DIR_BIN, "bootloader.ini"), \
            os.path.join(FW_DIR_BIN, "nand_id.bin")]
    print("\n build cmd : %s\n\n" %(cmd))
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print('make build_boot_image error')
        print(outmsg.decode('utf-8'))
        sys.exit(1)


    build_datafs_bin(FW_DIR_BIN, app_dir, app_cfg_dir, fw_cfgfile)

    #copy zephyr.bin
    app_bin_src_path = os.path.join(OS_OUTDIR, "zephyr.bin")
    if os.path.exists(app_bin_src_path) == False:
        print("\n app.bin not eixt=%s\n\n"  %(app_bin_src_path))
        return
    #app_bin_dst_path=os.path.join(FW_DIR_BIN, "zephyr.bin")
    app_bin_dst_path=os.path.join(FW_DIR_BIN, "app.bin")
    shutil.copyfile(app_bin_src_path, app_bin_dst_path)

    # write checksum
    image_add_checksum(FW_DIR_BIN, "bloader.bin");
    image_add_checksum(FW_DIR_BIN, "app.bin");

    # signed img
    """
    app_bin_sign_path=os.path.join(FW_DIR_BIN, "app.bin")
    cmd = ['python', '-B', sdk_mcuboot_imgtool,  'sign', \
            '--key', sdk_mcuboot_key,\
            '--header-size', "0x200",\
            '--align', "8", \
            '--version', "1.2",\
            '--slot-size', "0x60000",\
            app_bin_dst_path,\
            app_bin_sign_path]
    print("\n signed cmd : %s\n\n" %(cmd))
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print('signed img error')
        print(outmsg.decode('utf-8'))
        sys.exit(1)

    #copy mcuboot.bin
    boot_bin_src_path = os.path.join(out_dir, "boot", "zephyr", "zephyr.bin")
    if os.path.exists(boot_bin_src_path) == False:
        print("\n mcuboot not eixt=%s\n\n"  %(boot_bin_src_path))
        return
    shutil.copyfile(boot_bin_src_path, os.path.join(FW_DIR_BIN, "mcuboot.bin"))
    """
    print("\n--board %s ==--\n\n"  %( board))
    script_firmware_path = os.path.join(sdk_script_dir, 'build_firmware.py')
    cmd = ['python', '-B', script_firmware_path,  '-c', fw_cfgfile, \
            '-e', os.path.join(FW_DIR_BIN, "encrypt.bin"),\
            '-ef', os.path.join(FW_DIR_BIN, "E_CHECK.FW"),\
            '-s', "eagle",\
            '-b', board,\
            '-m', str(production_media_mode),\
            '-g', gen_fw]
    print("\n build cmd : %s\n\n" %(cmd))
    (outmsg, exit_code) = run_cmd(cmd)
    if exit_code !=0:
        print('make build_firmware error\n')
        print(outmsg.decode('utf-8'))
        sys.exit(1)


def build_zephyr_app_by_gcc(board, out_dir, app_dir, app_cfg_p, libname):
    build_args = "west build -p auto -b " + board
    build_args += " -d " + out_dir + "  " + app_dir
    build_args += "  -DEXTRA_CFLAGS=" + "-Werror"
    build_args += "  -DEXTRA_CXXFLAGS=" + "-Werror"
    #build_args += "  -DBOARD_ROOT=" + board_root_dir
    #build_args += "  -DSOC_ROOT=" + soc_root_dir
    if app_cfg_p != ".":
        cfg_file = os.path.join(app_cfg_p, "prj.conf")
        if os.path.exists(os.path.join(app_dir,cfg_file)) == True:
            if (is_windows()):
                cfg_file = cfg_file.replace('\\', '/')
            build_args += " -DCONF_FILE=" + cfg_file

    os.chdir(sdk_root)
    print("\n bulid cmd:%s \n\n" %(build_args))
    ret = os.system(build_args)
    if ret != 0:
        print("\n bulid error\n")
        sys.exit(1)


def build_zephyr_menuconfig(out_dir):
    build_args = "west build -d " + out_dir
    build_args += " -t menuconfig"
    print("\n bulid cmd:%s \n\n" %(build_args))
    ret = os.system(build_args)
    if ret != 0:
        print("\n bulid error\n")
        sys.exit(1)

def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument('-n', dest="cfgdel", help="remove cur build_config", action="store_true", required=False)
    parser.add_argument('-c', dest="clear", help="remove board out dir and build_config", action="store_true", required=False)
    parser.add_argument('-m', dest='menuconfig', help="do sdk Configuration", action="store_true", default=False)
    parser.add_argument('-p', dest='pack', help="pack firmware only", action="store_true", default=False)
    parser.add_argument('-l', dest="libname", help="build lib", required=False)
    parser.add_argument('-t', dest="sample", help="build zephyr sample, default build applicaction", action="store_true", required=False)
    parser.add_argument('-u', dest="test", help="build test, default build applicaction", action="store_true", required=False)
    #parser.add_argument('-a', dest="hal_sample", help="build hal sample, default build applicaction", action="store_true", required=False)
    parser.add_argument('-r', dest="product", help="uart product", required=False)
    parser.add_argument('-s', dest="specialapp", help="build special sample, use given app path", required=False)
    parser.add_argument('-g', dest="gen_fw", help="generate firmware file", action="store_true", required=False)


    print("build")
    args = parser.parse_args()

    use_given_app_path = False
    if args.sample == True:  # zephyr/samples use -t
        sdk_application_dir = sdk_samples_dir
    elif args.test == True:  # zephyr/tests use -u
        sdk_application_dir = sdk_tests_dir
    elif args.specialapp != None: # use given app path
        sdk_application_dir = os.path.abspath(args.specialapp)
        use_given_app_path = True
    else: # default hal_samples
        sdk_application_dir = hal_samples_dir

    if (is_windows()):
        sdk_application_dir = sdk_application_dir.replace('/', '\\')

    print("sdk_application_dir: %s" %(sdk_application_dir))
    print("use_given_app_path: %d" %(use_given_app_path))

    application = ""
    sub_app = ""
    board_conf = ""
    app_conf  = ""

    if args.cfgdel == True:
        if os.path.exists(build_config_file) == True:
            os.remove(build_config_file)
            #sys.exit(0)

    if os.path.exists(build_config_file) == True:
        fp = open(build_config_file,"r")
        lines = fp.readlines()
        for elem in lines:
            if elem[0] != '#':
                _c = elem.strip().split("=")
                if _c[0] == "APPLICATION":
                    application = _c[1]
                elif _c[0] == "BOARD":
                    board_conf  = _c[1]
                elif _c[0] == "SUB_APP":
                    sub_app = _c[1]
                elif _c[0] == "APP_CONF":
                    app_conf = _c[1]
        fp.close

    if use_given_app_path == True:
        application=os.path.basename(os.path.normpath(sdk_application_dir))

    if os.path.exists(build_config_file) == False:
        board_conf = read_choice("Select boards configuration:", sdk_boards_dir)

        if use_given_app_path == False:
            application = read_choice("Select application:", sdk_application_dir)
            sub_app = ""
            app_cfg_dir=os.path.join(sdk_application_dir, application)
            if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
                sub_app = read_choice("Select "+ application+" sub app:", os.path.join(sdk_application_dir, application))
                app_cfg_dir=os.path.join(app_cfg_dir, sub_app)
        else:
            app_cfg_dir=sdk_application_dir
            application=os.path.basename(os.path.normpath(sdk_application_dir))

        print("application: %s\n" %(application))

        if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
            sub_app_r = read_choice("Continue to select sub app:", app_cfg_dir)
            app_cfg_dir = os.path.join(app_cfg_dir, sub_app_r)
            sub_app = os.path.join(sub_app, sub_app_r)
            if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
                sub_app_r = read_choice("Continue to select sub-1 app:", app_cfg_dir)
                app_cfg_dir = os.path.join(app_cfg_dir, sub_app_r)
                sub_app = os.path.join(sub_app, sub_app_r)
                if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
                    print("application  %s not have CMakeLists.txt\n\n" %(app_cfg_dir))
                    sys.exit(0)
        app_conf = ""
        if os.path.exists(os.path.join(app_cfg_dir, "app_conf")) == True:
            app_conf = read_choice("Select application conf:", os.path.join(app_cfg_dir, "app_conf"))
            app_cfg_dir = os.path.join(app_cfg_dir, "app_conf", app_conf);

        fp = open(build_config_file,"w")
        fp.write("# Build config\n")
        fp.write("BOARD=" + board_conf + "\n")
        fp.write("APPLICATION=" + application + "\n")
        fp.write("SUB_APP=" + sub_app + "\n")
        fp.write("APP_CONF=" + app_conf + "\n")
        fp.close()


    print("\n--== Build application %s (sub %s) (app_conf %s)  board %s ==--\n\n"  %(application, sub_app, app_conf,
        board_conf))

    if use_given_app_path == False:
        if os.path.exists(os.path.join(sdk_application_dir, application, "CMakeLists.txt")) == True:
            application_path = os.path.join(sdk_application_dir, application)
        else:
            application_path = os.path.join(sdk_application_dir, application, sub_app)
    else:
        if os.path.exists(os.path.join(sdk_application_dir, "CMakeLists.txt")) == True:
            application_path = sdk_application_dir
        else:
            print("application  %s not have CMakeLists.txt\n\n" %(sdk_application_dir))
            sys.exit(0)

    print("application_path: %s\n" %(application_path))
    if os.path.exists(application_path) == False:
        print("\nNo application at %s \n\n" %(sdk_application_dir))
        sys.exit(1)

    if os.path.exists(os.path.join(application_path,  "app_conf")) == True:
        application_cfg_reldir=os.path.join("app_conf", app_conf)
    elif os.path.exists(os.path.join(application_path,  "boards")) == True:
        application_cfg_reldir =os.path.join("boards", board_conf)
    else :
        application_cfg_reldir = "."

    print(" application cfg dir %s, \n\n" %(application_cfg_reldir))

    sdk_out = os.path.join(application_path, "outdir")
    sdk_build = os.path.join(sdk_out, board_conf)
    if args.clear == True:
        print("\n Clean build out=%s \n\n"  %(sdk_out))
        if os.path.exists(sdk_out) == True:
            shutil.rmtree(sdk_out, True)
            time.sleep(0.01)
        sys.exit(0)

    if args.menuconfig == True:
        if os.path.exists(sdk_build) == True:
            build_zephyr_menuconfig(sdk_build)
        else:
            print("please build")
        sys.exit(1)

    print("\n sdk_build=%s \n\n"  %(sdk_build))
    if os.path.exists(sdk_build) == False:
        os.makedirs(sdk_build)


    board_conf_path = os.path.join(sdk_boards_dir, board_conf)
    if os.path.exists(board_conf_path) == False:
        print("\nNo board at %s \n\n" %(board_conf_dir))
        sys.exit(1)

    print('\nboard_conf_path=%s \n\n' %(board_conf_path))

    if args.pack == False:
        build_zephyr_app_by_gcc(board_conf, sdk_build, application_path, application_cfg_reldir, args.libname)

    need_gen_fw = '0'
    if args.gen_fw == True:
        need_gen_fw = '1'
    build_firmware(board_conf, sdk_build, board_conf_path, application_path, os.path.join(application_path, application_cfg_reldir), need_gen_fw)
    print("build finished")

    FW_DIR = os.path.join(sdk_build, "_firmware")
    FW_DIR_BIN = os.path.join(FW_DIR, "bin")


    #copy bin file from outdir to product file dir
    for file in os.listdir(FW_DIR_BIN):
        if file.endswith(".bin"):
            source_file = os.path.join(FW_DIR_BIN, file)
            target_file = os.path.join(sdk_product_dir, file)
            print("copy from %s to %s\n" %(source_file, target_file))
            shutil.copyfile(source_file, target_file)
    print('\ncopy bin file OK!\n\n')

    if args.product:
        print('\nprepare product ini: %s \n\n' %(args.product))

        FW_DIR_BIN_ORIG = os.path.join(FW_DIR, "bin_orig")

        upg_cfgfile = os.path.join(FW_DIR_BIN_ORIG, 'product.ini')
        upg_dst_cfgfile = os.path.join(sdk_product_dir, 'download.ini')
        if os.path.exists(upg_dst_cfgfile) == True:
            os.remove(upg_dst_cfgfile)

        with open(upg_cfgfile, 'r') as f, open(upg_dst_cfgfile, 'w') as f_u:
            f_u.write('port=%d\n' %(int(args.product)))
            f_u.write("adfu_switch bin/adfus.bin 0x21010000 0x21010001\n")

            content = f.readlines()
            for line in content:
                #print('line = %s \n' %(line))
                if line.startswith('adfu'):
                    continue
                if line.startswith('verify'):
                    continue
                if line.startswith('clear'):
                    continue
                #if line.startswith('payload'):
                #    continue
                f_u.write(line)

        f.close()
        f_u.close()

        print('\nprepare product ini OK!\n\n')

    print('\ncan do product now!\n\n')


if __name__ == "__main__":
    main(sys.argv)
