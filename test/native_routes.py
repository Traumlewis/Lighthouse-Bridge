"""Replay the actual dashboard and portal registrations with fake sockets."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
for portal, files in [
    (True, ['firmware/rs_setup.h']),
    (False, ['src/main.cpp', 'firmware/rs_remote.h', 'firmware/rs_backup.h',
             'firmware/rs_slot.h', 'firmware/rs_maintenance.h']),
]:
    print('void register' + ('Portal' if portal else 'Dashboard') + '(MatterWebServer& listener) {')
    total = 0
    for filename in files:
        code = (root / filename).read_text()
        routes = re.findall(r'server\.on\(("[^"]+"|path),\s*(HTTP_GET|HTTP_POST),', code)
        assert len(routes) == code.count('server.on(')
        for key, method in routes:
            paths = [key] if key != 'path' else re.findall(r'"/api/[^"]+"', re.search(
                r'const char\* path = info .*?;', code).group())
            for path in paths:
                total += 1
                if not portal and (path, method) in {
                    ('"/api/login"', 'HTTP_POST'), ('"/api/ota"', 'HTTP_POST'),
                    ('"/api/status"', 'HTTP_GET')
                }:
                    continue
                print(f'  listener.on({path},{method},[]{{ stub(); }});')
    print(f'  assert(lh_api_count({str(portal).lower()})=={total});')
    print('}')
