Import("env")

import os
import subprocess


def merge_firmware(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")
    dist_dir = os.path.join(project_dir, "dist")
    os.makedirs(dist_dir, exist_ok=True)
    out_path = os.path.join(dist_dir, "cyd-e32r35t-bt-gps.bin")

    bootloader = os.path.join(build_dir, "bootloader.bin")
    partitions = os.path.join(build_dir, "partitions.bin")
    firmware = os.path.join(build_dir, "firmware.bin")

    esptool_dir = env.PioPlatform().get_package_dir("tool-esptoolpy")
    esptool_py = os.path.join(esptool_dir, "esptool.py")
    python = env.subst("$PYTHONEXE")

    cmd = [
        python,
        esptool_py,
        "--chip",
        "esp32",
        "merge_bin",
        "-o",
        out_path,
        "--flash_mode",
        "dio",
        "--flash_freq",
        "40m",
        "--flash_size",
        "4MB",
        "0x1000",
        bootloader,
        "0x8000",
        partitions,
        "0x10000",
        firmware,
    ]
    print("Merging flash image:", out_path)
    subprocess.check_call(cmd)


env.AddPostAction("$BUILD_DIR/firmware.bin", merge_firmware)
