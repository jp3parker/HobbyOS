#!/usr/bin/env python3
"""Bounded production QEMU boot test. Uses only the Python standard library."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import queue
import re
import shlex
import signal
import subprocess
import sys
import threading
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from build_support import own_directory, setting

EXPECTED = ['Kernel entry: magic=0x2badb002', 'Multiboot handoff validated', 'GDT loaded',
            'IDT loaded; PIC remapped to 0x20/0x28 masks=0xfc/0xff',
            'PIT programmed for approximately 100 Hz', 'Framebuffer discovered:',
            'Framebuffer metadata: type=1', 'Framebuffer RGB fields:' ,
            'Framebuffer bound', 'Maskable interrupts enabled', 'Entering torus demo']

class Failure(Exception): pass

def shutdown(process):
    if process is None: return
    if process.poll() is None:
        try: os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError: pass
        try: process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            try: os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError: pass
            process.wait(timeout=2)

class QMP:
    def __init__(self, process, log):
        self.process, self.log = process, log
        self.messages = queue.Queue()
        self.thread = threading.Thread(target=self.read, daemon=True)
        self.thread.start()

    def read(self):
        for line in self.process.stdout:
            try:
                self.log.write(line); self.log.flush()
            except ValueError:
                pass  # Main thread may have closed the log during failure cleanup.
            try: self.messages.put(json.loads(line))
            except ValueError: self.messages.put({'error': {'desc': 'Non-JSON QMP output: ' + line}})
        self.messages.put({'error': {'desc': 'QEMU exited or closed its QMP stream'}})

    def receive(self, deadline, greeting=False):
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0: raise Failure('Timeout waiting for QMP')
            try: message = self.messages.get(timeout=remaining)
            except queue.Empty: raise Failure('Timeout waiting for QMP')
            if 'error' in message: raise Failure(str(message['error']))
            if 'event' in message: continue
            if greeting and 'QMP' in message: return message
            if 'return' in message: return message['return']

    def command(self, name, deadline, **arguments):
        if self.process.poll() is not None: raise Failure('Premature QEMU termination')
        try:
            self.process.stdin.write(json.dumps({'execute': name, 'arguments': arguments}) + '\n')
            self.process.stdin.flush()
        except (BrokenPipeError, OSError) as error: raise Failure('QMP write failed: ' + str(error))
        return self.receive(deadline)

    def hmp(self, text, deadline):
        return self.command('human-monitor-command', deadline, **{'command-line': text})

def pixels(path):
    data = path.read_bytes()
    match = re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', data)
    if not match: raise Failure('Unexpected QEMU screenshot format')
    image = data[match.end():]
    width, height = int(match[1]), int(match[2])
    if len(image) != width * height * 3: raise Failure('Truncated QEMU screenshot')
    return image, width, height

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--no-build', action='store_true', help='use already-current outputs (Make uses this after its iso prerequisite)')
    parser.add_argument('--timeout', type=float, default=float(os.environ.get('SMOKE_TIMEOUT', '20')))
    parser.add_argument('--sample-delay', type=float, default=2)
    parser.add_argument('--boot-entry',type=int,choices=range(5),default=int(os.environ['SMOKE_BOOT_ENTRY']) if 'SMOKE_BOOT_ENTRY' in os.environ else None,help='select instrumented GRUB entry with QMP keys after two seconds')
    parser.add_argument('--terminal',action='store_true',help='test output-only terminal instead of the torus')
    parser.add_argument('--ready', help='additional serial marker required before graphical snapshots')
    parser.add_argument('--expect', help='additional required serial text; also useful as a negative control')
    args = parser.parse_args()
    expected=list(EXPECTED)
    if args.terminal:
        expected[-1:] = ['Entering terminal demo (output only)','Terminal initialized: cells=85x48','Terminal demo ready:']
    if os.environ.get('PERF','0')!='1':
        expected.insert(expected.index('Framebuffer bound'),'PRESENT requested=U32 active=U32 reason=SELECTED')
    if args.timeout <= 0 or args.sample_delay <= 0: parser.error('timeouts/delays must be positive')
    build = own_directory(setting('BUILD_DIR', ROOT / '.build'))
    artifacts = build / 'smoke' / (time.strftime('%Y%m%d-%H%M%S') + '-' + uuid.uuid4().hex[:8])
    artifacts.mkdir(parents=True)
    print('Smoke artifacts: ' + str(artifacts), flush=True)
    process = None; qmp = None; build_process = None
    result = {'passed': False, 'artifacts': str(artifacts)}
    serial = artifacts / 'serial.log'; cpu = artifacts / 'cpu.log'
    def text(): return serial.read_text(errors='replace') if serial.exists() else ''
    def validate_running(deadline):
        if time.monotonic() >= deadline: raise Failure('Smoke boot/execution timeout')
        if process.poll() is not None: raise Failure('Premature QEMU exit: ' + str(process.returncode))
        if '[PANIC]' in text() or 'Triple fault' in (cpu.read_text(errors='replace') if cpu.exists() else ''):
            raise Failure('Kernel panic or triple fault')
    try:
        if not args.no_build:
            with (artifacts / 'build.log').open('w') as log:
                build_process = subprocess.Popen([os.environ.get('MAKE', 'make'), 'iso'], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
                try: code = build_process.wait(timeout=180)
                except subprocess.TimeoutExpired: raise Failure('ISO build exceeded 180 seconds')
                if code: raise Failure('ISO build failed; see build.log')
        image = setting('ISO_IMAGE', ROOT / 'myos.iso')
        kernel = ROOT / 'kernel/myos.kernel'
        # Match symbols to the exact ELF staged in this ISO, never a stale build.
        staged = setting('ISO_DIR', ROOT / 'isodir') / 'boot/myos.kernel'
        if hashlib.sha256(kernel.read_bytes()).digest() != hashlib.sha256(staged.read_bytes()).digest():
            raise Failure('ISO staging kernel differs from symbol image; run make iso')
        state = json.loads((build / 'iso.json').read_text())
        if state['sha256'] != hashlib.sha256(image.read_bytes()).hexdigest() or state['inputs']['kernel'] != hashlib.sha256(kernel.read_bytes()).hexdigest():
            raise Failure('ISO manifest does not match current kernel/image; run make iso')
        symbol_dump = subprocess.check_output([os.environ.get('NM', 'i686-elf-nm'), str(kernel)], text=True, timeout=10)
        symbols = {parts[2]: int(parts[0],16) for line in symbol_dump.splitlines() if len(parts := line.split()) == 3}
        command = shlex.split(os.environ.get('QEMU', 'qemu-system-i386')) + [
            '-cdrom', str(image), '-display', 'none', '-serial', 'file:' + str(serial),
            '-monitor', 'none', '-qmp', 'stdio', '-no-reboot', '-no-shutdown',
            '-d', 'int,cpu_reset', '-D', str(cpu)]
        result['command'] = command
        with (artifacts / 'stderr.log').open('w') as errors, (artifacts / 'qmp.log').open('w') as qmp_log:
            process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errors, text=True, start_new_session=True)
            result['qemu_pid'] = process.pid
            deadline = time.monotonic() + args.timeout
            qmp = QMP(process, qmp_log)
            qmp.receive(deadline, greeting=True)
            qmp.command('qmp_capabilities', deadline)
            if args.boot_entry is not None:
                target=time.monotonic()+2
                while time.monotonic()<target:
                    validate_running(deadline);time.sleep(.05)
                for _ in range(args.boot_entry):
                    qmp.hmp('sendkey down',deadline);time.sleep(.15)
                qmp.hmp('sendkey ret',deadline)

            while not all(message in text() for message in expected) or (args.ready and args.ready not in text()):
                validate_running(deadline); time.sleep(.05)
            lines = text(); cursor = 0
            for message in expected:
                position = lines.find(message, cursor)
                if position < 0: raise Failure('Boot messages out of order: ' + message)
                cursor = position + len(message)
            trace_start = cpu.stat().st_size
            def snapshot(number):
                validate_running(deadline)
                qmp.command('stop', deadline)
                registers = qmp.hmp('info registers', deadline)
                def memory(name, count):
                    response = qmp.hmp(f'xp /1{count}x {symbols[name]:#x}', deadline)
                    match = re.search(r':\s*0x([0-9a-f]+)', response)
                    if not match: raise Failure('Cannot read guest symbol ' + name)
                    return int(match[1],16)
                sample = {'ticks': memory('timer_tick_count','w'), 'framebuffer_ready': memory('display_ready','b'), 'active_presentation':memory('active_mode','w'), 'registers': registers}
                if os.environ.get('PERF','0')!='1' and sample['active_presentation']!=2: raise Failure('Production framebuffer did not retain U32')
                if sample['framebuffer_ready'] != 1: raise Failure('Framebuffer not bound')
                if 'HLT=1' in registers and not (int(re.search(r'EFL=([0-9a-f]+)',registers)[1],16) & 512):
                    raise Failure('Guest halted with interrupts disabled')
                path = artifacts / f'frame-{number}.ppm'
                qmp.command('screendump', deadline, filename=str(path))
                qmp.command('cont', deadline)
                image, width, height = pixels(path)
                sample.update(width=width,height=height,sha256=hashlib.sha256(image).hexdigest())
                return sample, image
            first, image1 = snapshot(1)
            while not any(image1):
                validate_running(deadline); time.sleep(.1)
                first, image1 = snapshot(1)
            target = time.monotonic() + args.sample_delay
            while time.monotonic() < target:
                validate_running(deadline); time.sleep(.05)
            second, image2 = snapshot(2)
            result.update(samples=[first, second], changed_bytes=sum(a != b for a,b in zip(image1,image2)))
            if second['ticks'] == first['ticks']: raise Failure('PIT ticks did not advance')
            if first['sha256'] == second['sha256'] or not any(image2): raise Failure('Displayed image did not continue changing')
            if args.expect and args.expect not in text(): raise Failure('Missing additional serial expectation: ' + args.expect)
            qmp.command('stop', deadline)
            validate_running(deadline)
            tail = cpu.read_bytes()[trace_start:].decode(errors='replace')
            if 'CPU Reset' in tail or 'check_exception' in tail: raise Failure('Unexpected reset or CPU exception after boot')
            qmp.command('quit', deadline)
            process.wait(timeout=2)
            qmp.thread.join(timeout=1)
        result['passed'] = True
        print(f"SMOKE PASS: ordered boot; PIT {first['ticks']} -> {second['ticks']}; framebuffer changed ({result['changed_bytes']} bytes).", flush=True)
    except (Failure, OSError, ValueError, KeyError, subprocess.SubprocessError, KeyboardInterrupt) as error:
        result['error'] = str(error) or 'Interrupted'
        print('SMOKE FAIL: ' + result['error'], file=sys.stderr, flush=True)
    finally:
        shutdown(build_process)
        if process is not None:
            if process.poll() is None and qmp is not None:
                try: qmp.command('quit', time.monotonic()+1); process.wait(timeout=1)
                except (Failure, OSError, subprocess.SubprocessError): pass
            shutdown(process)
            if qmp is not None: qmp.thread.join(timeout=1)
            for stream in (process.stdin, process.stdout):
                if stream: stream.close()
            result.update(qemu_returncode=process.returncode, process_cleaned=process.poll() is not None)
        (artifacts / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    return 0 if result['passed'] else 1

if __name__ == '__main__':
    def interrupted(signum, frame):
        raise KeyboardInterrupt('Interrupted by signal ' + str(signum))
    signal.signal(signal.SIGTERM, interrupted)
    raise SystemExit(main())
