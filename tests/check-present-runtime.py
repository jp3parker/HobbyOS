#!/usr/bin/env python3
"""Test all four GRUB copy selections from one current instrumented ISO."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import signal
import sys
import uuid
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from build_support import setting,own_directory

def main():
    if os.environ.get('PERF')!='1': raise SystemExit('Use make PERF=1 present-smoke')
    spec=importlib.util.spec_from_file_location('perf_runtime',ROOT/'tests/check-perf-runtime.py')
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    base=own_directory(setting('BUILD_DIR',ROOT/'.build/perf'))
    artifacts=base/'presentation'/uuid.uuid4().hex[:8];artifacts.mkdir(parents=True)
    image=setting('ISO_IMAGE',ROOT/'myos-perf.iso');digest=hashlib.sha256(image.read_bytes()).hexdigest()
    saved={key:os.environ.get(key) for key in ('PRESENT_EXPECT','SMOKE_BOOT_ENTRY')}
    result={'passed':False,'iso_sha256':digest,'cases':[]}
    print('Presentation comparison artifacts: '+str(artifacts),flush=True)
    try:
        for entry,mode in enumerate(('U8','U16','U32','REP32')):
            before=set((base/'smoke').iterdir()) if (base/'smoke').exists() else set()
            os.environ['PRESENT_EXPECT']=mode;os.environ['SMOKE_BOOT_ENTRY']=str(entry)
            if module.main(): raise RuntimeError('Runtime failure: '+mode)
            added=set((base/'smoke').iterdir())-before
            assert len(added)==1
            run=added.pop();sample=json.loads((run/'perf-result.json').read_text())
            assert sample['passed'] and sample['presentation']==mode
            assert hashlib.sha256(image.read_bytes()).hexdigest()==digest
            sample['boot_entry']=entry;sample['artifacts']=str(run);result['cases'].append(sample)
            print('PASS same-ISO GRUB selection '+mode,flush=True)
        result['passed']=True
    except BaseException as error:
        result['error']=repr(error);raise
    finally:
        for key,value in saved.items():
            if value is None: os.environ.pop(key,None)
            else: os.environ[key]=value
        (artifacts/'comparison.json').write_text(json.dumps(result,indent=2)+'\n')
    return 0
if __name__=='__main__':
    def interrupted(signum,frame): raise KeyboardInterrupt('Interrupted')
    signal.signal(signal.SIGTERM,interrupted)
    raise SystemExit(main())
