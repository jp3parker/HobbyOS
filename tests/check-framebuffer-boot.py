#!/usr/bin/env python3
"""Malformed Multiboot framebuffer boot tests in a disposable source copy."""
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import uuid
from smoke import QMP, shutdown

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from build_support import own_directory, setting

CASES = [
    ('high-address', 'fb->framebuffer_addr |= UINT64_C(0x100000000);', 'address is zero or above IA-32'),
    ('crossing-span', 'fb->framebuffer_addr = UINT64_C(0xFFF00000);', 'span crosses IA-32'),
    ('missing-mask', 'fb->framebuffer_red_mask_size = 0;', 'invalid color field'),
    ('overlap', 'fb->framebuffer_red_field_position = fb->framebuffer_green_field_position;', 'overlapping RGB'),
    ('resolution', 'fb->framebuffer_width = 800; fb->framebuffer_height = 600;', 'unsupported resolution'),
    ('text-type', 'fb->framebuffer_type = 2;', 'type is not direct RGB'),
    ('absent-info', 'fb->flags &= ~MULTIBOOT_INFO_FLAG_FRAMEBUFFER;', 'No Multiboot framebuffer information')
]

def main():
    artifacts = own_directory(setting('BUILD_DIR', ROOT / '.build')) / 'framebuffer-boot' / uuid.uuid4().hex[:8]
    artifacts.mkdir(parents=True)
    print('Framebuffer boot artifacts: ' + str(artifacts), flush=True)
    results = []
    try:
        with tempfile.TemporaryDirectory(prefix='hobbyos-framebuffer-') as temporary:
            root = Path(temporary) / 'source'
            shutil.copytree(ROOT, root, ignore=shutil.ignore_patterns('.git','.build','.build-config','sysroot','isodir','.agents','.aws','.codex','__pycache__','*.pyc','*.o','*.d','*.a','*.kernel','*.iso','*.tmp'))
            env = os.environ.copy()
            for name in ('ROOT_DIR','BUILD_DIR','SYSROOT','ISO_DIR','ISO_IMAGE','MAKEFLAGS','MFLAGS','MAKELEVEL','MAKEOVERRIDES','GNUMAKEFLAGS','MAKEFILES'):
                env.pop(name, None)
            env['PERF'] = '0' # malformed-handoff probes always use the production configuration
            def build(label, goal):
                with (artifacts / (label + '-build.log')).open('w') as log:
                    process = subprocess.Popen([env.get('MAKE','make'), '-j2', goal], cwd=root, env=env,
                                               stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
                    try:
                        if process.wait(timeout=120): raise RuntimeError('Build failed: ' + label)
                    finally: shutdown(process)
            def snapshot():
                return {str(p.relative_to(root)): p.stat().st_mtime_ns for d in ('kernel','libc') for p in (root/d).rglob('*.o')}
            def changed(before, after): return sorted(p for p in after if before.get(p) != after[p])
            build('baseline', 'iso')
            before = snapshot()
            source = root/'kernel/src/display.c'; original = source.read_bytes()
            source.write_bytes(original + b'\n/* incremental framebuffer source probe */\n')
            build('source-dependency', 'all')
            assert changed(before,snapshot()) == ['kernel/src/display.o']
            source.write_bytes(original); build('restore-source', 'all')
            header = root/'kernel/include/kernel/display.h'; original_header = header.read_bytes()
            expected = sorted(str(p.with_suffix('.o').relative_to(root)) for d in ('kernel','libc') for p in (root/d).rglob('*.d') if 'kernel/display.h' in p.read_text())
            before = snapshot(); header.write_bytes(original_header + b'\n#define FRAMEBUFFER_DEPENDENCY_TEST 1\n')
            build('header-dependency', 'all')
            assert expected and changed(before,snapshot()) == expected
            header.write_bytes(original_header); build('restore-header', 'all')
            results.append({'case':'incremental-dependencies','passed':True,'source_objects':['kernel/src/display.o'],'header_objects':expected})
            print('PASS framebuffer source/header incremental dependencies', flush=True)

            source = root/'kernel/src/kernel.c'; normal = source.read_bytes()
            marker = b'    kernel_arch_initialize(multiboot_magic, multiboot_info);'
            assert normal.count(marker) == 1
            for label, injection, expected_reason in CASES:
                code = ('    struct multiboot_info* fb = (struct multiboot_info*)multiboot_info;\n    ' + injection + '\n').encode()
                source.write_bytes(normal.replace(marker, code + marker))
                build(label, 'iso')
                symbols = {}
                for line in subprocess.check_output([env.get('NM','i686-elf-nm'), str(root/'kernel/myos.kernel')], text=True, timeout=10).splitlines():
                    parts = line.split()
                    if len(parts) == 3: symbols[parts[2]] = int(parts[0],16)
                serial = artifacts/(label+'-serial.log'); cpu = artifacts/(label+'-cpu.log')
                process = None; qmp = None
                with (artifacts/(label+'-stderr.log')).open('w') as errors, (artifacts/(label+'-qmp.log')).open('w') as log:
                    try:
                        process = subprocess.Popen(shlex.split(env.get('QEMU','qemu-system-i386')) + ['-cdrom',str(root/'myos.iso'),'-display','none',
                            '-serial','file:'+str(serial),'-monitor','none','-qmp','stdio','-no-reboot','-no-shutdown','-d','int,cpu_reset','-D',str(cpu)],
                            stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=errors,text=True,start_new_session=True)
                        deadline = time.monotonic()+20
                        qmp = QMP(process,log); qmp.receive(deadline,greeting=True); qmp.command('qmp_capabilities',deadline)
                        while not serial.exists() or '[PANIC] No usable framebuffer' not in serial.read_text():
                            if time.monotonic() >= deadline or process.poll() is not None: raise RuntimeError('No controlled framebuffer rejection: '+label)
                            time.sleep(.05)
                        def sample():
                            registers = qmp.hmp('info registers',deadline)
                            values = {}
                            for symbol, kind in [('display_ready','b'),('device_memory','w'),('terminal_buffer','w'),('timer_tick_count','w')]:
                                response = qmp.hmp(f'xp /1{kind}x {symbols[symbol]:#x}',deadline)
                                values[symbol] = int(re.search(r':\s*0x([0-9a-f]+)',response)[1],16)
                            values.update(eip=re.search(r'EIP=([0-9a-f]+)',registers)[1],halted='HLT=1' in registers,
                                          if_enabled=bool(int(re.search(r'EFL=([0-9a-f]+)',registers)[1],16)&512))
                            return values
                        first = sample()
                        while not first['halted']:
                            if time.monotonic() >= deadline: raise RuntimeError('Panic did not halt: '+label)
                            time.sleep(.02); first = sample()
                        time.sleep(.2); second = sample()
                        assert first == second and first['halted'] and not first['if_enabled']
                        assert all(first[name] == 0 for name in ('display_ready','device_memory','terminal_buffer','timer_tick_count'))
                        text = serial.read_text()
                        assert expected_reason in text and 'Framebuffer bound' not in text
                        assert 'Maskable interrupts enabled' not in text and 'Entering torus demo' not in text
                        if label == 'high-address': assert re.search(r'address=0x00000001[0-9a-f]{8}', text)
                        if label == 'text-type': assert 'Framebuffer RGB fields:' not in text
                        trace = cpu.read_text()
                        assert 'check_exception' not in trace and 'Triple fault' not in trace and trace.count('CPU Reset') == 2
                        results.append({'case':label,'passed':True,'reason':expected_reason,'state':first})
                        qmp.command('quit',deadline); process.wait(timeout=2)
                        print('PASS '+label+': rejected, no framebuffer/VGA pointer, IF=0, controlled halt',flush=True)
                    finally:
                        if process is not None:
                            shutdown(process)
                            if qmp: qmp.thread.join(timeout=1)
                            for stream in (process.stdin,process.stdout):
                                if stream: stream.close()
            source.write_bytes(normal)
            build('restored-production', 'iso')
            assert source.read_bytes() == normal and header.read_bytes() == original_header
        (artifacts/'result.json').write_text(json.dumps({'passed':True,'cases':results,'temporary_source_removed':not root.exists()},indent=2)+'\n')
    except (Exception, KeyboardInterrupt) as error:
        (artifacts/'result.json').write_text(json.dumps({'passed':False,'error':repr(error),'cases':results},indent=2)+'\n')
        raise SystemExit('Framebuffer boot verification failed: '+repr(error)+'; see '+str(artifacts))
    return 0

if __name__ == '__main__':
    def interrupted(signum, frame): raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM, interrupted)
    raise SystemExit(main())
