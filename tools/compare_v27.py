#!/usr/bin/env python3
"""Compile an identical deterministic scenario against extracted V27/V28 and current V29.
Compare host ABI, fitted stores, profile backup, 512 frame traces and HTTP payload bytes.
This is not a target ABI or real-recording certification.
"""
import argparse, os, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('baseline',type=Path);a=p.parse_args()
baseline=a.baseline.resolve()
version=next((v for v in ('V28','V27') if (baseline/f'SoundAnomaly{v}.ino').is_file()),None)
if not version:p.error('Extracted V27 or V28 sketch required')
files=['trace.txt','fitted.bin','scales.bin','profile.bin','archive.bin','status.json','profiles.json','events.csv']
with tempfile.TemporaryDirectory() as d:
    dirs=[]
    for label,root in [(version,baseline),('V29',ROOT)]:
        work=Path(d)/label;work.mkdir();dirs.append(work)
        args=[os.environ.get('CXX','g++'),'-std=c++17','-O2','-I',str(root),'-I',str(root/'tests/mock')]
        if label=='V27':args+=['-DLEGACY_AMALGAMATION']
        else:args+=list(map(str,sorted((root/'src/firmware').glob('*.cpp'))))
        if label=='V29':args+=['-DSA_NAMESPACED']
        subprocess.run(args+[str(ROOT/'tests/equivalence_trace.cpp'),str(root/'DashboardPage.cpp'),'-o',str(work/'trace')],check=True)
        with (work/'trace.txt').open('w') as f:subprocess.run([str(work/'trace')],cwd=work,stdout=f,check=True)
    for name in files:
        left,right=[(d/name).read_bytes() for d in dirs]
        if left!=right:
            index=next((i for i,(x,y) in enumerate(zip(left,right)) if x!=y),min(len(left),len(right)))
            raise AssertionError(f'{name} differs at byte {index}, lengths {len(left)} and {len(right)}')
        print(f'{name}: byte-identical ({len(left)} bytes)')
    assert (baseline/'partitions.csv').read_bytes()==(ROOT/'partitions.csv').read_bytes()
    print(f'Partition layout byte-identical; {version}/V29 deterministic host comparison passed')
