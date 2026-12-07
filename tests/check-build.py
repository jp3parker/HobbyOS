#!/usr/bin/env python3
"""Dependency regression tests in a disposable source copy, never production."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from build_support import own_directory, setting

artifacts = own_directory(setting('BUILD_DIR', ROOT / '.build')) / 'dependencies' / uuid.uuid4().hex[:8]
artifacts.mkdir(parents=True)
results = []
print('Dependency artifacts: ' + str(artifacts), flush=True)

def snapshot(root):
    return {str(p.relative_to(root)): p.stat().st_mtime_ns for directory in ('kernel','libc')
            for p in (root / directory).rglob('*.o')}

def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()

try:
    with tempfile.TemporaryDirectory(prefix='hobbyos-build-') as temporary:
        root = Path(temporary) / 'source'
        shutil.copytree(ROOT, root, ignore=shutil.ignore_patterns('.git','.build','.build-config','sysroot','isodir','.agents','.aws','.codex','__pycache__','*.pyc','*.o','*.d','*.a','*.kernel','*.iso','*.tmp'))
        environment = os.environ.copy()
        for name in ('ROOT_DIR','BUILD_DIR','SYSROOT','ISO_DIR','ISO_IMAGE','MAKEFLAGS','MFLAGS','MAKELEVEL','MAKEOVERRIDES','GNUMAKEFLAGS','MAKEFILES'):
            environment.pop(name, None)
        environment['PERF'] = '0' # baseline probes start in production even under a PERF=1 caller
        counter = 0
        def run(label, *arguments):
            global counter
            counter += 1
            with (artifacts / f'{counter:02d}-{label}.log').open('w') as log:
                process = subprocess.Popen([environment.get('MAKE','make'), '-j2', *arguments], cwd=root, env=environment, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
                try:
                    if process.wait(timeout=120): raise RuntimeError('Build failed: ' + label)
                finally:
                    if process.poll() is None:
                        os.killpg(process.pid, signal.SIGKILL); process.wait()
            return snapshot(root)
        def changed(before, after): return sorted(p for p in after if before.get(p) != after[p])
        def note(label, objects):
            results.append({'case':label,'rebuilt_objects':objects})
            print('PASS ' + label + ': ' + (', '.join(objects) if objects else 'no object compilation'), flush=True)
        before = run('clean-build')
        assert (root / 'kernel/myos.kernel').is_file()
        kernel_time = (root / 'kernel/myos.kernel').stat().st_mtime_ns
        after = run('unchanged')
        assert not changed(before,after) and kernel_time == (root / 'kernel/myos.kernel').stat().st_mtime_ns
        note('unchanged build', [])
        run('initial-iso','iso')
        iso_time = (root / 'myos.iso').stat().st_mtime_ns
        run('unchanged-iso','iso')
        assert iso_time == (root / 'myos.iso').stat().st_mtime_ns
        note('unchanged ISO', [])
        source = root / 'kernel/src/kernel.c'; original = source.read_bytes()
        source.write_bytes(original.replace(b'Entering torus demo', b'Entering torus demo dependency probe'))
        before = snapshot(root); after = run('kernel-source')
        assert changed(before,after) == ['kernel/src/kernel.o']
        assert kernel_time != (root / 'kernel/myos.kernel').stat().st_mtime_ns
        run('changed-kernel-iso','iso')
        assert iso_time != (root / 'myos.iso').stat().st_mtime_ns
        note('kernel source and changed-content ISO', changed(before,after))
        source.write_bytes(original); run('restore-kernel')
        source = root / 'libc/stdio/format.c'; original = source.read_bytes()
        source.write_bytes(original.replace(b'(null)', b'(NULL)'))
        before = snapshot(root); kernel_time = (root / 'kernel/myos.kernel').stat().st_mtime_ns
        after = run('libk-source')
        assert changed(before,after) == ['libc/stdio/format.libk.o']
        assert kernel_time != (root / 'kernel/myos.kernel').stat().st_mtime_ns
        assert digest(root/'libc/libk.a') == digest(root/'sysroot/usr/lib/libk.a')
        note('libk source forces archive and kernel relink', changed(before,after))
        source.write_bytes(original); run('restore-libk')
        source = root / 'libc/include/sys/format.h'; original = source.read_bytes()
        expected = sorted(str(p.with_suffix('.o').relative_to(root)) for directory in ('kernel','libc') for p in (root/directory).rglob('*.d') if 'sys/format.h' in p.read_text())
        source.write_bytes(original + b'\n#define HOBBYOS_DEPENDENCY_TEST 1\n')
        before = snapshot(root); after = run('shared-header')
        assert expected and changed(before,after) == expected, (changed(before,after),expected)
        assert source.read_bytes() == (root/'sysroot/usr/include/sys/format.h').read_bytes()
        note('shared header rebuilds every recorded dependent', changed(before,after))
        source.write_bytes(original); run('restore-header')
        source = root / 'kernel/arch/i386/linker.ld'; original = source.read_bytes()
        source.write_bytes(original + b'\n/* dependency probe */\n')
        before = snapshot(root); kernel_time = (root/'kernel/myos.kernel').stat().st_mtime_ns
        after = run('linker-script')
        assert not changed(before,after) and kernel_time != (root/'kernel/myos.kernel').stat().st_mtime_ns
        note('linker script relinks without recompilation', [])
        source.write_bytes(original); run('restore-linker')
        before = snapshot(root); kernel_time = (root/'kernel/myos.kernel').stat().st_mtime_ns
        after = run('link-flags','LDFLAGS=-Wl,--build-id=none')
        assert not changed(before,after) and kernel_time != (root/'kernel/myos.kernel').stat().st_mtime_ns
        note('effective link flags relink without recompilation', [])
        run('restore-link-flags')
        source = root/'kernel/arch/i386/make.config'; original = source.read_bytes()
        source.write_bytes(original + b'\nKERNEL_ARCH_CPPFLAGS += -DHOBBYOS_DEPENDENCY_CONFIG=1\n')
        before = snapshot(root); after = run('architecture-config')
        rebuilt = changed(before,after)
        assert rebuilt and all(p.startswith('kernel/') for p in rebuilt)
        note('architecture configuration invalidates kernel objects', rebuilt)
        source.write_bytes(original); run('restore-config')
        before = snapshot(root); after = run('compile-flags','CFLAGS=-O2 -g -DHOBBYOS_DEPENDENCY_TEST=1')
        assert any(p.startswith('kernel/') for p in changed(before,after)) and any(p.startswith('libc/') for p in changed(before,after))
        note('effective compiler flags invalidate both projects', changed(before,after))
        run('restore-compile-flags')
        new = root/'libc/include/dependency-probe.h'; staged = root/'sysroot/usr/include/dependency-probe.h'
        new.write_text('/* unreferenced staged header */\n'); run('new-header'); assert staged.exists()
        new.unlink(); run('deleted-header'); assert not staged.exists()
        staged = root/'sysroot/usr/include/sys/format.h'; staged.write_text('corrupted stage\n')
        run('repair-header'); assert staged.read_bytes() == (root/'libc/include/sys/format.h').read_bytes()
        (root/'sysroot/usr/lib/libk.a').write_bytes(b'corrupted archive')
        run('repair-library'); assert digest(root/'libc/libk.a') == digest(root/'sysroot/usr/lib/libk.a')
        note('staged additions/deletions and corruption repair', [])
        alternative = ['BUILD_DIR=.build/alternate', 'SYSROOT=.build/alternate/sysroot',
                       'ISO_DIR=.build/alternate/isodir', 'ISO_IMAGE=.build/alternate/test.iso']
        run('relative-outputs', *alternative, 'iso')
        assert (root/'.build/alternate/test.iso').is_file()
        assert digest(root/'libc/libk.a') == digest(root/'.build/alternate/sysroot/usr/lib/libk.a')
        before = snapshot(root); after = run('restore-default-outputs')
        assert changed(before,after), 'Shared objects must not reuse a stale configuration stamp'
        run('relative-output-clean', *alternative, 'clean')
        assert not (root/'.build/alternate').exists() and (root/'sysroot').exists()
        assert not list((root/'scripts').rglob('__pycache__'))
        run('restore-after-clean')
        note('relative outputs, configuration switching, owned cleanup', [])
        before = snapshot(root); after = run('final-unchanged')
        assert not changed(before,after)
        note('restored isolated build is stable', [])
        run('production-before-perf', 'PERF=0', 'iso')
        production_hash = digest(root/'myos.iso')
        before = snapshot(root)
        after = run('perf-enabled', 'PERF=1', 'iso')
        assert changed(before,after)
        assert (root/'myos-perf.iso').is_file() and digest(root/'myos.iso') == production_hash
        def has_profiler():
            return ' perf_initialize' in subprocess.check_output([environment.get('NM','i686-elf-nm'), str(root/'kernel/myos.kernel')], text=True)
        assert has_profiler()
        assert digest(root/'kernel/myos.kernel') == digest(root/'.build/perf/isodir/boot/myos.kernel')
        perf_time = (root/'myos-perf.iso').stat().st_mtime_ns
        before = snapshot(root); after = run('perf-unchanged', 'PERF=1', 'iso')
        assert not changed(before,after) and (root/'myos-perf.iso').stat().st_mtime_ns == perf_time
        config = root/'boot/grub-perf.cfg'; original_config=config.read_bytes()
        kernel_time=(root/'kernel/myos.kernel').stat().st_mtime_ns
        before=snapshot(root); config.write_bytes(original_config+b'\n# ISO dependency probe\n')
        after=run('perf-grub-config','PERF=1','iso')
        assert not changed(before,after) and kernel_time==(root/'kernel/myos.kernel').stat().st_mtime_ns
        assert (root/'myos-perf.iso').stat().st_mtime_ns!=perf_time
        assert config.read_bytes()==(root/'.build/perf/isodir/boot/grub/grub.cfg').read_bytes()
        config.write_bytes(original_config);run('restore-perf-grub-config','PERF=1','iso')
        perf_hash = digest(root/'myos-perf.iso')
        before = snapshot(root); after = run('perf-disabled', 'PERF=0', 'iso')
        assert changed(before,after) and not has_profiler()
        normal_symbols=subprocess.check_output([environment.get('NM','i686-elf-nm'),str(root/'kernel/myos.kernel')],text=True)
        assert ' present_copy' in normal_symbols
        assert ' present_arch_rep32' not in normal_symbols and ' present_parse' not in normal_symbols
        assert ' perf_clock_read' not in normal_symbols
        # Font is now an explicitly shared production terminal subsystem.
        assert ' font_draw_text' in normal_symbols and ' fbterm_initialize' in normal_symbols
        assert (root/'isodir/boot/grub/grub.cfg').read_bytes()==(root/'boot/grub.cfg').read_bytes()
        assert digest(root/'myos-perf.iso') == perf_hash
        assert digest(root/'kernel/myos.kernel') == digest(root/'sysroot/boot/myos.kernel')
        before = snapshot(root); after = run('production-unchanged-after-perf', 'PERF=0', 'iso')
        assert not changed(before,after)
        note('PERF switching, distinct ISOs, no stale profiling symbols, stable unchanged builds', [])

    (artifacts/'result.json').write_text(json.dumps({'passed':True,'cases':results,'temporary_source_removed':not root.exists()},indent=2)+'\n')
except (AssertionError, OSError, RuntimeError, subprocess.SubprocessError, KeyboardInterrupt) as error:
    (artifacts/'result.json').write_text(json.dumps({'passed':False,'error':repr(error),'cases':results},indent=2)+'\n')
    raise SystemExit('Dependency tests failed: '+repr(error)+'; logs: '+str(artifacts))
