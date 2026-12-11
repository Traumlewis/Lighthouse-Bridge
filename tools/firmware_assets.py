"""Validation and dashboard packing shared by the rs-matter build and WebFlasher."""
import gzip
import hashlib
from html import escape
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
APP_LIMIT = 0x1e0000
LOGO_SOURCE = 'site/lhb-logo.svg'
PORTAL_ASSETS = (
    ('WIFI_PORTAL_CSS_GZIP', 'src/wifi_portal.css'),
    ('WIFI_PORTAL_JS_GZIP', 'src/wifi_portal.js'),
)


def validate_segments(segments, chip_id=0, boot_offset=0x1000, flash_mib=4):
    expected = [boot_offset, 0x8000, 0xe000, 0x10000]
    if [offset for offset, _ in segments] != expected:
        raise ValueError('Unexpected firmware segment offsets')
    for index, (offset, data) in enumerate(segments):
        end = offset + (len(data) + 4095) // 4096 * 4096
        limit = expected[index + 1] if index < 3 else offset + APP_LIMIT
        if not data or end > limit or (offset < 0xe000 and end > 0x9000):
            raise ValueError('Segment exceeds its slot or erases NVS')
    for index in (0, 3):
        data = segments[index][1]
        if len(data) < 24 or data[0] != 0xe9 or struct.unpack_from('<H', data, 12)[0] != chip_id:
            raise ValueError('Firmware image does not match the board chip')
        if data[3] >> 4 != flash_mib.bit_length() - 1:
            raise ValueError('Firmware image does not match the board flash size')
    table = segments[1][1]
    entries = {}
    for offset in range(0, len(table) - 31, 32):
        if table[offset:offset + 2] != b'\xaaP':
            break
        _, kind, subtype, address, size, label, flags = struct.unpack_from('<HBBII16sI', table, offset)
        entries[label.rstrip(b'\0').decode()] = (kind, subtype, address, size, flags)
    if entries != {
        'nvs': (1, 2, 0x9000, 0x5000, 0), 'otadata': (1, 0, 0xe000, 0x2000, 0),
        'app0': (0, 16, 0x10000, APP_LIMIT, 0), 'app1': (0, 17, 0x1f0000, APP_LIMIT, 0),
        'spiffs': (1, 130, 0x3d0000, 0x30000, 0),
    }:
        raise ValueError('Firmware must keep the existing complete partition layout')


def manifest_filename(board_id):
    return 'manifest.json' if board_id == 'esp32' else f'rs-matter-{board_id}-manifest.json'


def dashboard_html(version, board_label, board_id=None):
    logo = (ROOT / LOGO_SOURCE).read_text().strip()
    html = (ROOT / 'src/dashboard.html').read_text()
    package_dir = 'firmware/rs-matter/' if board_id else ''
    if board_id and board_id != 'esp32':
        package_dir += f'{board_id}/'
    return (html.replace('@FIRMWARE_VERSION@', version)
                .replace('@BOARD_LABEL@', escape(board_label))
                .replace('@UPDATE_MANIFEST@', manifest_filename(board_id) if board_id else '')
                .replace('@UPDATE_PACKAGE_DIR@', package_dir)
                .replace('@BACKUP_HIDDEN@', '' if board_id else 'hidden')
                .replace('@LHB_LOGO@', logo))


def gzip_asset(data):
    from zopfli.gzip import compress

    compressed = compress(data, numiterations=15)
    if gzip.decompress(compressed) != data:
        raise ValueError('Compressed asset round-trip failed')
    return compressed


def flash_bytes(symbol, content):
    return (f'const unsigned char {symbol}[] PROGMEM = {{'
            + ','.join(str(byte) for byte in content) + '};\n')


def render_portal_assets():
    return '#pragma once\n' + ''.join(
        flash_bytes(symbol, gzip_asset((ROOT / path).read_bytes()))
        for symbol, path in PORTAL_ASSETS
    )


def render_dashboard(version, board_label, board_id, html_path):
    html = dashboard_html(version, board_label, board_id)
    html_path.write_text(html)
    compressed = gzip_asset(html.encode())
    etag = hashlib.sha256(compressed).hexdigest()
    return (
        '#pragma once\n' + flash_bytes('WEB_UI_GZIP', compressed)
        + f'const char WEB_UI_ETAG[] = "\\"{etag}\\"";\n'
        + 'constexpr char kLhbLogoSvg[] = R"LHLOGO('
        + (ROOT / LOGO_SOURCE).read_text().strip()
        + ')LHLOGO";\n'
    )
