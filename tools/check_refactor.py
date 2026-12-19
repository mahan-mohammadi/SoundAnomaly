#!/usr/bin/env python3
"""Enforce V29 separate-compilation layout and self-contained public/internal headers."""
import argparse
import os
import re
import subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT/'src/firmware'
EXPECTED = set('Acquisition AdaptiveModel CommandMailbox Commands Condition ControlApi DriftCalibration EventArchive ExportApi FeatureExtraction FrameProcessing HttpApi LongHistory ModelFitting ModelStorage MultiscaleModel Network NumericAndDspInit PredictorModel ProfileApi ProfileBackup ProfileCommands RecurrentModel Runtime Snapshot State StatusApi TemporalModel TrainingWorkspace'.split())

def check(headers=False):
    modules = {p.stem for p in CORE.glob('*.cpp')}
    assert modules == EXPECTED, f'Module mismatch: missing {EXPECTED-modules}, extra {modules-EXPECTED}'
    assert not (ROOT/'Firmware.cpp').exists(), 'Old amalgamation must not be built'
    for p in list(CORE.glob('*.[ch]*'))+list(ROOT.glob('*.h'))+list(ROOT.glob('*.ino'))+list((ROOT/'tests').glob('*.cpp')):
        text=p.read_text()
        if p.name=='benchmark.cpp' or p.name=='equivalence_trace.cpp':
            # Explicit, conditional legacy baseline path for cross-version tooling only.
            assert '#ifdef LEGACY_AMALGAMATION' in text or '#if defined(LEGACY_AMALGAMATION)' in text
            continue
        assert not re.search(r'^\s*#\s*include\s*["<][^">]*\.cpp[">]',text,re.M),f'Implementation inclusion: {p}'
        if p.parent==CORE and p.suffix=='.cpp':
            assert '#include "Internal.h"' not in text, f'Umbrella header in production: {p}'
        if p.suffix=='.h':assert '#pragma once' in text, f'No include guard: {p}'
        if p.parent==CORE or p.parent==ROOT:
            assert 'using namespace soundanomaly' not in text, f'Namespace leak: {p}'
    assert (ROOT/'SoundAnomalyV29.ino').is_file()
    print(f'V29 module layout: {len(modules)} separately compiled core sources, no implementation inclusions')
    if headers:
        hs=sorted(CORE.glob('*.h'))+sorted(ROOT.glob('*.h'))
        for h in hs:
            name=h.relative_to(ROOT).as_posix()
            subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-fsyntax-only','-I',str(ROOT),'-I',str(ROOT/'tests/mock'),'-x','c++','-'],input=f'#include "{name}"\n#include "{name}"\n',text=True,check=True)
        # Both include orders with real standard/POSIX declarations and Arduino-like macros.
        system='#include <unistd.h>\n#include <signal.h>\n#include <time.h>\n#include <cstdlib>\n#include <cstring>\n#include <cmath>\n#include <algorithm>\n#define F(s) (s)\n'
        for before in (True,False):
            includes=''.join(f'#include "{h.relative_to(ROOT).as_posix()}"\n' for h in hs)
            subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-fsyntax-only','-I',str(ROOT),'-I',str(ROOT/'tests/mock'),'-x','c++','-'],input=(system+includes if before else includes+system),text=True,check=True)
        print(f'{len(hs)} headers compiled individually and twice; combined POSIX/Arduino macro include-order checks passed')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--headers',action='store_true',help='compile each header alone and twice using the host mocks')
    p.add_argument('--layout-only',action='store_true',help=argparse.SUPPRESS) # compatibility for old invocations
    a=p.parse_args(); check(a.headers)
