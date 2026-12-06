#!/usr/bin/env python3
import shutil
import json
from build_support import ROOT, MARKER, setting

image = setting('ISO_IMAGE', ROOT / 'myos.iso')
manifest = setting('BUILD_DIR', ROOT / '.build') / 'iso.json'
try:
    state = json.loads(manifest.read_text()) if manifest.exists() else {}
except (ValueError, OSError):
    state = {}  # A corrupt cache must not prevent cleaning default outputs.
if (image.exists() or image.with_name(image.name + '.tmp').exists()) and image != ROOT / 'myos.iso' and state.get('inputs', {}).get('image') != str(image):
    raise SystemExit('Refusing cleanup of unowned image ' + str(image))
directories = []
for name, default in [('SYSROOT', 'sysroot'), ('ISO_DIR', 'isodir'), ('BUILD_DIR', '.build')]:
    directory = setting(name, ROOT / default)
    if directory.exists():
        if directory == ROOT or directory in ROOT.parents:
            raise SystemExit('Refusing cleanup of ' + str(directory))
        if directory != ROOT / default and not (directory / MARKER).is_file():
            raise SystemExit('Refusing cleanup of unowned directory ' + str(directory))
        directories.append(directory)
for directory in directories:
    if directory.exists(): shutil.rmtree(directory)
image.unlink(missing_ok=True)
image.with_name(image.name + '.tmp').unlink(missing_ok=True)
for parent in (ROOT / 'scripts', ROOT / 'tests'):
    for cache in list(parent.rglob('__pycache__')):
        shutil.rmtree(cache)
