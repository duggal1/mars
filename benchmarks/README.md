# Mars benchmarks

Apple M1 · 8 GB unified memory · macOS 27.2 · arm64 release flags

## What the 3.3× figure measured

The [historical run](m1-8gb/historical.json) started 50 concurrent processes per side. Python launched and timed both groups. Apple’s side ran `/usr/sbin/screencapture -x -t png` once per shot, each with its own path. Mars ran 50 separate `mars capture` calls, each requesting one hidden capture with a request ID. Mars uses ScreenCaptureKit internally.

| Historical test | Wall time | Success criterion | Passed |
| --- | ---: | --- | ---: |
| Apple CLI | 2.51 s | Zero exit status and a PNG larger than 1,000 bytes | 44/50 |
| Mars CLI | 0.75 s | A reply with a nonempty items array | 50/50 |

**The Mars time includes saving files.** On a fresh capture, Mars encodes lossless WebP, atomically writes the file and inserts a SQLite row before replying. The clock also includes process launch and IPC. SQLite uses WAL with normal synchronization. Neither side measured a forced flush to physical storage.

The wall-time ratio is 2.51 / 0.75 ≈ 3.35. Formats, success checks and completion counts differ. Concurrent callers can share a frame, and retries can reuse a request ID. The old harness discarded sharing metadata before aggregation, so its “shared-with max 1” note is unreliable. It did not count unique files. This comparison cannot establish a speedup over ScreenCaptureKit directly, Python or 50 independent frames.

A separate [live baseline](m1-8gb/burst-before.json) used one Mars MCP request against the [animated window](scene.html). It returned 50 distinct IDs and 50 timestamps at 2000 × 1520 in 1,504 ms of host service time, with nine skipped source frames. This used the previously installed build. The existing MCP connection rejected the replacement build, so there is no paired live timing. The processing comparison below starts with recorded pixels.

## Matched measurements

Medians in milliseconds. A ratio above one favors the new build. Each pair used the same files and native compiler flags. All timings are local and headless. The [report](report.py) checks input hashes and hardware and calculates ratios before rounding.

| Task | Trials | Before (ms) | After (ms) | Before / after |
| --- | ---: | ---: | ---: | ---: |
| Window frame to saved WebP and preview | 16 | 108.74 | 78.49 | 1.39× |
| Compose and save difference image | 7 | 209.22 | 146.42 | 1.43× |
| 1080p replay to decoded frame | 6 | 210.89 | 173.36 | 1.22× |
| 1080p 30 seeks to final decoded frame | 5 | 139.36 | 138.47 | 1.01× |
| 1080p new timestamps with OCR | 9 | 262.01 | 246.17 | 1.06× |
| 1080p different crops at one timestamp with OCR | 9 | 283.85 | 12.46 | 22.78× |
| 1080p identical inspect request, warm | 8 | 284.81 | 0.34 | 839.53× |
| 1080p exact frame lookup, warm | 14 | 335.61 | 0.13 | 2,496.43× |
| 2160p replay to decoded frame | 6 | 236.87 | 210.42 | 1.13× |
| 2160p 30 seeks to final decoded frame | 5 | 247.74 | 248.49 | 1.00× |
| 2160p new timestamps with OCR | 9 | 305.44 | 336.13 | 0.91× |
| 2160p different crops at one timestamp with OCR | 9 | 464.72 | 12.64 | 36.77× |
| 2160p identical inspect request, warm | 8 | 480.78 | 0.55 | 880.02× |
| 2160p exact frame lookup, warm | 14 | 66.96 | 0.14 | 463.40× |

**Window processing.** The [replay harness](replay.m) alternates two recorded Mars frames. It starts at the ScreenCaptureKit sample callback and ends after WebP encoding, file write, SQLite indexing and a JPEG preview. It excludes acquisition, client transport and input setup. The [compose test](native.m) opens two images, renders a difference, saves it and verifies the library entry.

**Playback.** A muted Mars AVPlayer plays a local 1080p60 clip and a 2160p30 clip. Replay starts at the native present call and ends once an output pixel buffer is available and the player clock is advancing past 16 ms. The table excludes the first open. First opens took 323 → 315 ms and 212 → 182 ms, one observation each. Both builds yielded 179 and 90 sampled buffers over three seconds respectively. These counts cannot establish on-screen smoothness or dropped display frames. The [seek test](interaction.m) sends 30 targets in a burst and waits for the final decoded frame. Its median barely changed.

**Inspection.** Different crops use nine 480 × 270 rectangles at 2.5 seconds, including the first decode. The fresh-time control advances by 250 ms per crop and uses separate coordinates. The 4K control slowed by 10% in this run. An identical warm inspect measures library lookup, dispatch, retrieval of the cached OCR and JPEG result, and JSON serialization. The exact frame row times just the decoder lookup. Warm rows exclude the first request. Neither includes MCP transport. The cache holds one decoded frame up to 48 MiB and up to eight evidence results with a 4 MiB budget. Entries expire after ten seconds and can be evicted earlier. File identity, size and change times are part of the key.

## Raw runs

| Workload | Base revision | Optimized revision |
| --- | --- | --- |
| Playback, crops and composition | [Controlled baseline](m1-8gb/controlled-before.json) | [After](m1-8gb/after.json) |
| Seek and inspect | [Before](m1-8gb/interaction-before.json) | [After](m1-8gb/interaction-after.json) |
| Window processing | [Before](m1-8gb/replay-before.json) | [After](m1-8gb/replay-after.json) |

The [initial baseline](m1-8gb/baseline.json) was saved before editing the implementation. One control crop overlapped an earlier query. The paired table uses the original native sources rerun with disjoint coordinates. Source and input hashes are recorded in each paired JSON file. No recordings or local paths are included.

## Reproduce

Use an Apple silicon Mac with Xcode command line tools, static WebP libraries, jq and Python 3. Use the same harness on both checkouts. Supply absolute paths to two saved Mars window images and two local videos at least five seconds long. The harness imports copies into an isolated temporary library, keeps sound muted and opens no window. Exact timings depend on the content, codec, seek distance and system load.

```sh
./benchmarks/run.sh --check
./benchmarks/run.sh "$image1" "$image2" > replay.json
./benchmarks/run.sh --interaction "$video1" "$video2" > interaction.json
./benchmarks/run.sh "$image1" "$image2" "$video1" "$video2" > native.json
python3 benchmarks/report.py
```

The last command regenerates the table from the committed files. Pass a directory with the six paired filenames above to compare your own runs. The macOS CI job runs synthetic comparisons, file round trips, permission checks and cache invalidation without accessing a display.
