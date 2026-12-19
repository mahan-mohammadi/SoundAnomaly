#!/usr/bin/env python3
"""Run the actual firmware on synthetic audio or separate 16 kHz mono PCM WAVs.
No device, Arduino IDE, network or raw recording upload is required.
Requires Python 3 and a host C++17 compiler (GCC or Clang on Linux).
"""
import argparse, array, math, os, struct, subprocess, sys, tempfile, wave, shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
RATE=16000

def convert(src,dst,gain):
    with wave.open(str(src),'rb') as w, dst.open('wb') as out:
        if (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getcomptype())!=(1,2,RATE,'NONE'):
            raise ValueError(f'{src}: expected uncompressed 16 kHz mono signed 16-bit PCM WAV')
        consumed=0
        while data:=w.readframes(8192):
            if len(data)%2:raise ValueError('Truncated WAV data')
            consumed+=len(data)//2
            codes=array.array('H',(max(0,min(4095,round(2048+v[0]*gain/16))) for v in struct.iter_unpack('<h',data)))
            if sys.byteorder!='little':codes.byteswap()
            out.write(codes.tobytes())
        if consumed!=w.getnframes():raise ValueError('Truncated WAV frame data')

def demo(dst,seconds,training):
    with dst.open('wb') as out:
        for start in range(0,seconds*RATE,8192):
            codes=array.array('H')
            for i in range(start,min(start+8192,seconds*RATE)):
                t=i/RATE
                value=2048+75*math.sin(2*math.pi*500*t)+35*math.sin(2*math.pi*1000*t)
                if not training:
                    if 1<=t<3:value+=300*math.sin(2*math.pi*2300*t)
                    elif 3<=t<4:value=2048
                    elif 4<=t<4.5:value=4095 if i%2 else 0
                codes.append(max(0,min(4095,round(value))))
            if sys.byteorder!='little':codes.byteswap()
            out.write(codes.tobytes())

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--demo',action='store_true');p.add_argument('--train',type=Path);p.add_argument('--monitor',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--gain',type=float,default=1);p.add_argument('--exe',type=Path,help=argparse.SUPPRESS);a=p.parse_args()
    if a.demo and (a.train or a.monitor):p.error('Choose demo or separate training/monitor WAVs')
    if not a.demo and (not a.train or not a.monitor):p.error('Both --train and --monitor required without --demo')
    if not a.demo and a.train.resolve()==a.monitor.resolve():p.error('Use separate training and monitoring recordings')
    if not math.isfinite(a.gain) or not 0<a.gain<=16:p.error('Gain must be finite and in (0,16]')
    if a.out.exists():p.error('Output already exists; choose a fresh path')
    try:
        with tempfile.TemporaryDirectory() as d:
            tmp=Path(d);train=tmp/'train.adc';monitor=tmp/'monitor.adc';exe=a.exe or tmp/'replay';csv=tmp/'result.csv'
            if a.demo:demo(train,40,True);demo(monitor,6,False)
            else:convert(a.train,train,a.gain);convert(a.monitor,monitor,a.gain)
            if not a.exe:
                subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I',str(ROOT/'tests/mock'),*map(str,sorted((ROOT/'src/firmware').glob('*.cpp'))),str(ROOT/'DashboardPage.cpp'),str(ROOT/'tests/audio_replay.cpp'),'-o',str(exe)],check=True)
            subprocess.run([str(exe.resolve()),str(train),str(monitor),str(csv)],check=True)
            # Write only a complete result; never overwrite another file.
            with csv.open('rb') as src,a.out.open('xb') as f:shutil.copyfileobj(src,f)
        print(f'CSV: {a.out}')
    except (OSError,ValueError,EOFError,wave.Error,subprocess.CalledProcessError) as e:p.exit(1,f'Replay failed: {e}\n')
if __name__=='__main__':main()
