#!/usr/bin/env python3
"""Build the size-optimized C6 Arduino SDK without modifying Arduino's installation."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import urllib.request
import venv

IDF_REV = "b774170ff46c393eeb5e495ea37936038d3f4f4f"
IDF_REMOTE = "https://github.com/espressif/esp-idf.git"
CONSTRAINTS_URL = "https://dl.espressif.com/dl/esp-idf/espidf.constraints.v5.5.txt"
CONSTRAINTS_SHA = "37f5a6814195f23c3b0d802921857a2e30d9981783b7ce5b906b0a9ba5d5a253"
ROOT = Path(__file__).resolve().parents[1]
TOOLS = Path.home() / ".arduino15/packages/esp32/tools"
DEFAULT_WORK = ROOT / ".tools/c6-sdk"
OPTIONS = {
    "COMPILER_OPTIMIZATION_ASSERTIONS_ENABLE": "n",
    "COMPILER_OPTIMIZATION_ASSERTIONS_SILENT": "y",
    "COMPILER_OPTIMIZATION_CHECKS_SILENT": "y",
    "OPENTHREAD_ENABLED": "n",
    "IEEE802154_ENABLED": "n",
    "BT_NIMBLE_MAX_CONNECTIONS": "1",
    "NIMBLE_MAX_CONNECTIONS": "1",
    "COMPILER_SAVE_RESTORE_LIBCALLS": "y",
    "BLE_MESH": "n",
    "ESP_COREDUMP_ENABLE_TO_FLASH": "n",
    "ESP_COREDUMP_ENABLE_TO_NONE": "y",
    "ESPTOOLPY_FLASHMODE_QIO": "n",
    "ESPTOOLPY_FLASHMODE_DIO": "y",
    "ESPTOOLPY_FLASHFREQ_80M": "n",
    "ESPTOOLPY_FLASHFREQ_40M": "y",
}
CONFIG_NAME = re.compile(r"^(?:# )?(CONFIG_\w+)(?:=| is not set)", re.M)
DEFINE = re.compile(r"^#define (CONFIG_\w+) (.+)$", re.M)
MAIN_DEPS = ("app_update bt driver esp_driver_gpio esp_driver_rmt esp_netif esp_timer "
             "esp_wifi espcoredump esp_partition esp_system fatfs freertos heap log lwip "
             "mbedtls nvs_flash pthread spiffs vfs")


def customized_config(stock):
    for name, value in OPTIONS.items():
        key = f"CONFIG_{name}"
        line = f"# {key} is not set" if value == "n" else f"{key}={value}"
        stock, count = re.subn(rf"^(?:{key}=.*|# {key} is not set)$", line, stock, flags=re.M)
        if count != 1:
            raise ValueError(f"Unexpected stock SDK setting: {key}")
    return stock


def replace_file(source, destination):
    destination.unlink(missing_ok=True)
    shutil.copy2(source, destination)


def export_sdk(stock, build, config, overlay):
    if not overlay.exists():
        shutil.copytree(stock, overlay)
    archives = set()
    for source in sorted((build / "esp-idf").rglob("lib*.a")):
        name = "libmbedtls_2.a" if source.name == "libmbedtls.a" and source.parent.name == "library" else source.name
        destination = overlay / "lib" / name
        if destination.exists():
            replace_file(source, destination)
            archives.add(name)
    if not {"libbt.a", "libesp_wifi.a", "liblwip.a", "libmbedtls.a", "libmbedtls_2.a", "libmbedcrypto.a"} <= archives:
        raise ValueError("Incomplete C6 SDK archive set")

    # The Arduino header also contains settings for managed components absent
    # from the IDF build. Keep those and reconcile the native SDK settings.
    header = stock / "dio_qspi/include/sdkconfig.h"
    old = header.read_text()
    old_vars = dict(DEFINE.findall(old))
    new_vars = dict(DEFINE.findall((build / "config/sdkconfig.h").read_text()))
    names = {name for name in CONFIG_NAME.findall(config.read_text()) if old_vars.get(name) != new_vars.get(name)}
    names.update(name for name in old_vars if name.startswith(("CONFIG_OPENTHREAD_", "CONFIG_IEEE802154_", "CONFIG_BLE_MESH_")))
    def update(match):
        name = match[1]
        if name not in names:
            return match[0]
        return f"#define {name} {new_vars[name]}" if name in new_vars else ""
    output = DEFINE.sub(update, old)
    output += "".join(f"#define {name} {new_vars[name]}\n" for name in sorted(names - old_vars.keys()) if name in new_vars)
    (overlay / "dio_qspi/include/sdkconfig.h").write_text(output)
    replace_file(config, overlay / "sdkconfig")
    for name in ("sections.ld", "memory.ld"):
        replace_file(build / "esp-idf/esp_system/ld" / name, overlay / "ld" / name)
    linker = overlay / "ld/sections.ld"
    script = linker.read_text()
    marker = "    _iram_text_start = ABSOLUTE(.);"
    if script.count(marker) != 1:
        raise ValueError("Cannot place RISC-V register helpers in IRAM")
    linker.write_text(script.replace(marker, marker + "\n    *libgcc.a:save-restore.o(.text .text.*)"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arduino-tools", type=Path, default=TOOLS)
    parser.add_argument("--work-dir", type=Path, default=DEFAULT_WORK)
    parser.add_argument("--idf-path", type=Path, help="Reuse a checkout of the exact ESP-IDF revision")
    args = parser.parse_args()
    stock = args.arduino_tools.resolve() / "esp32c6-libs/3.3.12"
    compiler = args.arduino_tools.resolve() / "esp-rv32/2601/bin"
    settings = customized_config((stock / "sdkconfig").read_text())
    work = args.work_dir.resolve()
    work.mkdir(parents=True, exist_ok=True)
    idf = args.idf_path.resolve() if args.idf_path else work / "esp-idf"
    if not idf.exists():
        subprocess.run(["git", "init", "-q", str(idf)], check=True)
    if not args.idf_path:
        remotes = subprocess.check_output(["git", "-C", str(idf), "remote"], text=True).splitlines()
        if "origin" not in remotes:
            subprocess.run(["git", "-C", str(idf), "remote", "add", "origin", IDF_REMOTE], check=True)
        head = subprocess.run(["git", "-C", str(idf), "rev-parse", "--verify", "HEAD"], capture_output=True)
        if head.returncode:
            subprocess.run(["git", "-C", str(idf), "fetch", "--depth=1", "origin", IDF_REV], check=True)
            subprocess.run(["git", "-C", str(idf), "checkout", "--detach", "FETCH_HEAD"], check=True)
        subprocess.run(["git", "-C", str(idf), "submodule", "sync", "--recursive"], check=True)
    if subprocess.check_output(["git", "-C", str(idf), "rev-parse", "HEAD"], text=True).strip() != IDF_REV:
        raise ValueError("C6 SDK requires the pinned ESP-IDF revision")
    subprocess.run(["git", "-C", str(idf), "submodule", "update", "--init", "--recursive", "--depth", "1", "--jobs", "4"], check=True)
    identity = hashlib.sha256(Path(__file__).read_bytes() + settings.encode()).hexdigest()
    config_dir = work / "idf-tools"
    config_dir.mkdir(exist_ok=True)
    constraints = config_dir / "espidf.constraints.v5.5.txt"
    data = constraints.read_bytes() if constraints.exists() else urllib.request.urlopen(CONSTRAINTS_URL, timeout=30).read()
    if hashlib.sha256(data).hexdigest() != CONSTRAINTS_SHA:
        raise ValueError("ESP-IDF Python constraints checksum mismatch")
    constraints.write_bytes(data)
    if sys.version_info[:2] != (3, 12):
        raise SystemExit("Use Python 3.12 to prepare the C6 SDK")
    env_path = work / "venv"
    if not (env_path / "bin/pip").exists():
        venv.EnvBuilder(with_pip=True).create(env_path)
    env_python = env_path / "bin/python"
    subprocess.run([str(env_python), "-m", "pip", "install", "-c", str(constraints),
                    "-r", str(idf / "tools/requirements/requirements.core.txt"),
                    "cmake==3.31.10", "ninja==1.13.0"], check=True)
    project = work / "sdk-project"
    (project / "main").mkdir(parents=True, exist_ok=True)
    (project / "CMakeLists.txt").write_text(
        'cmake_minimum_required(VERSION 3.16)\nset(COMPONENTS main)\n'
        'include($ENV{IDF_PATH}/tools/cmake/project.cmake)\nproject(lighthouse-c6-sdk-trial)\n'
        'idf_build_set_property(COMPILE_OPTIONS "-Oz" APPEND)\n')
    (project / "main/CMakeLists.txt").write_text(
        f'idf_component_register(SRCS "main.c" REQUIRES {MAIN_DEPS})\n')
    (project / "main/main.c").write_text("void app_main(void) {}\n")
    config = project / "sdkconfig"
    config.write_text(settings)
    build = work / "idf-build"
    env = dict(os.environ, IDF_PATH=str(idf), IDF_TOOLS_PATH=str(config_dir),
               IDF_PYTHON_ENV_PATH=str(env_path), IDF_COMPONENT_MANAGER="0",
               PATH=os.pathsep.join((str(env_path/"bin"), str(compiler), os.environ["PATH"])))
    subprocess.run(["cmake", "-G", "Ninja", "-S", str(project), "-B", str(build),
                    "-DIDF_TARGET=esp32c6", f"-DPYTHON={env_python}"], check=True, env=env)
    subprocess.run(["cmake", "--build", str(build), "-j", "4"], check=True, env=env)
    overlay = work / "sdk"
    stamp = overlay / ".lighthouse-c6-sdk"
    stamp.unlink(missing_ok=True)
    export_sdk(stock, build, config, overlay)
    stamp.write_text(identity + "\n")
    print(f"C6 SDK ready: {overlay}")


if __name__ == "__main__":
    main()
