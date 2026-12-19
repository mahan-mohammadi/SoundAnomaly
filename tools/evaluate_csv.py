#!/usr/bin/env python3
"""Summarize a single V18 evaluation.csv (standard library only)."""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path

FIELDS = ['boot_id', 'trial', 'label', 'start_uptime_ms', 'frames', 'alarm_frames',
          'first_alarm_hop', 'peak_score', 'threshold']


def summarize(path):
    groups = {label: dict(trials=0, frames=0, alarms=0, detected=0, latency_ms=[])
              for label in ('normal', 'abnormal')}
    boot = threshold = None
    with Path(path).open(newline='', encoding='utf-8-sig') as file:
        reader = csv.DictReader(file)
        if reader.fieldnames != FIELDS:
            raise ValueError('Expected an unmodified V18 evaluation.csv header')
        for i, row in enumerate(reader, 1):
            if None in row or any(v is None for v in row.values()):
                raise ValueError(f'Trial {i}: incorrect number of columns')
            b, t = int(row['boot_id']), float(row['threshold'])
            f, a = int(row['frames']), int(row['alarm_frames'])
            first = None if row['first_alarm_hop'] == '' else int(row['first_alarm_hop'])
            peak, start = float(row['peak_score']), int(row['start_uptime_ms'])
            label = row['label']
            if (i > 32 or int(row['trial']) != i or label not in groups or
                not 0 <= b <= 0xffffffff or not 0 <= start <= 0xffffffff or
                not math.isfinite(t) or t <= 0 or not math.isfinite(peak) or peak < 0 or
                not 1 <= f <= 3750 or not 0 <= a <= f or
                (a == 0 and first is not None) or
                (a > 0 and (first is None or not 0 <= first <= f-a))):
                raise ValueError(f'Trial {i}: invalid count, label or numeric field')
            if boot is None:
                boot, threshold = b, t
            if (b, t) != (boot, threshold):
                raise ValueError('Do not mix different boots or thresholds in one session')
            g = groups[label]
            g['trials'] += 1
            g['frames'] += f
            g['alarms'] += a
            if first is not None:
                g['detected'] += 1
                g['latency_ms'].append(first*16)
    n, p = groups['normal'], groups['abnormal']
    fp, tn = n['alarms'], n['frames']-n['alarms']
    tp, fn = p['alarms'], p['frames']-p['alarms']
    def divide(a, b):
        return a/b if b else None
    fpr, recall = divide(fp, fp+tn), divide(tp, tp+fn)
    lat = p['latency_ms']
    return dict(boot_id=boot, threshold=threshold, completed_trials=n['trials']+p['trials'],
                normal_trials=n['trials'], abnormal_trials=p['trials'],
                confusion_frames=dict(TP=tp, FP=fp, TN=tn, FN=fn),
                frame_false_alarm_rate=fpr, frame_recall=recall,
                frame_precision=divide(tp, tp+fp), frame_f1=divide(2*tp, 2*tp+fp+fn),
                balanced_frame_accuracy=None if fpr is None or recall is None else (1-fpr+recall)/2,
                normal_trials_with_alarm_rate=divide(n['detected'], n['trials']),
                abnormal_trial_detection_rate=divide(p['detected'], p['trials']),
                first_alarm_mean_ms=statistics.mean(lat) if lat else None,
                first_alarm_median_ms=statistics.median(lat) if lat else None,
                note='Rates are fractions; null means undefined. Operator labels, overlapping frames, and command-relative nominal latency are not independent or verified ground truth. Aborted trials are absent from CSV.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('csv', help='Single V18 evaluation.csv')
    args = parser.parse_args()
    try:
        print(json.dumps(summarize(args.csv), indent=2, allow_nan=False))
    except (OSError, ValueError, csv.Error) as e:
        parser.error(str(e))


if __name__ == '__main__':
    main()
