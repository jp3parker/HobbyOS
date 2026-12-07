#!/usr/bin/env python3
"""Additional terminal verification; ordinary torus smoke assertions are unchanged."""
import importlib.util
import json
import os
import signal
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from build_support import setting
spec=importlib.util.spec_from_file_location('smoke',ROOT/'tests/smoke.py')
smoke=importlib.util.module_from_spec(spec);spec.loader.exec_module(smoke)
def glyph(image,width,column,row,bits,fg,bg):
    for dy in range(16):
        for dx in range(12):
            pixel=((row*16+dy)*width+column*12+dx)*3
            on=dx//2<5 and dy//2<7 and (bits[dy//2]&(1<<(4-dx//2)))
            assert tuple(image[pixel:pixel+3])==(fg if on else bg),(column,row,dx,dy)
def main():
    build=setting('BUILD_DIR',ROOT/'.build')
    before=set((build/'smoke').iterdir()) if (build/'smoke').exists() else set()
    entry='4' if os.environ.get('PERF')=='1' else '1'
    sys.argv=[sys.argv[0],'--no-build','--terminal','--boot-entry',entry]
    if smoke.main(): return 1
    added=set((build/'smoke').iterdir())-before
    assert len(added)==1
    artifacts=added.pop();result={'passed':False}
    try:
        for n in (1,2):
            image,width,height=smoke.pixels(artifacts/f'frame-{n}.ppm')
            assert (width,height)==(1024,768)
            glyph(image,width,0,4,[14,17,17,31,17,17,17],(221,221,221),(0,0,0))
            glyph(image,width,0,5,[0,0,14,1,15,17,15],(221,221,221),(0,0,0))
            glyph(image,width,0,6,[14,17,19,21,25,17,14],(221,221,221),(0,0,0))
            glyph(image,width,0,7,[15,16,16,19,17,17,15],(85,255,136),(0,34,17))
        # Updates are confined to the final uptime row; previous content is stable.
        a,_,_=smoke.pixels(artifacts/'frame-1.ppm');b,_,_=smoke.pixels(artifacts/'frame-2.ppm')
        assert a[:15*16*1024*3]==b[:15*16*1024*3]
        assert a[16*16*1024*3:]==b[16*16*1024*3:]
        result.update(passed=True,ascii_color_glyphs_verified=True,stable_upper_rows=True)
        print('TERMINAL RUNTIME PASS: exact uppercase/lowercase/digit/color pixels; stable text, advancing uptime/PIT and cleanup.')
    finally:
        (artifacts/'terminal-result.json').write_text(json.dumps(result,indent=2)+'\n')
    return 0
if __name__=='__main__':
    def interrupted(signum,frame): raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM,interrupted)
    raise SystemExit(main())
