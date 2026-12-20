#!/usr/bin/env python3
"""Summarize a replay CSV against interval labels (standard library only)."""

import argparse
import csv
import json
import statistics
from pathlib import Path

REPLAY_FIELDS = [
    "sample_end", "time_ms", "frame_processed", "valid", "clip", "alarm",
    "score", "threshold", "profile", "pattern_ready", "pattern_kind",
    "harmonic_ready", "fundamental_hz", "rms",
]
LABEL_FIELDS = ["start_ms", "end_ms", "label"]


def divide(numerator, denominator):
    return numerator / denominator if denominator else None


def summarize(replay_path, labels_path):
    labels = []
    with Path(labels_path).open(newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file)
        if reader.fieldnames != LABEL_FIELDS:
            raise ValueError("Expected labels CSV header: start_ms,end_ms,label")
        for i, row in enumerate(reader, 1):
            if None in row or any(value is None for value in row.values()):
                raise ValueError(f"Label {i}: incorrect number of columns")
            start = int(row["start_ms"])
            end = int(row["end_ms"])
            label = row["label"]
            if start < 0 or end < start or label not in ("normal", "anomaly"):
                raise ValueError(f"Label {i}: invalid interval or label")
            labels.append((start, end, label))

    labels.sort()
    for previous, current in zip(labels, labels[1:]):
        if previous[1] >= current[0]:
            raise ValueError("Labels must be sorted and non-overlapping")

    frames = []
    unlabeled = 0
    clipped = 0
    unavailable = 0
    with Path(replay_path).open(newline="", encoding="utf-8-sig") as file:
        reader = csv.DictReader(file)
        if reader.fieldnames != REPLAY_FIELDS:
            raise ValueError("Expected an unmodified replay_audio.py CSV header")
        for i, row in enumerate(reader, 1):
            if None in row or any(value is None for value in row.values()):
                raise ValueError(f"Replay row {i}: incorrect number of columns")
            sample_end = int(row["sample_end"])
            time_ms = int(row["time_ms"])
            frame_processed = int(row["frame_processed"])
            valid = int(row["valid"])
            clip = int(row["clip"])
            alarm = int(row["alarm"])
            if (sample_end < 0 or time_ms < 0 or
                    frame_processed not in (0, 1) or valid not in (0, 1) or
                    clip not in (0, 1) or alarm not in (0, 1) or
                    (valid and alarm and not frame_processed)):
                raise ValueError(f"Replay row {i}: invalid numeric field")
            if frame_processed:
                frames.append((time_ms, valid, clip, alarm))

    counts = {
        "normal": {"frames": 0, "valid": 0, "alarms": 0, "clipped": 0},
        "anomaly": {"frames": 0, "valid": 0, "alarms": 0, "clipped": 0},
    }
    label_matches = 0

    for time_ms, valid, clip, alarm in frames:
        matching = next(((start, end, label)
                         for start, end, label in labels
                         if start <= time_ms <= end), None)
        if matching is None:
            unlabeled += 1
            continue
        start, end, label = matching
        label_matches += 1
        count = counts[label]
        count["frames"] += 1
        count["valid"] += valid
        count["clipped"] += clip
        count["alarms"] += alarm if valid else 0

    # Detection delay should contain each anomaly interval once, not one entry per alarm frame.
    unique_delays = []
    for start, end, label in labels:
        if label != "anomaly":
            continue
        alarm_times = [time_ms for time_ms, valid, _clip, alarm in frames
                       if start <= time_ms <= end and valid and alarm]
        unique_delays.append(alarm_times[0] - start if alarm_times else None)

    normal = counts["normal"]
    anomaly = counts["anomaly"]
    normal_valid = normal["valid"]
    anomaly_valid = anomaly["valid"]
    tp = anomaly["alarms"]
    fn = anomaly_valid - tp
    fp = normal["alarms"]
    tn = normal_valid - fp
    detected_delays = [delay for delay in unique_delays if delay is not None]

    return {
        "labeled_interval_count": len(labels),
        "labeled_frame_count": label_matches,
        "unlabeled_frame_count": unlabeled,
        "normal": {
            "frames": normal["frames"],
            "valid": normal_valid,
            "unavailable": normal["frames"] - normal_valid,
            "clipped": normal["clipped"],
            "alarms": fp,
        },
        "anomaly": {
            "interval_count": sum(label == "anomaly" for _start, _end, label in labels),
            "detected_interval_count": sum(delay is not None for delay in unique_delays),
            "frames": anomaly["frames"],
            "valid": anomaly_valid,
            "unavailable": anomaly["frames"] - anomaly_valid,
            "clipped": anomaly["clipped"],
            "alarms": tp,
        },
        "confusion_valid_frames": {"TP": tp, "FP": fp, "TN": tn, "FN": fn},
        "false_alarm_rate": divide(fp, fp + tn),
        "frame_recall": divide(tp, tp + fn),
        "frame_precision": divide(tp, tp + fp),
        "unavailable_rate": divide(
            (normal["frames"] - normal_valid) + (anomaly["frames"] - anomaly_valid),
            normal["frames"] + anomaly["frames"],
        ),
        "clipped_rate": divide(normal["clipped"] + anomaly["clipped"],
                               normal["frames"] + anomaly["frames"]),
        "detection_delay_ms": {
            "mean": statistics.mean(detected_delays) if detected_delays else None,
            "median": statistics.median(detected_delays) if detected_delays else None,
            "count": len(detected_delays),
        },
        "note": "Synthetic replay metrics only; labels and mock ADC states are not verified ground truth or ESP32 performance.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("replay_csv", help="CSV produced by tools/replay_audio.py")
    parser.add_argument("labels_csv", help="CSV with start_ms,end_ms,label intervals")
    args = parser.parse_args()
    try:
        print(json.dumps(summarize(args.replay_csv, args.labels_csv),
                         indent=2, allow_nan=False))
    except (OSError, ValueError, csv.Error) as e:
        parser.error(str(e))


if __name__ == "__main__":
    main()
