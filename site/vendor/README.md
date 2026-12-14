# ESP Web Tools

Unmodified browser modules from `esp-web-tools@10.4.0/dist/web/`.
Source: https://github.com/esphome/esp-web-tools
Package: https://unpkg.com/esp-web-tools@10.4.0/dist/web/

`UPSTREAM.json` contains published SHA-256 integrity values for all 26 JavaScript
modules. `tools/build_pages.py` verifies them before deployment. All lazy-loaded
modules are included. Pages assembly adds exports for the existing chip
detector to the deployed install-dialog module after verifying the upstream
files. The detector uses the loader's connect operation without installing a
stub or writing flash.

Modules are served from the same GitHub Pages origin, without a runtime CDN.
License: Apache-2.0; see LICENSE-esp-web-tools. Embedded dependencies and their
notices belong to the upstream project. Do not translate or modify those
upstream module/license files.
