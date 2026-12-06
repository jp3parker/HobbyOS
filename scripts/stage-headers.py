#!/usr/bin/env python3
import json
from build_support import ROOT, copy_if_changed, own_directory, setting, write_json
import os

build = own_directory(setting('BUILD_DIR', ROOT / '.build'))
sysroot = own_directory(setting('SYSROOT', ROOT / 'sysroot'))
destination = sysroot / os.environ.get('INCLUDEDIR', '/usr/include').lstrip('/')
manifest = build / 'headers.json'
try:
    previous = json.loads(manifest.read_text()) if manifest.exists() else {}
except (ValueError, OSError):
    previous = {}
current = {}
for project in ('libc', 'kernel'):
    directory = ROOT / project / 'include'
    for source in sorted(directory.rglob('*')):
        if source.is_file():
            relative = str(source.relative_to(directory))
            if relative in current:
                raise SystemExit('Duplicate staged header: ' + relative)
            current[relative] = str(source)
            copy_if_changed(source, destination / relative)
if previous.get('destination') == str(destination):
    for relative in previous.get('files', []):
        if relative not in current:
            target = (destination / relative).resolve()
            if destination.resolve() not in target.parents:
                raise SystemExit('Invalid header manifest path: ' + relative)
            target.unlink(missing_ok=True)
write_json(manifest, {'destination': str(destination), 'files': sorted(current)})
