#!/usr/bin/env python3
"""Real QEMU PS/2 IRQ1, queue, foreground echo and atomic idle verification."""
import hashlib,json,os,re,shlex,signal,struct,subprocess,sys,time,uuid
from pathlib import Path
from smoke import QMP,shutdown,pixels,EXPECTED
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from build_support import own_directory,setting

def main():
    build=own_directory(setting('BUILD_DIR',ROOT/'.build'))
    artifacts=build/'keyboard'/uuid.uuid4().hex[:8];artifacts.mkdir(parents=True)
    print('Keyboard artifacts: '+str(artifacts),flush=True)
    result={'passed':False};process=None;qmp=None
    serial=artifacts/'serial.log';cpu=artifacts/'cpu.log'
    def text():return serial.read_text(errors='replace') if serial.exists() else ''
    try:
        image=setting('ISO_IMAGE',ROOT/'myos.iso');kernel=ROOT/'kernel/myos.kernel'
        manifest=json.loads((build/'iso.json').read_text())
        assert manifest['sha256']==hashlib.sha256(image.read_bytes()).hexdigest()
        assert manifest['inputs']['kernel']==hashlib.sha256(kernel.read_bytes()).hexdigest()
        dump=subprocess.check_output([os.environ.get('NM','i686-elf-nm'),str(kernel)],text=True)
        symbols={p[2]:int(p[0],16) for l in dump.splitlines() if len(p:=l.split())==3}
        command=shlex.split(os.environ.get('QEMU','qemu-system-i386'))+['-cdrom',str(image),'-display','none','-serial','file:'+str(serial),'-monitor','none','-qmp','stdio','-no-reboot','-no-shutdown','-d','int,cpu_reset','-D',str(cpu)]
        result['command']=command
        with (artifacts/'qmp.log').open('w') as log,(artifacts/'stderr.log').open('w') as errors:
            process=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=errors,text=True,start_new_session=True)
            qmp=QMP(process,log);deadline=time.monotonic()+45
            qmp.receive(deadline,True);qmp.command('qmp_capabilities',deadline)
            def wait_for(condition):
                while not condition():
                    if process.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Keyboard boot/input timeout')
                    if '[PANIC]' in text():raise RuntimeError('Kernel panic')
                    time.sleep(.03)
            time.sleep(2)
            for _ in range(5 if os.environ.get('PERF')=='1' else 2):qmp.hmp('sendkey down',deadline);time.sleep(.12)
            qmp.hmp('sendkey ret',deadline)
            wait_for(lambda:'Keyboard demo ready:' in text())
            expected=list(EXPECTED[:-1]);expected.insert(expected.index('Framebuffer discovered:'),'Keyboard READY: set=1 translation=0 IRQ1=enabled')
            expected+=['Entering keyboard demo (no shell)','Keyboard demo ready:']
            cursor=0
            for message in expected:
                offset=text().find(message,cursor);assert offset>=0,message;cursor=offset+len(message)
            trace_start=cpu.stat().st_size
            def memory(symbol,length,offset=0):
                response=qmp.hmp(f'xp /{length}bx {symbols[symbol]+offset:#x}',deadline)
                data=[]
                for line in response.splitlines():
                    if ':' in line:data.extend(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b',line.split(':',1)[1]))
                assert len(data)==length,(symbol,response)
                return bytes(data)
            def word(name):return struct.unpack('<I',memory(name,4))[0]
            def snapshot(name):
                qmp.command('stop',deadline)
                sample={'ticks':word('timer_tick_count'),'consumed':word('keyboard_demo_consumed'),'echoed':word('keyboard_demo_echoed'),
                    'head':word('queue_head'),'tail':word('queue_tail'),'dropped':word('dropped'),
                    'controller':list(struct.unpack('<7I2B2x',memory('controller',32))),
                    'registers':qmp.hmp('info registers',deadline),'pic':qmp.hmp('info pic',deadline)}
                sample['events']=[list(struct.unpack('<HHBBBBI',memory('keyboard_demo_recent',12,i*12))) for i in range(min(sample['consumed'],64))]
                sample['cells']=memory('cells',85*7*12).hex()
                qmp.command('screendump',deadline,filename=str(artifacts/(name+'.ppm')))
                qmp.command('cont',deadline);return sample
            first=snapshot('idle')
            # HMP sendkey emits make and break through the emulated PS/2 hardware.
            def key(name):qmp.hmp('sendkey '+name+' 30',deadline);time.sleep(.10)
            for name in ['a','shift-a','caps_lock','a','shift-a','caps_lock','1','shift-1','x','backspace','ret','b',
                         'up','down','left','right','home','end','delete','ctrl-c','alt-d','ctrl_r','alt_r','esc','tab']:
                key(name)
            time.sleep(.3);second=snapshot('typed')
            assert second['controller'][0]==1 # READY
            assert second['controller'][1]>first['controller'][1] # actual IRQ1 delivery
            assert second['consumed']>40 and second['head']==second['tail'] and second['dropped']==0
            events=second['events']
            # Physical A identity stays constant across case translation; release has no character.
            a_events=[e for e in events if e[0]==0x1e and e[3]]
            assert [e[2] for e in a_events]==list(b'aAAa'),a_events
            assert any(e[0]==0x11d for e in events) and any(e[0]==0x138 for e in events)
            for code in [0x147,0x148,0x14b,0x14d,0x14f,0x150,0x153]:
                assert any(e[0]==code and e[3] for e in events),hex(code)
            cells=bytes.fromhex(second['cells'])
            def line(y):return ''.join(chr(cells[(y*85+x)*12+8]) for x in range(85))
            assert line(4).startswith('aAAa1! ') and line(5).startswith('b'),(line(4),line(5))
            assert 'c' not in line(5) and 'd' not in line(5) # Ctrl/Alt do not echo ordinary text.
            before=second['consumed'];time.sleep(.25);idle=snapshot('idle-after')
            assert idle['ticks']>second['ticks'] and idle['consumed']==before
            for _ in range(5):
                if 'HLT=1' in idle['registers']:break
                time.sleep(.03);idle=snapshot('idle-after')
            assert 'HLT=1' in idle['registers']
            assert int(re.search(r'EFL=([0-9a-fA-F]+)',idle['registers'])[1],16)&512
            key('z');time.sleep(.2);awake=snapshot('awake')
            assert awake['consumed']>before and awake['echoed']>idle['echoed']
            assert not any(v for v in awake['controller'][3:7]) # no auxiliary/invalid/response/budget errors
            # Every completed IRQ1 has been acknowledged: master ISR bit 1 clear.
            master=re.search(r'pic0:.*?isr=([0-9a-fA-F]+)',awake['pic']);assert master and not(int(master[1],16)&2),awake['pic']
            qmp.command('stop',deadline)
            tail=cpu.read_bytes()[trace_start:].decode(errors='replace')
            assert 'check_exception' not in tail and 'CPU Reset' not in tail and 'Triple fault' not in tail
            result.update(samples=[first,second,idle,awake],passed=True)
            qmp.command('quit',deadline);process.wait(timeout=3)
            print(f"KEYBOARD PASS: real IRQ1 {first['controller'][1]}->{awake['controller'][1]}, consumed={awake['consumed']}, echo={awake['echoed']}, PIT {first['ticks']}->{awake['ticks']}; translation, E0, backspace/newline, idle/wakeup and EOI verified.",flush=True)
    except (Exception,KeyboardInterrupt) as error:
        result['error']=repr(error);print('KEYBOARD FAIL: '+repr(error),file=sys.stderr,flush=True)
    finally:
        shutdown(process)
        if process:
            if qmp:qmp.thread.join(timeout=1)
            result.update(process_cleaned=process.poll() is not None,qemu_returncode=process.returncode)
            for stream in [process.stdin,process.stdout]:
                if stream:stream.close()
        (artifacts/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    return 0 if result['passed'] else 1
if __name__=='__main__':
    def interrupted(signum,frame):raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM,interrupted)
    raise SystemExit(main())
