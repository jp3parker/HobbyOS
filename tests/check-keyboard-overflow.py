#!/usr/bin/env python3
"""Real IRQ overflow in an isolated build whose consumer is temporarily delayed."""
import json,os,re,shlex,shutil,signal,struct,subprocess,sys,tempfile,time,uuid
from pathlib import Path
from smoke import QMP,shutdown
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from build_support import own_directory,setting

def main():
    artifacts=own_directory(setting('BUILD_DIR',ROOT/'.build'))/'keyboard-overflow'/uuid.uuid4().hex[:8];artifacts.mkdir(parents=True)
    print('Keyboard overflow artifacts: '+str(artifacts),flush=True)
    result={'passed':False};process=None;qmp=None;builder=None
    try:
        with tempfile.TemporaryDirectory(prefix='hobbyos-keyboard-') as temporary:
            root=Path(temporary)/'source'
            shutil.copytree(ROOT,root,ignore=shutil.ignore_patterns('.git','.build','.build-config','sysroot','isodir','.agents','.aws','.codex','__pycache__','*.pyc','*.o','*.d','*.a','*.kernel','*.iso','*.tmp'))
            source=root/'kernel/src/keyboard_demo.c';original=source.read_text()
            marker='    for(;;) {\n        struct keyboard_event event;'
            assert original.count(marker)==1
            source.write_text('#include <kernel/timer.h>\n'+original.replace(marker,'    timer_wait(300); /* ISOLATED TEST: IRQs run, consumer delayed. */\n'+marker))
            env=os.environ.copy()
            for name in ('ROOT_DIR','BUILD_DIR','SYSROOT','ISO_DIR','ISO_IMAGE','MAKEFLAGS','MFLAGS','MAKELEVEL','MAKEOVERRIDES','GNUMAKEFLAGS','MAKEFILES'):env.pop(name,None)
            env['PERF']='0'
            with (artifacts/'build.log').open('w') as log:
                builder=subprocess.Popen([env.get('MAKE','make'),'-j2','iso'],cwd=root,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
                try:assert builder.wait(timeout=120)==0,'Isolated build failed'
                finally:shutdown(builder)
            dump=subprocess.check_output([env.get('NM','i686-elf-nm'),str(root/'kernel/myos.kernel')],text=True)
            symbols={p[2]:int(p[0],16) for l in dump.splitlines() if len(p:=l.split())==3}
            serial=artifacts/'serial.log';cpu=artifacts/'cpu.log'
            command=shlex.split(env.get('QEMU','qemu-system-i386'))+['-cdrom',str(root/'myos.iso'),'-display','none','-serial','file:'+str(serial),'-qmp','stdio','-monitor','none','-no-reboot','-no-shutdown','-d','int,cpu_reset','-D',str(cpu)]
            result['command']=command
            with (artifacts/'qmp.log').open('w') as log,(artifacts/'stderr.log').open('w') as errors:
                process=subprocess.Popen(command,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=errors,text=True,start_new_session=True)
                qmp=QMP(process,log);deadline=time.monotonic()+25
                qmp.receive(deadline,True);qmp.command('qmp_capabilities',deadline);time.sleep(2)
                for _ in range(2):qmp.hmp('sendkey down',deadline);time.sleep(.12)
                qmp.hmp('sendkey ret',deadline)
                while 'Keyboard demo ready:' not in (serial.read_text() if serial.exists() else ''):
                    assert time.monotonic()<deadline and process.poll() is None;time.sleep(.02)
                trace_start=cpu.stat().st_size
                def inject(key,down):
                    qmp.command('input-send-event',deadline,events=[{'type':'key','data':{'down':down,'key':{'type':'qcode','data':key}}}])
                for _ in range(100):
                    inject('a',True);inject('a',False);time.sleep(.01)
                inject('shift',True);inject('shift',False);time.sleep(.08)
                def memory(name,length,offset=0):
                    response=qmp.hmp(f'xp /{length}bx {symbols[name]+offset:#x}',deadline)
                    data=[]
                    for line in response.splitlines():
                        if ':' in line:data.extend(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b',line.split(':',1)[1]))
                    assert len(data)==length
                    return bytes(data)
                def word(name):return struct.unpack('<I',memory(name,4))[0]
                qmp.command('stop',deadline)
                held={name:word(name) for name in ['queue_head','queue_tail','dropped','keyboard_demo_consumed','timer_tick_count']}
                assert held['queue_head']-held['queue_tail']==64 and held['dropped']>0 and held['keyboard_demo_consumed']==0,held
                qmp.command('cont',deadline);time.sleep(3)
                inject('b',True);inject('b',False);time.sleep(.3)
                qmp.command('stop',deadline)
                after={name:word(name) for name in held}
                assert after['queue_head']==after['queue_tail'] and after['keyboard_demo_consumed']==66,after
                slot=(after['keyboard_demo_consumed']-2)&63
                event=list(struct.unpack('<HHBBBBI',memory('keyboard_demo_recent',12,slot*12)))
                assert event[0]==0x30 and event[1]==0 and event[2]==ord('b') and event[3]==1 and event[-1]>66,event
                assert after['timer_tick_count']>held['timer_tick_count']
                qmp.command('screendump',deadline,filename=str(artifacts/'overflow.ppm'))
                tail=cpu.read_bytes()[trace_start:].decode(errors='replace')
                assert 'check_exception' not in tail and 'CPU Reset' not in tail and 'Triple fault' not in tail
                assert '[PANIC]' not in serial.read_text()
                result.update(held=held,after=after,resumed_event=event,passed=True)
                qmp.command('quit',deadline);process.wait(timeout=3)
        result['temporary_source_removed']=not root.exists()
        print('KEYBOARD OVERFLOW PASS: real IRQs filled 64 slots; dropped newest, modifier releases preserved decoder state, consumer recovered and echoed b.',flush=True)
    except (Exception,KeyboardInterrupt) as error:
        result['error']=repr(error);print('KEYBOARD OVERFLOW FAIL: '+repr(error),file=sys.stderr)
    finally:
        shutdown(builder);shutdown(process)
        if qmp:qmp.thread.join(timeout=1)
        if process:
            result['process_cleaned']=process.poll() is not None
            for stream in [process.stdin,process.stdout]:
                if stream:stream.close()
        (artifacts/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    return 0 if result['passed'] else 1
if __name__=='__main__':
    def interrupted(signum,frame):raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM,interrupted)
    raise SystemExit(main())
