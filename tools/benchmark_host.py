#!/usr/bin/env python3
"""Compare V29 with an extracted V25 through V28. Host timings only."""
import argparse, os, pathlib, subprocess, tempfile
ROOT=pathlib.Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('baseline',type=pathlib.Path);a=p.parse_args()
baseline=a.baseline.resolve()
version=next((v for v in ('V28','V27','V26','V25') if (baseline/f'SoundAnomaly{v}.ino').exists()),None)
if not version:p.error('Expected an extracted V25 through V28 sketch')
with tempfile.TemporaryDirectory() as d:
    for v,root in [(version,baseline),('V29',ROOT)]:
        output=pathlib.Path(d)/v
        args=[os.environ.get('CXX','g++'),'-std=c++17','-O2','-fstack-usage','-I',str(root),'-I',str(root/'tests/mock')]
        if v not in ('V28','V29'):args+=['-DLEGACY_AMALGAMATION']
        if v=='V29':args+=['-DSA_NAMESPACED']
        if v!='V25':args+=['-DV26_BENCH']
        if v in ('V27','V28','V29'):args+=['-DV27_BENCH']
        sources=[str(root/'DashboardPage.cpp')]
        if v in ('V28','V29'):sources+=list(map(str,sorted((root/'src/firmware').glob('*.cpp'))))
        subprocess.run(args+[str(ROOT/'tests/benchmark.cpp')]+sources+['-o',str(output)],cwd=d,check=True)
        print(v,flush=True);subprocess.run([str(output)],check=True)
        for f in pathlib.Path(d).glob(v+'*.su'):
            for line in f.read_text().splitlines():
                if ('bool features(' in line or 'bool soundanomaly::features(' in line):print('features compiler stack usage:',line.split('\t')[-2], 'bytes')
