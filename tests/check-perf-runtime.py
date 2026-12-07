#!/usr/bin/env python3
"""Extended instrumented smoke and consistency checks; current PERF=1 ISO required."""
import json
import os
from pathlib import Path
import re
import signal
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from build_support import setting
sys.path.insert(0,str(ROOT/'tests'))
from smoke import main as smoke_main, pixels

def main():
    if os.environ.get('PERF')!='1':
        raise SystemExit('Use make PERF=1 perf-smoke (builds the matching ISO).')
    base=setting('BUILD_DIR',ROOT/'.build/perf')/'smoke'
    before=set(base.iterdir()) if base.exists() else set()
    arguments=sys.argv
    try:
        sys.argv=['smoke.py','--no-build','--sample-delay','12','--timeout','35','--ready','PERF snapshot complete','--expect','PERF window frames=']
        if smoke_main(): raise RuntimeError('Instrumented smoke failed')
    finally: sys.argv=arguments
    candidates=set(base.iterdir())-before
    if len(candidates)!=1: raise RuntimeError('Cannot identify smoke artifacts; concurrent runs unsupported')
    artifacts=candidates.pop()
    result=json.loads((artifacts/'result.json').read_text())
    report={'passed':False,'smoke':str(artifacts)}
    try:
        text=(artifacts/'serial.log').read_text()
        expected=os.environ.get('PRESENT_EXPECT','U8')
        assert f'PRESENT requested={expected} active={expected} reason=SELECTED' in text
        assert text.count('PERF snapshot complete')>=5
        text=text.rsplit('PERF snapshot complete',1)[0] # discard a possibly interrupted final report
        hz=re.search(r'PERF clock calibrated=1 hz=(\d+)',text)
        assert hz and 1000000<=int(hz[1])<=100000000000,'TSC calibration missing/out of bounds'
        windows=re.findall(r'PERF window frames=(\d+) elapsed-us=(\d+) fps=([\d.]+) avg-frame-us=(\d+)',text)
        assert len(windows)>=5,'Too few reporting windows'
        for n,elapsed,fps,avg in windows:
            n,elapsed=int(n),int(elapsed)
            assert n>0 and elapsed>0
            assert abs(float(fps)-n*1000000/elapsed)<0.011
            assert int(avg)==elapsed//n
        regions={}
        for name,n,avg,minimum,maximum,total,dropped in re.findall(
            r'PERF region=(\S+) n=(\d+) avg-us=(\d+) min-us=(\d+) max-us=(\d+) total-us=(\d+) dropped=(\d+)',text):
            n,avg,minimum,maximum,total,dropped=map(int,(n,avg,minimum,maximum,total,dropped))
            assert not dropped
            if not n:
                assert not (avg or minimum or maximum or total), 'Nonzero statistics without samples'
                continue # first snapshot precedes the first completed REPORT sample
            assert minimum<=avg<=maximum and avg==total//n
            regions[name]={'n':n,'average_us':avg,'min_us':minimum,'max_us':maximum,'total_us':total}
        stages=['CLEAR','TRANSFORM','RASTER-SCALE-FORMAT','PRESENT','WAIT','OVERLAY']
        assert all(regions[name]['n']==regions['FRAME']['n'] for name in stages)
        assert sum(regions[name]['total_us'] for name in stages)<=regions['FRAME']['total_us']+6
        metadata=re.findall(r'PERF present bytes/frame=(\d+) bandwidth-bytes/s=(\d+) uptime-ms=(\d+) PIT-ticks=(\d+)',text)
        assert metadata
        byte_count,bandwidth,uptime,ticks=map(int,metadata[-1])
        assert byte_count==1024*768*4
        assert bandwidth==byte_count*1000000//regions['PRESENT']['average_us']
        assert uptime==ticks*11931*1000//1193182
        trace=(artifacts/'cpu.log').read_text()
        assert 'check_exception' not in trace and 'Triple fault' not in trace and trace.count('CPU Reset')==2
        image1,width,height=pixels(artifacts/'frame-1.ppm')
        image2,width2,height2=pixels(artifacts/'frame-2.ppm')
        assert (width,height)==(width2,height2)==(1024,768)
        scene_changes=sum(a!=b for a,b in zip(image1[240*width*3:600*width*3],image2[240*width*3:600*width*3]))
        assert scene_changes>0,'Only overlay text changed; torus region did not'
        assert result['process_cleaned'] and result['qemu_returncode']==0
        report.update(passed=True,presentation=expected,tsc_hz=int(hz[1]),windows=len(windows),last_window=windows[-1],
                      regions=regions,scene_changed_bytes=scene_changes,bytes_per_frame=byte_count,bandwidth_bytes_s=bandwidth,
                      command=result['command'],process_cleaned=True)
        print('PERF RUNTIME PASS: '+str(len(windows))+' windows; rates, region totals, byte count, PIT uptime and cleanup consistent.')
    except Exception as error:
        report['error']=repr(error)
        raise
    finally: (artifacts/'perf-result.json').write_text(json.dumps(report,indent=2)+'\n')
    return 0

if __name__=='__main__':
    def interrupted(signum,frame): raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM,interrupted)
    raise SystemExit(main())
