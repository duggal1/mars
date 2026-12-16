"""Verify matching inputs and print Markdown medians from the committed raw runs."""
import json
import math
import statistics
import sys
from pathlib import Path

folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name("m1-8gb")


def read(name):
    return json.loads((folder / (name + ".json")).read_text())


def compare(first, second):
    before, after = read(first), read(second)
    for key in ("chip", "ram_bytes", "macOS", "input_sha256"):
        if before[key] != after[key]:
            raise ValueError(f"Different {key} in {first} and {second}")
    if before["native_sha256"] == after["native_sha256"]:
        raise ValueError("Both runs are from the same native sources")
    return before, after


def row(label, key, pair, skip=0):
    samples = [run[key][skip:] for run in pair]
    if len(samples[0]) != len(samples[1]) or not all(
        math.isfinite(n) and n > 0 for series in samples for n in series
    ):
        raise ValueError(f"Invalid samples for {label}")
    old, new = map(statistics.median, samples)
    print(f"| {label} | {len(samples[0])} | {old:.2f} | {new:.2f} | {old/new:,.2f}× |")


native = compare("controlled-before", "after")
interaction = compare("interaction-before", "interaction-after")
replay = compare("replay-before", "replay-after")
for test, part, end in [(replay, 0, 2), (interaction, 2, 4)]:
    for sample, reference in zip(test, native):
        if (sample["input_sha256"] != reference["input_sha256"][part:end] or
                sample["native_sha256"] != reference["native_sha256"]):
            raise ValueError("Inconsistent fixtures or binaries")
print("| Task | Trials | Before (ms) | After (ms) | Before / after |")
print("| --- | ---: | ---: | ---: | ---: |")
row("Window frame to saved WebP and preview", "window_processing_ms", replay)
row("Compose and save difference image", "diff_ms", native)
for index in range(2):
    video = [run["videos"][index] for run in native]
    actions = [run["videos"][index] for run in interaction]
    size = str(video[0]["height"]) + "p"
    row(f"{size} replay to decoded frame", "play_start_ms", video, 1)
    row(f"{size} 30 seeks to final decoded frame", "seek_burst_ms", actions)
    row(f"{size} new timestamps with OCR", "different_times_ms", video)
    row(f"{size} different crops at one timestamp with OCR", "different_crops_ms", video)
    row(f"{size} identical inspect request, warm", "inspect_crop_ms", actions, 1)
    row(f"{size} exact frame lookup, warm", "same_frame_ms", video, 1)
