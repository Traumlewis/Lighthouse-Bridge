"""Regression checks for the isolated ESP-IDF profiles."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from build_native_idf import BOARDS, PROFILES, check_config, profile_define


class NativeProfileTests(unittest.TestCase):
    def test_variant_policies(self):
        self.assertEqual(len(PROFILES), 14)
        expected = {
            'esp32-key': 'ARDUINO_WUXX_ESP32_KEY',
            'xiao-c3': 'ARDUINO_XIAO_ESP32C3',
            'xiao-s3': 'ARDUINO_XIAO_ESP32S3',
            'xiao-c6': 'ARDUINO_XIAO_ESP32C6',
            'c3-zero': 'ARDUINO_WAVESHARE_ESP32C3_ZERO',
            's3-zero': 'ARDUINO_WAVESHARE_ESP32S3_ZERO',
            'c6-zero': 'ARDUINO_WAVESHARE_ESP32C6_ZERO',
        }
        for name in PROFILES:
            self.assertEqual(profile_define(BOARDS[name]), expected.get(name, ''), name)

    def test_stale_sdkconfig(self):
        common = ('CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y\n'
                  'CONFIG_BT_NIMBLE_ENABLED=y\n'
                  'CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1\n'
                  'CONFIG_ESPTOOLPY_FLASHMODE_DIO=y\n'
                  'CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y\n')
        check_config(common, BOARDS['c3-supermini'])
        with self.assertRaisesRegex(ValueError, 'ROLLBACK'):
            check_config(common.split('\n', 1)[1], BOARDS['c3-supermini'])
        with self.assertRaisesRegex(ValueError, 'UART'):
            check_config(common, BOARDS['esp32-key'])
        with self.assertRaisesRegex(ValueError, '40M'):
            check_config(common, BOARDS['c6-supermini'])
        quad = common + 'CONFIG_SPIRAM_MODE_QUAD=y'
        octal = common + 'CONFIG_SPIRAM_MODE_OCT=y'
        check_config(quad, BOARDS['s3-zero'])
        check_config(octal, BOARDS['xiao-s3'])
        with self.assertRaisesRegex(ValueError, 'OCT'):
            check_config(quad, BOARDS['xiao-s3'])
        with self.assertRaisesRegex(ValueError, 'QUAD'):
            check_config(octal, BOARDS['s3-supermini'])
