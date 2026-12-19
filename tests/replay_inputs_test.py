"""Exercise actual WAV conversion and full replay, including invalid input."""
import array, os, struct, subprocess, sys, tempfile, wave
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from replay_audio import convert,demo

def write_wav(path,pcm,rate=16000,channels=1):
    with wave.open(str(path),'wb') as w:
        w.setnchannels(channels);w.setsampwidth(2);w.setframerate(rate);w.writeframes(pcm)

def adc_to_wav(src,dst):
    raw=src.read_bytes();pcm=array.array('h',((v[0]-2048)*16 for v in struct.iter_unpack('<H',raw)))
    if sys.byteorder!='little':pcm.byteswap()
    write_wav(dst,pcm.tobytes())

def reject(src,dst):
    try:convert(src,dst,1)
    except (ValueError,wave.Error,EOFError):return
    raise AssertionError('Invalid WAV accepted')

with tempfile.TemporaryDirectory() as d:
    tmp=Path(d);src=tmp/'input.wav';dst=tmp/'output.adc';pcm=struct.pack('<5h',-32768,-16,0,16,32767)
    write_wav(src,pcm);convert(src,dst,1);assert struct.unpack('<5H',dst.read_bytes())==(0,2047,2048,2049,4095)
    write_wav(src,pcm,rate=8000);reject(src,dst)
    write_wav(src,pcm[:8],channels=2);reject(src,dst)
    write_wav(src,pcm);src.write_bytes(src.read_bytes()[:-2]);reject(src,dst)
    if len(sys.argv)>1:
        train=tmp/'train.adc';monitor=tmp/'monitor.adc';train_wav=tmp/'train.wav';monitor_wav=tmp/'monitor.wav';out=tmp/'replayed.csv'
        demo(train,40,True);demo(monitor,6,False);adc_to_wav(train,train_wav);adc_to_wav(monitor,monitor_wav)
        cmd=[sys.executable,str(ROOT/'tools/replay_audio.py'),'--train',str(train_wav),'--monitor',str(monitor_wav),'--exe',sys.argv[1],'--out',str(out)]
        subprocess.run(cmd,check=True)
        assert out.read_bytes()==Path(sys.argv[2]).read_bytes(),'WAV and ADC traces differ'
        # Short training must fail without leaving a partial output.
        write_wav(train_wav,pcm);out.unlink();r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode and not out.exists() and 'Training input too short' in r.stderr
print('V29 PCM conversion, invalid/truncated WAV rejection and full WAV replay parity passed')
