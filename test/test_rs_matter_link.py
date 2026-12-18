import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from rs_matter_link import (
    CACHE_OFF_SYMBOLS, validate_cache_safe_symbols, validate_diagnostics_symbols,
    validate_setup_portal, validate_wifi_wrapper,
)


class CacheOffLinkTests(unittest.TestCase):
    def listing(self, address=0x400914AC, kind='T'):
        return '\n'.join(f'{address:08x} {kind} {name}' for name in CACHE_OFF_SYMBOLS)

    def test_sdk_iram_and_rom_definitions(self):
        for address, kind in [(0x400914AC, 'T'), (0x4000C3C0, 'A')]:
            self.assertEqual(len(validate_cache_safe_symbols(self.listing(address, kind))), 5)

    def test_published_boot_crash_address_is_rejected(self):
        with self.assertRaisesRegex(ValueError, 'Unsafe cache-off symbol: memmove'):
            validate_cache_safe_symbols(self.listing().replace('400914ac T memmove', '401649c0 W memmove'))

    def test_flash_strong_and_iram_weak_are_rejected(self):
        for address, kind in [(0x401649C0, 'T'), (0x400914AC, 'W'), (0x3FFB0000, 'D')]:
            with self.assertRaisesRegex(ValueError, 'Unsafe cache-off symbol'):
                validate_cache_safe_symbols(self.listing(address, kind))

    def test_missing_or_duplicate_definitions_fail_closed(self):
        with self.assertRaisesRegex(ValueError, 'Missing cache-off symbol: memmove'):
            validate_cache_safe_symbols('\n'.join(line for line in self.listing().splitlines() if not line.endswith(' memmove')))
        with self.assertRaisesRegex(ValueError, 'Duplicate cache-off symbol: memmove'):
            validate_cache_safe_symbols(self.listing() + '\n400914ac T memmove')


class AllocationDiagnosticLinkTests(unittest.TestCase):
    def listing(self):
        return "\n".join([
            "40081338 T _ZN13rsDiagnosticsL16allocationFailedEjmPKc$lto_priv$0",
            "3ffc07c0 d _ZN13rsDiagnosticsL13failureFormatE",
            "3ffc5288 b _ZN13rsDiagnosticsL8failuresE$lto_priv$0",
            "3ffc5bc0 b _ZN13rsDiagnosticsL12lastReportMsE",
        ])

    def test_final_iram_hook_and_dram_data(self):
        self.assertEqual(len(validate_diagnostics_symbols(self.listing())), 4)

    def test_c3_failure_counters_require_internal_ram(self):
        listing = self.listing().replace('40081338', '403802de').replace('3ffc', '3fca')
        listing += '\n3fca2f60 b _ZN13rsDiagnosticsL11failuresDmaE'
        with self.assertRaisesRegex(ValueError, 'Missing allocation diagnostic symbol: failures_2312'):
            validate_diagnostics_symbols(listing, 'ESP32-C3')
        listing += '\n3fca2f5c b _ZN13rsDiagnosticsL12failures2312E'
        self.assertEqual(len(validate_diagnostics_symbols(listing, 'ESP32-C3')), 6)
        with self.assertRaisesRegex(ValueError, 'Unsafe allocation diagnostic symbol: failures_dma'):
            validate_diagnostics_symbols(listing.replace('3fca2f60', '3c102f60'), 'ESP32-C3')

    def test_lto_inline_section_loss_and_missing_hook_are_rejected(self):
        with self.assertRaisesRegex(ValueError, 'Unsafe allocation diagnostic symbol: allocation_failed_hook'):
            validate_diagnostics_symbols(self.listing().replace('40081338', '400db348'))
        with self.assertRaisesRegex(ValueError, 'Missing allocation diagnostic symbol: allocation_failed_hook'):
            validate_diagnostics_symbols('\n'.join(self.listing().splitlines()[1:]))

    def test_flash_data_and_duplicates_are_rejected(self):
        with self.assertRaisesRegex(ValueError, 'Unsafe allocation diagnostic symbol: format'):
            validate_diagnostics_symbols(self.listing().replace('3ffc07c0', '3f401234'))
        with self.assertRaisesRegex(ValueError, 'Duplicate allocation diagnostic symbol: format'):
            validate_diagnostics_symbols(self.listing() + '\n' + self.listing().splitlines()[1])


class WifiWrapperLinkTests(unittest.TestCase):
    def test_linked_wrapper(self):
        self.assertEqual(validate_wifi_wrapper('400e1000 T __wrap_esp_wifi_init\n'), '0x400e1000')

    def test_missing_weak_or_duplicate_wrapper_is_rejected(self):
        for listing in ['', '400e1000 W __wrap_esp_wifi_init\n', '400e1000 T __wrap_esp_wifi_init\n400e1000 T __wrap_esp_wifi_init\n']:
            with self.assertRaisesRegex(ValueError, 'linked Wi-Fi init wrapper'):
                validate_wifi_wrapper(listing)


class SetupPortalLinkTests(unittest.TestCase):
    setup = "42000000 T lh_wifi_form\n42000001 T lh_wifi_step\n42000002 T lh_http_request\n42000003 T lh_wifi_scan\n42000004 T lh_wifi_page\n42000005 T lh_wifi_redirect\n42000006 T lh_wifi_origin\n42000007 T lh_wifi_radio\n42000008 T lh_portal_dns\n42000009 T lh_http_route\n"

    def test_native_dispatcher_is_required(self):
        symbols = self.setup + "4203bede T esp_ota_write\n"
        native = symbols.replace("lh_http_route", "lh_api_route")
        validate_setup_portal(native, "ESP32-C3", native=True)
        with self.assertRaisesRegex(ValueError, "lh_api_route"):
            validate_setup_portal(symbols, "ESP32-C3", native=True)
        with self.assertRaisesRegex(ValueError, "lh_http_route"):
            validate_setup_portal(native, "ESP32-C3")

    def test_keeps_idf_ota_and_wifi_setup(self):
        for family in ("ESP32", "ESP32-S3", "ESP32-C3", "ESP32-C6"):
            validate_setup_portal(self.setup + "4203bede T esp_ota_write\n", family)
            with self.assertRaisesRegex(ValueError, "still linked"):
                validate_setup_portal(self.setup + "400e0e54 t _ZN11UpdateClass12_writeBufferEv$constprop$0\n", family)

    def test_rejects_legacy_uploader_or_missing_setup_or_ota(self):
        ota = '4203bede T esp_ota_write\n'
        with self.assertRaisesRegex(ValueError, 'still linked'):
            validate_setup_portal(self.setup + ota + '420177f4 t _ZN11WiFiManager14handleUpdatingEv', 'ESP32-C3')
        with self.assertRaisesRegex(ValueError, 'Missing setup handler'):
            validate_setup_portal(ota, 'ESP32-C3')
        with self.assertRaisesRegex(ValueError, 'still linked'):
            validate_setup_portal(self.setup + ota + '420177f4 t _ZN9DNSServer5startEv', 'ESP32-C3')
        for symbol in ('lh_portal_dns', 'lh_wifi_radio', 'lh_http_route', 'lh_wifi_origin'):
            with self.assertRaisesRegex(ValueError, 'Missing setup handler ' + symbol):
                validate_setup_portal(self.setup.replace(symbol, 'absent') + ota, 'ESP32-C3')
        with self.assertRaisesRegex(ValueError, 'Missing regular firmware OTA writer'):
            validate_setup_portal(self.setup, 'ESP32-C3')
