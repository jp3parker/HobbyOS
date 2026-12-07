#!/usr/bin/env python3
import json
import os
import shlex
import subprocess
from build_support import ROOT, copy_if_changed, digest, own_directory, setting, tool_identity, write_json

def main():
    build = own_directory(setting('BUILD_DIR', ROOT / '.build'))
    directory = own_directory(setting('ISO_DIR', ROOT / 'isodir'))
    image = setting('ISO_IMAGE', ROOT / 'myos.iso')
    if image.exists() and not image.is_file():
        raise ValueError('ISO output must be a regular file: ' + str(image))
    kernel = setting('SYSROOT', ROOT / 'sysroot') / os.environ.get('BOOTDIR', '/boot').lstrip('/') / 'myos.kernel'
    copy_if_changed(kernel, directory / 'boot/myos.kernel')
    configuration = ROOT / ('boot/grub-perf.cfg' if os.environ.get('PERF') == '1' else 'boot/grub.cfg')
    copy_if_changed(configuration, directory / 'boot/grub/grub.cfg')
    command = os.environ.get('GRUB_MKRESCUE', 'grub-mkrescue')
    state = {'kernel': digest(kernel), 'config': digest(configuration), 'config_path': str(configuration),
             'generator': digest(__file__), 'tool': tool_identity(command),
             'xorriso': tool_identity('xorriso'), 'flags': os.environ.get('GRUB_FLAGS', ''),
             'epoch': os.environ.get('SOURCE_DATE_EPOCH'), 'directory': str(directory), 'image': str(image)}
    state['platform'] = os.environ.get('GRUB_PLATFORM_DIR', '')
    manifest = build / 'iso.json'
    try:
        previous = json.loads(manifest.read_text()) if manifest.exists() else {}
    except (ValueError, OSError):
        previous = {}  # Rebuild an invalid cache instead of trusting stale output.
    if previous.get('inputs') == state and image.exists() and previous.get('sha256') == digest(image):
        print('ISO unchanged: ' + str(image))
        return
    image.parent.mkdir(parents=True, exist_ok=True)
    temporary = image.with_name(image.name + '.tmp')
    try:
        platform = ['--directory=' + os.environ['GRUB_PLATFORM_DIR']] if os.environ.get('GRUB_PLATFORM_DIR') else []
        subprocess.run(shlex.split(command) + platform + shlex.split(state['flags']) + ['-o', str(temporary), str(directory)], check=True)
        os.replace(temporary, image)
    finally:
        temporary.unlink(missing_ok=True)
    write_json(manifest, {'inputs': state, 'sha256': digest(image)})
    print('ISO generated: ' + str(image))

if __name__ == '__main__':
    try: main()
    except (ValueError, OSError, subprocess.SubprocessError) as error: raise SystemExit('ISO failed: ' + str(error))
