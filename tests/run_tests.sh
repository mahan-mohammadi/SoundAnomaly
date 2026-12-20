#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"; rm -f fresh.json stale.json full.json stress.json dashboard.js condition.csv long.json long.csv profiles.json evaluation.csv evaluation.json' EXIT
python3 ../tools/embed_dashboard.py --check
python3 ../tools/check_refactor.py
cxx=${CXX:-g++}
flags=(-std=c++17 -O2 -Wall -Wextra -Wformat -Werror=format -include unistd.h -I mock)
linkflags=()
if [[ ${SANITIZE:-0} == 1 ]]; then
    flags+=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie)
    linkflags+=(-fsanitize=address,undefined -no-pie)
fi
objects=()
for source in ../src/firmware/*.cpp ../DashboardPage.cpp; do
    obj="$build/$(basename "${source%.cpp}").o"
    "$cxx" "${flags[@]}" -c "$source" -o "$obj"
    objects+=("$obj")
done
"$cxx" "${flags[@]}" -x c++ -c ../SoundAnomalyV29.ino -o "$build/sketch.o"
if [[ ${SANITIZE:-0} != 1 ]]; then python3 ../tools/check_symbols.py "${objects[@]}" "$build/sketch.o"; fi
for test in link_smoke test reliability_test modularity_test symbol_collision_test; do
    "$cxx" "${flags[@]}" -c "$test.cpp" -o "$build/$test.o"
    extra=("$build/sketch.o")
    "$cxx" "${linkflags[@]}" "$build/$test.o" "${objects[@]}" "${extra[@]}" -o "$build/$test"
    "$build/$test"
done
"$cxx" "${flags[@]}" -c audio_replay.cpp -o "$build/audio_replay.o"
"$cxx" "${linkflags[@]}" "$build/audio_replay.o" "${objects[@]}" -o "$build/audio_replay"
python3 ../tools/replay_audio.py --demo --exe "$build/audio_replay" --out "$build/replay.csv"
python3 - "$build/replay.csv" <<'PYREPLAY'
import csv,sys
with open(sys.argv[1]) as f: rows=list(csv.DictReader(f))
assert len(rows)==375 and rows[0]['frame_processed']=='0' and rows[0]['score']==''
assert all(int(r['sample_end'])==(i+1)*256 for i,r in enumerate(rows))
assert any(r['alarm']=='1' for r in rows) and any(r['clip']=='1' for r in rows)
assert all(r['score']=='' and r['pattern_kind']=='' for r in rows if r['valid']=='0')
assert any(r['pattern_ready']=='1' and r['harmonic_ready']=='1' for r in rows)
print('V29 full mock ADC WAV-equivalent synthetic replay, fit, alarm, clipping and CSV passed')
PYREPLAY
PYTHONDONTWRITEBYTECODE=1 python3 replay_inputs_test.py "$build/audio_replay" "$build/replay.csv"
python3 - <<'PY'
import json,re,csv
from pathlib import Path
assert len(json.loads(Path("profiles.json").read_text())["profiles"])==4
from pathlib import Path
for f,expected in [('fresh.json',0),('stale.json',1)]:
    obj=json.loads(Path(f).read_text()); assert len(obj['perf']['bins'])==17 and sum(obj['perf']['bins'])==obj['perf']['count'] and obj['perf']['meanUs']==2000 and obj['perf']['p95Bin']==3; assert obj['stale']==expected and obj['valid']==1-expected; assert obj['trainGoal']==3750 and obj['trainCapacity']==18750 and 'boot' in obj and len(obj['splitQuiet'])==3; assert obj['clusterMeta'][0]['label']=='abcdefghijklmnopqrstuvwx' and len(obj['clusterMeta'])==len(obj['clusters']) and 'archiveRevision' in obj; assert len(obj['scales'])==3 and 'scaleSaveError' in obj; assert 'baselineScore' in obj and 'workingScore' in obj and len(obj['modelHealth'])==obj['profiles']
pv=json.loads(Path('fresh.json').read_text())['pattern']; ps=json.loads(Path('stale.json').read_text())['pattern']; assert pv==dict(ready=1,kind=1,candidate=1,streak=4) and ps==dict(ready=0,kind=0,candidate=0,streak=0); print('V27 pattern JSON fresh/stale passed')
hv=json.loads(Path('fresh.json').read_text())['harmonic']; hs=json.loads(Path('stale.json').read_text())['harmonic']; assert hv['ready']==1 and hv['fundamentalHz']==1000 and hv['stabilityReady']==1 and hv['count']==1 and len(hv['shares'])==6 and hs['ready']==0 and hs['stabilityReady']==0; assert hv['dominantOrder']==1 and hv['overtonePct']==0 and hv['centroidOrder']==1 and hv['changeReady']==1 and hv['changePct']==0 and hv['detunePct']==[0]*6 and hs['changeReady']==0 and hs['dominantOrder']==0; print('V26 harmonic JSON fresh/stale passed')
fresh=json.loads(Path('fresh.json').read_text())['spectral']; stale=json.loads(Path('stale.json').read_text())['spectral']; fx=json.loads(Path('fresh.json').read_text())['effects']; oldfx=json.loads(Path('stale.json').read_text())['effects']; assert fx['ready']==1 and fx['toneReady']==1 and fx['shiftReady']==1 and fx['toneHz']==1000 and oldfx['ready']==0 and oldfx['shiftReady']==0; print('V22 effects JSON fresh/stale passed')
assert fresh['ready']==1 and fresh['fluxReady']==1 and fresh['centroidHz']==1000 and fresh['shares']==[0,1,0,0] and stale['ready']==0 and stale['fluxReady']==0; print('Spectral telemetry fresh/stale JSON passed')
e=json.loads(Path('evaluation.json').read_text())['evaluation']; assert e['count']==32 and e['aborted']==2 and e['threshold']==4 and e['totals'][1]['detected']==1 and sum(e['totals'][1]['bins'])==3753
rows18=list(csv.DictReader(Path('evaluation.csv').read_text().splitlines())); assert len(rows18)==32 and rows18[0]['first_alarm_hop']=='2' and rows18[1]['first_alarm_hop']=='1' and rows18[2]['first_alarm_hop']=='' and rows18[-1]['trial']=='32'; print('Evaluation JSON and 32 ordered CSV trials parsed')
rows=list(csv.DictReader(Path('condition.csv').read_text().splitlines())); assert len(rows)==60 and int(rows[0]['profile_window'])==8 and int(rows[-1]['profile_window'])==67 and all(r['profile']=='1' and float(r['alarm_threshold'])==4.5 for r in rows); print('Condition CSV parsed: 60 ordered rows, threshold included')
long=json.loads(Path('long.json').read_text()); assert len(long['hours'])==48 and len(long['days'])==14 and long['partial'][0]==[0,60] and long['saved'] and not long['dirty']; rows=list(csv.DictReader(Path('long.csv').read_text().splitlines())); assert len(rows)==62 and [r['observation_minutes'] for r in rows]==['60']*48+['1440']*14; print('Long history full JSON and CSV capacity/order passed')
full=json.loads(Path('full.json').read_text()); assert len(full['history'])==24 and len(full['clusters'])==12 and len(full['clusterMeta'])==12 and len(full['modelHealth'])==4; assert len(full['condition'])==4 and full['condition'][0]['windows']==1 and full['condition'][0]['mean']==2; print('Full archive JSON/CSV capacity check passed')
stress=json.loads(Path('stress.json').read_text()); assert stress['events']==4294967295 and len(stress['history'])==24 and stress['harmonic']['changeReady']==1 and stress['harmonic']['detunePct'][1]==-.25; print('Long-uptime full status JSON passed')
p=Path('../web/dashboard.html').read_text();Path('dashboard.js').write_text(re.search(r'<script>(.*?)</script>',p,re.S).group(1))
end=0
for r in csv.reader(Path('../partitions.csv').read_text().splitlines()):
    if r[0].startswith('#'):continue
    start,size=int(r[3],16),int(r[4],16);assert start>=end;end=start+size
assert end==0x1000000
print('JSON and partition bounds passed')
PY
PYTHONDONTWRITEBYTECODE=1 python3 - <<'PYTEST'
import sys, tempfile
from pathlib import Path
sys.path.insert(0,'../tools')
from evaluate_csv import summarize
r=summarize('evaluation.csv'); assert r['completed_trials']==32 and r['confusion_frames']=={'TP':1,'FP':2,'TN':31,'FN':3752} and r['first_alarm_mean_ms']==16 and r['abnormal_trial_detection_rate']==.5
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'empty.csv'; p.write_text(Path('evaluation.csv').read_text().splitlines()[0]+'\n'); assert summarize(p)['frame_recall'] is None
    p.write_text(Path('evaluation.csv').read_text().replace(',normal,',',bad,',1))
    try: summarize(p)
    except ValueError: pass
    else: raise AssertionError('Malformed label accepted')
print('Offline CSV analysis: exact confusion counts, latency, undefined rates and invalid label rejection passed')
PYTEST
python3 - <<'PYREPLAYMETRICS'
import csv, importlib.util, tempfile
from pathlib import Path
spec=importlib.util.spec_from_file_location('evaluate_replay','../tools/evaluate_replay.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
with tempfile.TemporaryDirectory() as d:
    replay=Path(d)/'replay.csv'
    labels=Path(d)/'labels.csv'
    header=['sample_end','time_ms','frame_processed','valid','clip','alarm','score','threshold','profile','pattern_ready','pattern_kind','harmonic_ready','fundamental_hz','rms']
    rows=[
        [256,16,1,1,0,0,0,4.5,1,0,'',0,'',''],
        [512,32,1,1,0,1,5,4.5,1,0,'',0,'',''],
        [768,48,1,1,1,1,6,4.5,1,0,'',0,'',''],
        [1024,64,1,0,0,0,'','','','','',0,'',''],
        [1280,80,1,1,0,0,1,4.5,1,0,'',0,'',''],
        [1536,100,1,1,0,0,1,4.5,1,0,'',0,'',''],
    ]
    with replay.open('w',newline='') as f:
        writer=csv.writer(f);writer.writerow(header);writer.writerows(rows)
    labels.write_text('start_ms,end_ms,label\n0,39,normal\n40,90,anomaly\n')
    r=module.summarize(replay,labels)
    assert r['labeled_frame_count']==5
    assert r['unlabeled_frame_count']==1
    assert r['confusion_valid_frames']=={'TP':1,'FP':1,'TN':1,'FN':1}
    assert r['anomaly']['detected_interval_count']==1
    assert r['detection_delay_ms']['mean']==8
    assert r['unavailable_rate']==.2
    assert r['clipped_rate']==.2
    try:
        labels.write_text('start_ms,end_ms,label\n0,50,normal\n40,90,anomaly\n')
        module.summarize(replay,labels)
    except ValueError:
        pass
    else:
        raise AssertionError('Overlapping replay labels accepted')
    try:
        labels.write_text('start_ms,end_ms,label\n0,40,normal\n40,90,anomaly\n')
        module.summarize(replay,labels)
    except ValueError:
        pass
    else:
        raise AssertionError('Touching replay labels accepted')
print('Replay interval metrics: confusion, unavailable, clipping, delay and label validation passed')
PYREPLAYMETRICS
node --check dashboard.js
echo 'Dashboard JavaScript syntax passed'
