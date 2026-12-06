#!/usr/bin/env python3
import os
import sys
import shlex
from pathlib import Path
import subprocess
from build_support import ROOT, digest, own_directory, setting, tool_identity, write_json

try:
    own_directory(setting('BUILD_DIR', ROOT / '.build'))
    state = {name: os.environ.get(name, '') for name in sys.argv[2:]}
    state['helper'] = digest(__file__)
    for name in list(state):
        if name.endswith('_FILES'):
            state[name] = {path: digest(path) for path in shlex.split(state[name])}
    for name in ('CC', 'AR', 'OBJDUMP'):
        if name in state: state[name] = tool_identity(state[name])
    if 'KERNEL_LDFLAGS' in state:
        command = shlex.split(os.environ['CC']) + shlex.split(os.environ['KERNEL_CFLAGS']) + shlex.split(os.environ['KERNEL_LDFLAGS'])
        state['compiler_runtime'] = {}
        for name in ('crtbegin.o', 'crtend.o', 'libgcc.a'):
            path = Path(subprocess.check_output(command + ['-print-file-name=' + name], text=True, timeout=10).strip())
            state['compiler_runtime'][name] = {'path': str(path.resolve()), 'sha256': digest(path)}
    write_json(sys.argv[1], state)
except (ValueError, OSError) as error:
    raise SystemExit(str(error))
