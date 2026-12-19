#!/usr/bin/env python3
"""Reject project-owned strong global definitions outside the namespace.
Linux host object audit; SDK declarations/macros and weak compiler/runtime symbols
are not claims of complete target compatibility.
"""
import argparse, subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('objects',nargs='+',type=Path);args=p.parse_args()
count=0
for obj in args.objects:
    for row in subprocess.check_output(['nm','-g','-C','--defined-only','--format=posix',str(obj)],text=True).splitlines():
        parts=row.rsplit(maxsplit=3)
        if len(parts)<3:continue
        name,kind=parts[:2]
        if kind not in 'TBDRSCG':continue
        if name.startswith('soundanomaly::') or (obj.name=='sketch.o' and name in ('setup()','loop()')):
            count+=1
        else:raise SystemExit(f'Unnamespaced strong definition: {obj.name}: {row}')
print(f'V29 symbol audit: {count} strong definitions namespaced or permitted Arduino entry points')
