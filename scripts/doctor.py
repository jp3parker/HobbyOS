#!/usr/bin/env python3
"""Read-only tool checks, plus disposable host sanitizer compilation/execution."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
from build_support import tool_identity

profile = sys.argv[1] if len(sys.argv) > 1 else 'all'
if profile not in ('build', 'iso', 'run', 'debug', 'test', 'smoke', 'all'):
    raise SystemExit('Profiles: build iso run debug test smoke all')
host = os.environ.get('HOST', 'i686-elf')
tools = [('GNU Make', os.environ.get('MAKE', 'make'))]
if profile in ('build', 'smoke', 'all'):
    tools += [(name, os.environ.get(name, host + '-' + suffix)) for name, suffix in
              [('CC','gcc'), ('AR','ar'), ('AS','as'), ('LD','ld'), ('OBJDUMP','objdump'), ('NM','nm'), ('READELF','readelf')]]
    tools += [('GRUB_FILE', os.environ.get('GRUB_FILE', 'grub-file'))]
if profile in ('iso', 'smoke', 'all'):
    tools += [('GRUB_MKRESCUE', os.environ.get('GRUB_MKRESCUE', 'grub-mkrescue')), ('xorriso', 'xorriso')]
if profile in ('run', 'debug', 'smoke', 'all'):
    tools += [('QEMU', os.environ.get('QEMU', 'qemu-system-i386'))]
if profile in ('debug', 'all'): tools += [('GDB', os.environ.get('GDB', 'gdb'))]
if profile in ('test', 'all'): tools += [('HOST_CC', os.environ.get('HOST_CC', 'cc'))]
errors = []
for name, command in tools:
    try:
        if name == 'GRUB_FILE':
            # grub-file has --help but no --version on GRUB 2.12.
            subprocess.check_output(shlex.split(command) + ['--help'], stderr=subprocess.STDOUT, timeout=10)
            print('OK GRUB_FILE: ' + command + ' (--help supported)')
            continue
        identity = tool_identity(command)
        if name == 'GNU Make' and 'GNU Make' not in identity['version']:
            raise ValueError('GNU Make required; use gmake on hosts with a different make')
        print(f"OK {name}: {identity['version']}")
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        errors.append(f'{name}: {error}')
print('OK Python: ' + sys.version.split()[0])
if profile in ('build', 'smoke', 'all'):
    try:
        cc = shlex.split(os.environ.get('CC', host + '-gcc'))
        target = subprocess.check_output(cc + ['-dumpmachine'], text=True, timeout=10).strip()
        if target != host: raise ValueError(f'CC targets {target}, expected {host}; select the cross-compiler')
        for name in ('crtbegin.o', 'crtend.o', 'libgcc.a'):
            path = subprocess.check_output(cc + ['-print-file-name=' + name], text=True, timeout=10).strip()
            if not Path(path).is_file(): raise ValueError(f'Cross runtime object unavailable: {name}')
        print('OK cross target and CRT/libgcc: ' + target)
    except (ValueError, OSError, subprocess.SubprocessError) as error: errors.append(str(error))
if profile in ('iso', 'smoke', 'all'):
    candidates = [Path(os.environ['GRUB_PLATFORM_DIR'])] if os.environ.get('GRUB_PLATFORM_DIR') else [Path('/usr/lib/grub/i386-pc'), Path('/usr/local/lib/grub/i386-pc'), Path('/opt/homebrew/lib/grub/i386-pc')]
    module_dir = next((p for p in candidates if all((p/f).is_file() for f in ('modinfo.sh','cdboot.img','multiboot.mod'))), None)
    if module_dir: print('OK BIOS GRUB platform modules: ' + str(module_dir))
    else: errors.append('GRUB i386-pc modules missing; install grub-pc-bin on Mint or set GRUB_PLATFORM_DIR to a matching module directory')
if profile in ('test', 'all'):
    try:
        with tempfile.TemporaryDirectory(prefix='hobbyos-doctor-') as temp:
            binary = str(Path(temp) / 'sanitizers')
            result = subprocess.run(shlex.split(os.environ.get('HOST_CC', 'cc')) + ['-fsanitize=address,undefined','-x','c','-','-o',binary], input='int main(void) { return 0; }', text=True, capture_output=True, timeout=20)
            if result.returncode: raise ValueError(result.stderr.strip())
            env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
            result = subprocess.run([binary], env=env, capture_output=True, text=True, timeout=10)
            if result.returncode: raise ValueError(result.stderr.strip())
        print('OK host AddressSanitizer/UndefinedBehaviorSanitizer compile and execution')
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        errors.append('Host sanitizer support: ' + str(error) + '; use a host compiler with ASan/UBSan runtimes')
if errors:
    for error in errors: print('ERROR ' + error, file=sys.stderr)
    print('No tools were installed or changed. See README.md prerequisites.', file=sys.stderr)
    raise SystemExit(1)
print('Tool checks passed (' + profile + ').')
