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
import filecmp

sdk_arch = "csky"
sdk_root = os.getcwd()
sdk_root = os.path.join(sdk_root, "../")
sdk_root_parent = os.path.join(sdk_root, "../../")
rtos_root_parent = os.path.join(sdk_root_parent, "zephyr")
#sdk_mcuboot_dir=os.path.join(sdk_root_parent, "bootloader", "mcuboot")
#sdk_mcuboot_imgtool = os.path.join(sdk_mcuboot_dir, "scripts", "imgtool.py")
#sdk_mcuboot_key= os.path.join(sdk_mcuboot_dir, "root-rsa-2048.pem")

#sdk_mcuboot_app_path=os.path.join(sdk_mcuboot_dir, "boot", "zephyr")
sdk_boards_dir = os.path.join(sdk_root, "boards", sdk_arch)
#sdk_application_dir = os.path.join(sdk_root_parent, "application")
sdk_application_dir=""
sdk_application_name = "ota_app"
sdk_app_dir = os.path.join(sdk_root_parent, "application")
#hal_samples_dir = os.path.join(sdk_root, "samples")
soc_root_dir = os.path.join(sdk_root_parent, "hal/actions")
board_root_dir = sdk_root
sdk_samples_dir = os.path.join(rtos_root_parent, "samples")
sdk_tests_dir = os.path.join(rtos_root_parent, "tests")
sdk_script_dir = os.path.join(sdk_root, "build")
sdk_script_prebuilt_dir = os.path.join(sdk_root, "prebuilt")
build_config_file = os.path.join(sdk_root, "build/.build_config")

application = ""
sub_app = ""
board_conf = ""
app_conf = ""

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

    for file in dirs:
        file_path = os.path.join(path, file)
        if os.path.isdir(file_path):
            i += 1
            print("    %d. %s" %(i, file))

    print("")
    input_prompt = "Which would you like? [" + dirs[0] + "] "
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
    return dirs[j]
    
def read_choice_file(  tip, path):
    print("")
    print(" %s" %(tip))
    print("")
    files = next(os.walk(path))[2]
    i = 0
    for file in files:
        file_path = os.path.join(path, file)
        if os.path.isfile(file_path):
            i += 1
            print("    %d. %s" %(i, file))

    print("")
    input_prompt = "Which would you like? [" + files[0] + "] "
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
    return files[j]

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

def build_zephyr_app_by_keil(board, out_dir, app_dir, app_cfg_p, libname, silent):
    if (is_windows()):
        os.chdir(sdk_root)
        build_args = "ninja2mdk.cmd " + board
        build_args += "  " + os.path.relpath(app_dir)
        build_args += "  " + app_cfg_p
        if libname is not None:
            build_args += "  " + libname
        print("\n bulid cmd:%s \n\n" %(build_args))
        ret = os.system(build_args)
        if ret != 0:
            print("\n bulid error\n")
            sys.exit(1)
        print("\n Warning: please build using Keil-MDK! \n\n")
        if silent == False:
            mdk_dir = os.path.join(out_dir, "mdk_clang")
            os.startfile(os.path.join(mdk_dir, "mdk_clang.uvprojx"))
        sys.exit(0)
    else:
        print("\n Error: please build on windows! \n\n")
        sys.exit(1)

def build_zephyr_app_by_gcc(board, out_dir, app_dir, app_cfg_p, libname, silent):
    build_args = "west build -p auto -b " + board
    build_args += " -d " + out_dir + "  " + app_dir
    #build_args += "  -DBOARD_ROOT=" + board_root_dir
    #build_args += "  -DSOC_ROOT=" + soc_root_dir
    if app_cfg_p != ".":
        cfg_file = os.path.join(app_cfg_p, "prj.conf")
        if os.path.exists(os.path.join(app_dir,cfg_file)) == True:
            if (is_windows()):
                cfg_file = cfg_file.replace('\\', '/')
            build_args += " -- " + " -DCONF_FILE=" + cfg_file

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


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument('-n', dest="cfgdel", help="remove cur build_config", action="store_true", required=False)
    parser.add_argument('-c', dest="clear", help="remove board out dir and build_config", action="store_true", required=False)
    parser.add_argument('-m', dest='menuconfig', help="do sdk Configuration", action="store_true", default=False)
    parser.add_argument('-p', dest='pack', help="pack firmware only", action="store_true", default=False)
    parser.add_argument('-l', dest="libname", help="build lib", required=False)
    parser.add_argument('-s', dest="silent", help="silent mode", action="store_true", required=False)
    parser.add_argument('-t', dest="sample", help="build sample, default build applicaction", action="store_true", required=False)
    parser.add_argument('-u', dest="test", help="build test, default build applicaction", action="store_true", required=False)
    parser.add_argument('-a', dest="hal_sample", help="build hal sample, default build applicaction", action="store_true", required=False)
    parser.add_argument('-k', dest="bkeil", help="build by keil, default by gcc ", action="store_true", required=False)

    print("build")
    args = parser.parse_args()
    
    if args.sample == True:  # zephyr/samples use -t
        sdk_application_dir = sdk_samples_dir
    elif args.test == True:  # zephyr/tests use -u
        sdk_application_dir = sdk_tests_dir
    elif args.hal_sample == True:  # ./samples use -a
        sdk_application_dir = hal_samples_dir
    else: # application
        sdk_application_dir = sdk_app_dir

    if (is_windows()):
        sdk_application_dir = sdk_application_dir.replace('/', '\\')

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


    if os.path.exists(build_config_file) == False:
        board_conf = read_choice("Select boards configuration:", sdk_boards_dir)
        #application = read_choice("Select application:", sdk_application_dir)
        application = sdk_application_name
        sub_app = ""
        app_cfg_dir=os.path.join(sdk_application_dir, application)
        if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
            sub_app = read_choice("Select "+ application+" sub app:", os.path.join(sdk_application_dir, application))
            app_cfg_dir=os.path.join(app_cfg_dir, sub_app)
        if os.path.exists(os.path.join(app_cfg_dir, "CMakeLists.txt")) == False:
            print("application  %s not have CMakeLists.txt\n\n" %(app_cfg_dir))
            sys.exit(0)
        app_conf = ""
        board_conf_path = os.path.join(sdk_boards_dir, board_conf)
        if os.path.exists(os.path.join(board_conf_path,  "configs")) == True:
            app_conf_dir=os.path.join(board_conf_path,  "configs")
            app_conf = read_choice("Select application conf:", app_conf_dir)
            print(" app_conf  %s, \n\n" %(app_conf))
            if os.path.exists(os.path.join(app_conf_dir, app_conf)) == False:
                print("\n app.conf not eixt=%s\n\n"  %(os.path.join(app_conf_dir, app_conf)))
                sys.exit(1)

        fp = open(build_config_file,"w")
        fp.write("# Build config\n")
        fp.write("BOARD=" + board_conf + "\n")
        fp.write("APPLICATION=" + application + "\n")
        fp.write("SUB_APP=" + sub_app + "\n")
        fp.write("APP_CONF=" + app_conf + "\n")
        fp.close()


    print("\n--== Build application %s (sub %s) (app_conf %s)  board %s ==--\n\n"  %(application, sub_app, app_conf,
        board_conf))


    if os.path.exists(os.path.join(sdk_application_dir, application, "CMakeLists.txt")) == True:
        application_path = os.path.join(sdk_application_dir, application)
    else:
        application_path = os.path.join(sdk_application_dir, application, sub_app)

    if os.path.exists(application_path) == False:
        print("\nNo application at %s \n\n" %(sdk_application_dir))
        sys.exit(1)

    if os.path.exists(os.path.join(application_path,  "app_conf")) == True:
        application_cfg_reldir=os.path.join("app_conf", app_conf)
    elif os.path.exists(os.path.join(application_path,  "boards")) == True:
        application_cfg_reldir =os.path.join("boards", board_conf)
    else :
        application_cfg_reldir = "."

    #copy app.conf to prj.conf
    board_conf_path = os.path.join(sdk_boards_dir, board_conf)
    solution_conf = os.path.join(board_conf_path,  "configs", app_conf)
    solution_conf = os.path.join(solution_conf,  "app.conf")
    print(" app_conf  %s, \n\n" %(solution_conf))
    prj_conf = os.path.join(application_path, "prj.conf")
    if os.path.exists(prj_conf) == False:
        shutil.copyfile(solution_conf, prj_conf)
    elif filecmp.cmp(solution_conf, prj_conf, shallow=False) == False:
        shutil.copyfile(solution_conf, prj_conf)
        
    #copy board_conf.dts to board_conf_path
    board_conf_path = os.path.join(sdk_boards_dir, board_conf)
    solution_dts = os.path.join(board_conf_path,  "configs", app_conf)
    solution_dts = os.path.join(solution_dts,  board_conf + ".dts")
    print(" solution_dts  %s, \n\n" %(solution_dts))
    board_dts = os.path.join(board_conf_path, board_conf + ".dts")
    if os.path.exists(board_dts) == False:
        shutil.copyfile(solution_dts, board_dts)
    elif filecmp.cmp(solution_dts, board_dts, shallow=False) == False:
        shutil.copyfile(solution_dts, board_dts)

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

    #build_zephyr_app(board_conf, sdk_build_boot, sdk_mcuboot_app_path)
    if args.pack == False:
        if args.bkeil == True:
            build_zephyr_app_by_keil(board_conf, sdk_build, application_path, application_cfg_reldir, args.libname, args.silent)
        else:
            build_zephyr_app_by_gcc(board_conf, sdk_build, application_path, application_cfg_reldir, args.libname, args.silent)

    FW_DIR = os.path.join(sdk_build, "_firmware")
    OS_OUTDIR = os.path.join(sdk_build, "zephyr")
    if os.path.exists(FW_DIR) == False:
        os.mkdir(FW_DIR)
    shutil.copyfile(os.path.join(OS_OUTDIR, "zephyr.bin"), os.path.join(FW_DIR, "ota_app.bin"))
    
    # image_add_checksum(FW_DIR, "ota_app.bin")
    #build_firmware(board_conf, sdk_build, board_conf_path, application_path, os.path.join(application_path, application_cfg_reldir))
    print("build finished")


if __name__ == "__main__":
    main(sys.argv)
