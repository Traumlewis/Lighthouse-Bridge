"""Reject classic-ESP32 builds whose cache-off libc calls resolve into flash."""
import re

CACHE_OFF_SYMBOLS = ('memcpy', 'memmove', 'memset', 'memcmp', 'strlen')


def validate_cache_safe_symbols(nm_output, family='ESP32'):
    """Check final definitions, not input archives or estimated linker sizes.

    ESP-IDF's strong ROM/IRAM implementations must win over Rust's weak
    compiler_builtins. Keep the SDK implementation (including its PSRAM
    workaround); do not replace it with hard-coded ROM addresses.
    """
    symbols = {}
    for line in nm_output.splitlines():
        match = re.fullmatch(r'\s*([0-9a-fA-F]+)\s+(\S)\s+(\S+)\s*', line)
        if match and match[3] in CACHE_OFF_SYMBOLS:
            if match[3] in symbols:
                raise ValueError(f'Duplicate cache-off symbol: {match[3]}')
            symbols[match[3]] = (int(match[1], 16), match[2])
    for name in CACHE_OFF_SYMBOLS:
        if name not in symbols:
            raise ValueError(f'Missing cache-off symbol: {name}')
        address, kind = symbols[name]
        # Classic ESP32 executable mask ROM or internal instruction RAM only.
        safe_address = (0x40000000 <= address < 0x40070000 or
                        0x40080000 <= address < 0x400A0000)
        if family=='ESP32-C3': safe_address=0x40000000<=address<0x40080000 or 0x4037C000<=address<0x403E0000
        elif family=='ESP32-S3': safe_address=0x40000000<=address<0x40060000 or 0x40370000<=address<0x403E0000
        elif family=='ESP32-C6': safe_address=0x40000000<=address<0x40050000 or 0x40800000<=address<0x40880000
        elif family!='ESP32': raise ValueError('Unknown chip family')
        if kind not in ('T', 'A') or not safe_address:
            raise ValueError(f'Unsafe cache-off symbol: {name} at {address:#x} ({kind})')
    return {name: f'{symbols[name][0]:#010x}' for name in CACHE_OFF_SYMBOLS}


def validate_diagnostics_symbols(nm_output, family='ESP32'):
    """Keep the heap failure hook and its data usable with the flash cache off.

    GCC LTO can discard an inline function's IRAM section attribute. Check
    the final definitions, including the local-symbol suffixes it generates.
    """
    prefixes = {
        'allocation_failed_hook': r'_ZN13rsDiagnosticsL?16allocationFailedE',
        'format': r'_ZN13rsDiagnosticsL13failureFormatE',
        'failures': r'_ZN13rsDiagnosticsL8failuresE',
        'last_report_ms': r'_ZN13rsDiagnosticsL12lastReportMsE',
    }
    if family == 'ESP32-C3':
        prefixes.update({
            'failures_dma': r'_ZN13rsDiagnosticsL11failuresDmaE',
            'failures_2312': r'_ZN13rsDiagnosticsL12failures2312E',
        })
    found = {}
    for line in nm_output.splitlines():
        match = re.fullmatch(r'\s*([0-9a-fA-F]+)\s+(\S)\s+(\S+)\s*', line)
        if not match:
            continue
        for key, prefix in prefixes.items():
            if re.match(prefix, match[3]):
                if key in found:
                    raise ValueError(f'Duplicate allocation diagnostic symbol: {key}')
                address, kind = int(match[1], 16), match[2]
                safe = (0x40080000 <= address < 0x400A0000 and kind in ('t', 'T')
                        if key == 'allocation_failed_hook' else
                        0x3FF80000 <= address < 0x40000000 and kind in ('b', 'B', 'd', 'D', 'r', 'R'))
                if family in ('ESP32-C3','ESP32-S3'):
                    safe=(0x40370000<=address<0x403E0000 and kind in ('t','T') if key=='allocation_failed_hook' else 0x3FC80000<=address<0x3FD00000 and kind in ('b','B','d','D','r','R'))
                elif family == 'ESP32-C6':
                    expected_kinds = ('t', 'T') if key == 'allocation_failed_hook' else ('b', 'B', 'd', 'D', 'r', 'R')
                    safe = 0x40800000 <= address < 0x40880000 and kind in expected_kinds
                elif family!='ESP32': raise ValueError('Unknown chip family')
                if not safe:
                    raise ValueError(f'Unsafe allocation diagnostic symbol: {key} at {address:#x}')
                found[key] = f'{address:#010x}'
    for key in prefixes:
        if key not in found:
            raise ValueError(f'Missing allocation diagnostic symbol: {key}')
    return found


def validate_wifi_wrapper(nm_output):
    matches = re.findall(r'^([0-9a-fA-F]+)\s+([Tt])\s+__wrap_esp_wifi_init$', nm_output, re.MULTILINE)
    if len(matches) != 1:
        raise ValueError('Missing or duplicate linked Wi-Fi init wrapper')
    return f'{int(matches[0][0], 16):#010x}'


def validate_setup_portal(nm_output, family, *, native=False):
    """Check the final firmware rather than trusting the library selected by Arduino."""
    if re.search(r'\b_ZN(?:11WiFiManager|9WebServer|9DNSServer)', nm_output):
        raise ValueError('Legacy setup server still linked')
    for symbol in ('lh_wifi_form','lh_wifi_step','lh_wifi_scan','lh_wifi_page','lh_wifi_redirect','lh_wifi_origin','lh_wifi_radio','lh_portal_dns','lh_api_route' if native else 'lh_http_route','lh_http_request'):
        if not re.search(rf'\b[tT] {symbol}$', nm_output, re.MULTILINE):
            raise ValueError(f'Missing setup handler {symbol}')
    if "_ZN11UpdateClass12_writeBufferEv" in nm_output:
        raise ValueError("Arduino Update writer is still linked")
    writer = "esp_ota_write"
    if not re.search(rf'\b[tT] {writer}(?:\$[^\s]+|\.[^\s]+)?$', nm_output, re.MULTILINE):
        raise ValueError('Missing regular firmware OTA writer')


def validate_riscv_register_helpers(nm_output):
    helpers = re.findall(r'^([0-9a-fA-F]+) [tT] (__riscv_(?:save|restore)_\d+)$', nm_output, re.M)
    if len(helpers) != 26 or any(not 0x40800000 <= int(address, 16) < 0x40880000 for address, _ in helpers):
        raise ValueError('C6 register save/restore helpers must all reside in IRAM')
