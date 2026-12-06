#!/usr/bin/env python3
import json
import os
import platform
import shlex
import sys
from build_support import ROOT, setting

if sys.argv[1:2] == ['--build']:
    environment = os.environ.copy()
    environment['QEMU_EXTRA_ARGS_JSON'] = json.dumps(sys.argv[2:])
    make = os.environ.get('MAKE', 'make')
    os.chdir(ROOT)
    os.execvpe(make, [make, 'run'], environment)

extra = shlex.split(os.environ.get('QEMU_ARGS', '')) + json.loads(os.environ.get('QEMU_EXTRA_ARGS_JSON', '[]'))
command = shlex.split(os.environ.get('QEMU', 'qemu-system-i386'))
command += ['-cdrom', str(setting('ISO_IMAGE', ROOT / 'myos.iso'))]
display = os.environ.get('QEMU_DISPLAY', '')
if not display and platform.system() == 'Darwin': display = 'cocoa,zoom-to-fit=on'
if display: command += ['-display', display]
if '-serial' not in extra: command += ['-serial', 'stdio']
if '-monitor' not in extra: command += ['-monitor', 'none']
if '--debug' in sys.argv[1:]:
    command += ['-S', '-gdb', 'tcp:' + os.environ.get('QEMU_GDB', '127.0.0.1:1234')]
command += extra
print('Launching: ' + shlex.join(command), flush=True)
try: os.execvp(command[0], command)
except OSError as error: raise SystemExit('QEMU launch failed: ' + str(error) + '; run make doctor')
