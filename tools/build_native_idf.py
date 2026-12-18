#!/usr/bin/env python3
"""Build ESP-IDF firmware and optionally assemble WebFlasher assets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import re

from firmware_assets import APP_LIMIT, ROOT, render_dashboard, render_portal_assets
from ota_package import package, unpack
from prepare_c6_sdk import IDF_REV
from rs_boards import BOARDS
from rs_matter_link import (validate_cache_safe_symbols, validate_diagnostics_symbols,
                            validate_wifi_wrapper, validate_setup_portal, validate_riscv_register_helpers)

PROFILES = tuple(BOARDS)
from build_rs_matter import VERSION, RS_REV, write_package


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def rust_library(board, build):
    source = ROOT / 'firmware/rust'
    crate = build / 'rust'
    crate.mkdir(exist_ok=True)
    # The Matter software version comes from Cargo. Keep the release
    # manifest untouched while building this isolated test version.
    if not (crate/'src').exists():
        (crate/'src').symlink_to(source/'src', target_is_directory=True)
    if (crate/'src').resolve() != (source/'src').resolve():
        raise ValueError('Build directory belongs to another source tree')
    for f in ('Cargo.toml', 'Cargo.lock'):
        contents, changes = re.subn(
            r'(name = "lighthouse-rs-matter"\nversion = ")[^"]+"',
            lambda m: m[1]+VERSION+'"', (source/f).read_text())
        if changes != 1:
            raise ValueError('Unexpected Rust manifest')
        (crate/f).write_text(contents)
    target = board['target']
    flags = '-Zlocation-detail=none'
    if target.startswith('riscv32'):
        flags += ' -C llvm-args=-enable-machine-outliner=never'
    flags += ' --cfg sha2_backend_soft="compact" --cfg aes_backend_soft="compact"'
    env = os.environ.copy()
    env['CARGO_TARGET_' + target.upper().replace('-', '_') + '_RUSTFLAGS'] = flags
    features = 'c6-mdns-recovery' + (',matter-warn-log' if not board['chip'] else '')
    if not output('rustc', '+esp', '--version').startswith('rustc 1.97.0'):
        raise ValueError('Use the pinned Espressif Rust 1.97.0 toolchain')
    target_dir = source / 'target'
    subprocess.run(['cargo', '+esp', 'build', '--locked', '--release', '--features', features,
                    '-Z', 'build-std=core,alloc', '--target', target, '--target-dir', target_dir],
                   cwd=crate, env=env, check=True)
    return target_dir / target / 'release/liblighthouse_rs_matter.a'


def generate(folder, name, board):
    folder.mkdir(parents=True, exist_ok=True)
    (folder/'web_ui_gzip.h').write_text(render_dashboard(
        VERSION, board['label'], name, folder/'matter-ui.html'))
    (folder/'wifi_portal_gzip.h').write_text(render_portal_assets())
    legacy = json.loads((ROOT/'tools/legacy_dashboards.json').read_text())[name]
    (folder/'slot_identity.h').write_text(
        f'#define LH_SLOT_PREFIX "LH-SLOT:{name}:"\n'
        'constexpr bridge::LegacyDashboard legacyDashboards[] = {\n'
        + ''.join(f'  {{"{v}", "{etag}"}},\n' for v, etag in legacy.items()) + '};\n')


def profile_define(board):
    if board['arduino'].startswith('XIAO_'):
        return 'ARDUINO_' + board['arduino']
    return board.get('define', '')


def check_config(config, board):
    required = {'BOOTLOADER_APP_ROLLBACK_ENABLE=y', 'BT_NIMBLE_MAX_CONNECTIONS=1',
                'ESPTOOLPY_FLASHMODE_DIO=y', 'BT_NIMBLE_ENABLED=y',
                'ESP_CONSOLE_UART_DEFAULT=y' if board['chip'] == 0 else
                'ESP_CONSOLE_USB_SERIAL_JTAG=y'}
    if board['family'] in ('ESP32', 'ESP32-C6'):
        required.add('ESPTOOLPY_FLASHFREQ_40M=y')
    if board['family'] == 'ESP32-S3':
        required.add('SPIRAM_MODE_OCT=y' if board.get('psram_type') == 'opi'
                     else 'SPIRAM_MODE_QUAD=y')
    missing = {'CONFIG_' + flag for flag in required}.difference(config.splitlines())
    if missing:
        raise ValueError(f'Check native sdkconfig, missing {sorted(missing)}')


def verify(build, name, board):
    check_config((build/'sdkconfig').read_text(), board)
    family = board['family']
    prefix = 'riscv32' if board['target'].startswith('riscv32') else 'xtensa'
    symbols = output(prefix+'-esp-elf-nm', build/'lighthouse.elf')
    cache = validate_cache_safe_symbols(symbols, family)
    diagnostics = validate_diagnostics_symbols(symbols, family)
    wrapper = validate_wifi_wrapper(symbols)
    validate_setup_portal(symbols, family, native=True)
    if family == 'ESP32-C6':
        validate_riscv_register_helpers(symbols)
    linked = (build/'lighthouse.map').read_text()
    required = {'lh_api_route', 'lh_api_access', 'lh_api_header', 'lh_network_event',
                'lh_session_lookup', 'lh_api_dispatch', 'lh_radio_sequence',
                'lh_document_parse', 'lh_document_write', 'lh_plan_registry',
                'lh_queue_target', 'lh_matter_command', 'lh_worker_after_write', 'lh_scan_complete', 'lh_upload_event',
                'lh_worker_take', 'lh_worker_read_done', 'lh_read_result', 'lh_write_result'}
    missing = required.difference(line.split()[-1] for line in symbols.splitlines() if line.strip())
    if missing or 'ArduinoJson' in linked or 'ArduinoJson' in (build/'compile_commands.json').read_text():
        raise ValueError(f'Native Rust document or station code missing or shadowed: {sorted(missing)}')
    if 'NimBLE-Arduino' in linked or 'libarduino.a' in linked or 'libbt.a(ble_gap.c.obj)' not in linked:
        raise ValueError('Unexpected BLE host or runtime')
    partitions = (build/'partition_table/partition-table.bin').read_bytes()
    # Existing app, NVS, OTA data and filesystem layout, including the table MD5.
    if hashlib.sha256(partitions).hexdigest() != '1ae446228d79cf83a4b83de41c33d1e01dc21a3557149d7da90fbcbfc303311d':
        raise ValueError('Unexpected partition table')
    image = (build/'lighthouse.bin').read_bytes()
    if f'LH-Bridge {VERSION}'.encode() not in image:
        raise ValueError('Missing firmware version')
    if image[3] >> 4 != (3 if board.get('flash_mib') == 8 else 2):
        raise ValueError('Incorrect flash capacity')
    data = package(image, board['chip'])
    if unpack(data, board['chip']) != image or f'LH-SLOT:{name}:{VERSION}'.encode() not in image:
        raise ValueError('Incorrect OTA payload or slot identity')
    path = build/f'{name}-{VERSION}.lhota'
    path.write_bytes(data)
    print(f'{name} {len(image)} bytes, {0x1e0000-len(image)} free per slot. {path}')

    return dict(cache_safe_libc=cache, allocation_diagnostics=diagnostics, wifi_init_wrapper=wrapper)


def release(build, name, board, checks):
    files = json.loads((build/'flasher_args.json').read_text())['flash_files']
    segments = sorted((int(offset, 0), (build/path).read_bytes()) for offset, path in files.items())
    if len(segments) != 4 or segments[2][1] != b'\xff' * 8192:
        raise ValueError('Invalid initial OTA selection')
    info = dict(version=VERSION, board=name, chip_family=board['family'], engine='rs-matter',
                rs_matter_revision=RS_REV, rust_toolchain='1.97.0.0', esp_idf_revision=IDF_REV,
                nimble='esp-idf', app_bytes=len(segments[-1][1]), app_slot_bytes=APP_LIMIT,
                hardware_validated=False, stations=16, bridge_name='Lighthouse-Bridge',
                device_type='on_off_light', dashboard=True, local_api=True, ota=True, **checks)
    write_package(name, segments, info)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', action='store_true')
    parser.add_argument('--board', required=True, choices=PROFILES)
    parser.add_argument('--build-dir', type=Path)
    args = parser.parse_args()
    board = BOARDS[args.board]
    chip = board['family'].lower().replace('-', '')
    idf = Path(os.environ['IDF_PATH'])
    if output('git', '-C', idf, 'rev-parse', 'HEAD') != IDF_REV:
        raise ValueError('Select the project ESP-IDF revision')
    build = (args.build_dir or ROOT/'.pio'/('idf-'+args.board)).resolve()
    generated = build/'generated'
    generate(generated, args.board, board)
    define = profile_define(board)
    defaults = ROOT/'firmware/idf/sdkconfig.defaults'
    if args.board == 'xiao-s3':
        # The XIAO needs an 8 MiB image header and octal PSRAM.
        s3 = defaults.with_suffix('.defaults.esp32s3').read_text()
        config = defaults.read_text().replace('FLASHSIZE_4MB', 'FLASHSIZE_8MB')
        defaults = generated/'defaults'
        defaults.write_text(config + '\n' + s3.replace('MODE_QUAD', 'MODE_OCT'))
    lib = rust_library(board, build)
    env = dict(os.environ, IDF_COMPONENT_MANAGER='0')
    subprocess.run(['cmake', '-S', ROOT/'firmware/idf', '-B', build, '-G', 'Ninja',
                    f'-DIDF_TARGET={chip}', f'-DPYTHON={sys.executable}',
                    f'-DSDKCONFIG_DEFAULTS={defaults}', f'-DLH_PROFILE_DEFINE={define}',
                    f'-DSDKCONFIG={build}/sdkconfig', f'-DLH_GENERATED={generated}',
                    f'-DLH_RUST_LIB={lib}',
                    f'-DLH_VERSION={VERSION}'], env=env, check=True)
    subprocess.run(['ninja', '-C', build, '-j4'], env=env, check=True)
    checks = verify(build, args.board, board)
    if args.release:
        release(build, args.board, board, checks)


if __name__ == '__main__':
    main()
