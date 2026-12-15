# A media workspace for Codex and Claude Code

**Product and engineering plan · macOS · Review draft 01 · 15 December 2026**

> Ask once in the terminal. See the result immediately on your Mac. Let the agent inspect any detail without making you find, move or upload a file.

## The first minute

Imagine asking, “Record this window for four seconds, catch the jump when the panel opens, and show me the before and after.” The app records once. It opens the clip at the suspected jump with two full-resolution frames beside it. The agent gets the same timestamps and a small comparison. You can drag the clip straight into an upload field.

### Four decisions to review

| Decision | Recommendation |
|---|---|
| Where work happens | One local Mac app owns capture, playback, scheduling and files. Codex and Claude Code each call it over local MCP. Either agent can close while the app finishes a job. |
| What feels instant | Open the first usable result immediately. Finish the other encodes, contact sheets and indexing in the background. Show progress and a real stop button. |
| What the model receives | Give it a searchable timeline, a small set of visual evidence and direct access to exact moments. Preserve the full original on disk. |
| What ships | Aim for one signed Apple silicon executable under **3,000,000 bytes**. Measure the entire installed app too. Start with Rust and React. Make Tauri earn its place in a size and latency test. |

### The first build must prove one complete workflow

Ask either agent for 15 screenshots of a changing window. See one ordered strip, open any original at 1:1, compare two frames, then drag the result into a browser. Repeat with the other agent running. Neither client should need Python, a desktop copy or a manual file search.

**Review boundary.** This is a plan. No app has been built or benchmarked. Once you provide `design.md`, its rules will drive the interface, motion and visual acceptance tests before implementation. The app name and visual identity remain open.

**Reading guide** · 02 targets · 03 architecture · 04–05 capture · 06 agents · 07–08 video understanding · 09 library · 10 actions · 11 trust · 12 tests · 13 delivery · 14 sources

---

## What counts as fast

Use the strict interpretation of each request. Keep the original stress tests on the scorecard even if the hardware misses them. These are proposed targets, with no measured results yet.

| Workload | Success condition | Assessment |
|---|---|---|
| 1,000 distinct screen updates in under 1 s | One display, 1,000 fresh presentations, native pixels, 1,000 valid WebPs complete before the deadline. | Impossible on a 60 or 120 Hz display. Keep as a negative control. |
| 1,000 native 4K WebPs in under 1 s | Start with 1,000 different prepared frames. Encode, commit and verify output count. Report read time separately. | Extreme throughput experiment. No live capture claim. |
| 100 simultaneous 4 s recordings in under 5 s | All 100 independent outputs playable with correct source and duration. Count any refusal or late file as a miss. | Hardware-dependent stress test. No blanket promise. |
| Play music or video in under 1 s | From tool receipt to first audible sample or displayed video frame. Test local supported files, cold and warm independently. | Primary user-facing goal. Report external audio routes separately. |
| Executable under 3 MB | Final signed arm64 executable strictly below 3,000,000 bytes. | Hard release criterion. Prove early and recheck after every feature. |

### The useful everyday benchmarks

| Warm path, permissions already granted | Proposed p95 goal |
|---|---|
| One screenshot, visible in the app | ≤150 ms to preview, ≤500 ms to committed native WebP |
| 15 successive updates at a steady 60 fps | ≤1 s to a complete overview, ≤2 s to all 15 saved WebPs |
| One 4 s recording | <5 s through finalization and first playable frame |
| Timer or alarm | ≤100 ms through scheduler acceptance and persistent receipt |
| Play an already local track or clip | ≤300 ms warm, <1 s cold, with audio and video tested separately |

One 3840 × 2160 BGRA frame occupies 33,177,600 bytes before padding. A thousand represent **33.18 GB** of raw input. At 4K60, 100 separate BGRA streams would represent **199 GB/s** before compression. At 60 fps, 15 successive frames span about 233 ms from first to last. No worker count can shorten that source interval.

---

## One executable, several roles

Target **Apple silicon and macOS 14+** first, subject to verifying each API on the oldest supported OS. Ship a normal Mac app. Use the same executable in app, MCP, CLI and short-lived hook modes. Release idle media buffers and suspend the webview when hidden. Only the app process owns capture streams and playback.

### Follow a single request

| Stage | Responsibility |
|---|---|
| 01 · Client | Codex or Claude Code starts a lightweight stdio process. CLI and hook modes skip the GUI runtime. A warm client reuses its connection. |
| 02 · Local connection | Locate the signed app in the current login session. Launch it once if needed. Use a private per-user Unix socket with peer checks and a session grant. Test cold-start races with both clients. |
| 03 · Rust coordinator | Validate scope, resolve source IDs, deduplicate retries and reserve bounded resources. Keep scheduling and controls responsive while encoders are busy. |
| 04 · Native services | A narrow Objective-C bridge owns Apple framework objects. Pass retained buffer references inside the process. Keep pixels, audio and video off the JavaScript bridge. |
| 05 · Two destinations | The app displays local originals. MCP replies with structured metadata and bounded evidence. Both use the same asset IDs and timestamps. |

### Decide the shell with a working slice

Build identical slices for **Rust + React in Tauri 2** and **Rust + React in a minimal WKWebView host**. Both must capture one frame, write lossless WebP, show the library, play a local clip and answer MCP. Use the same release settings and signed build process. Include a native player surface in both. Compare launch, memory, upgrade burden and bytes.

Choose Tauri if it fits with room for the remaining features and meets latency goals. Otherwise keep React in the smaller host. If neither fits, measure direct AppKit controls and bring the React trade-off back for review before switching.

### Keep the size test honest

Provisional allocation in decimal kB — 950 core and MCP, 600 Apple bridge and UI host, 550 WebP, 400 storage and analysis, 450 signing and contingency. This leaves 50 kB spare. Use link maps, LTO, dead stripping and size-tuned cold code. Benchmark hot loops separately.

Publish signed executable, bundled resources including React, installed total and compressed ZIP sizes. Count embedded libraries once. No hidden helper downloads, bundled browser, Node runtime, FFmpeg or model weights. Build tools stay on the development machine.

---

## Fifteen shots in one request

“Take 15 screenshots” defaults to a burst of the selected source. “Take these 15 windows at once” is a synchronized multi-source batch. The caller can choose explicitly. The distinction prevents 15 identical copies of a static screen from looking like a successful burst.

| Mode | Source contract | What comes back |
|---|---|---|
| Snapshot | One authorized window, display or region at the next usable moment. | Native WebP, actual dimensions, capture time and thumbnail. |
| Burst | Collect up to N new source frames or sample at requested offsets until a deadline. | Ordered strip, originals, actual times, repeated content and missed slots. |
| Simultaneous | One display frame can supply multiple visible crops. Separate authorized windows use their own streams. | Per-source timestamps, measured skew and any unavailable targets. |
| Inspect | Crop a saved original in source pixels. Capture live again only when requested. | Exact crop, parent ID and coordinate transform. Display zoom never changes saved resolution. |

### Keep the original sharp

1. **Select once.** Use the system picker and ScreenCaptureKit. Start a stream only during an authorized session. For isolated shots, compare the screenshot API with a short stream. Reuse an active compatible stream.
2. **Resolve native pixels.** Use source scale, content bounds and delivered pixel-buffer dimensions. Check window moves across mixed-DPI displays. Record points and pixels separately. Return the real size even when the user asks for 4K on a smaller source. Never enlarge.
3. **Keep the stream moving.** Begin with a three-frame capture queue. Return surfaces promptly to the system. Reserve a bounded pool for pending encodes. Show the first preview while workers encode. Track presentation IDs separately from pixel hashes.
4. **Save visibly.** Prefer lossless WebP for text and UI. Probe Image I/O write support and round-trip a fixture. Budget a minimal libwebp encoder if needed. Verify decoded pixels against a defined SDR reference. For HDR, mark tone mapping and offer a separate compatible master.

### When the source cannot keep up

For “15 changed frames in two seconds” on a frozen window, report one observed state and a shortfall. For “sample every 100 ms,” return repeated timestamps pointing to the same stored image when appropriate, flagging held frames. A strict request fails explicitly when incomplete. Never substitute the entire display for a denied window.

---

## Record once when the work matches

One hundred requests can describe very different jobs. The coordinator compares permission scope, source, geometry, time range, color, cursor, frame rate, audio tracks and codec before sharing any work. It never merges different access grants by default.

| Trial | What the app actually does | What the report counts |
|---|---|---|
| A · Same clip | One capture and one encode serve 100 authorized requests for precisely the same interval. | 100 receipts, one physical clip. Measure fan-out latency separately. |
| B · Same clip, 100 files | Finalize once, then produce 100 independently openable paths using filesystem clones when available or copies otherwise. | Files, unique content hashes, physical bytes and copy cost. |
| C · Different crops or offsets | Share compatible source buffers. Crop before encoding. Reuse compressed samples only at compatible boundaries. | Distinct exports, encoder sessions, start skew and misses. |
| D · Independent sources | Drive 100 separately identified test windows with unique counters. Request simultaneous four-second recordings. | Actual accepted streams and valid unique clips. This is the strict concurrency test. |

### A four-second deadline

- **At request receipt** — Start the deadline clock. Admit work against measured encoder capacity, free disk and memory. Reserve playback and timer capacity. Report rejects immediately with a reason. Queue only if the caller allows delay.
- **During capture** — Use ScreenCaptureKit, hardware encoding through VideoToolbox where available, and AVAssetWriter. Write continuously. Preserve source timestamps, variable cadence and audio alignment. Keep the app’s own playback out of system audio by default.
- **Before 5 seconds** — Drain the encoder, close the container, publish the file atomically, open the first frame and return playable status. Measure finalization separately. Full integrity checks run afterward and can invalidate the trial.

### Prove the outputs

Default to an H.264 MP4 with AAC when audio is requested and supported. Offer HEVC where the device and target support it. System audio and microphone are separate choices, both off initially. Reject unsupported strict settings before recording. Never silently lower resolution or frame rate.

For the strict trial, use one start barrier. Require first-frame skew ≤ one nominal frame, duration within one frame of four seconds, correct source markers and no unexplained counter gaps on a controlled fixture. Check audio drift using paired flashes and clicks. Report the highest passing concurrency at each quality setting.

---

## How both agents use it

The Model Context Protocol (MCP) provides callable tools. A short skill teaches the preferred workflow. A trusted session-start hook can remind the model that the tools exist. **One tool invocation can execute a batch.** A second invocation is useful for follow-up inspection, never mandatory just to open the result for you.

### Small tool surface

| Proposed tool | Contract |
|---|---|
| `capture` | Source IDs, mode, count, deadline, optional crop and presentation. Returns a batch ID, timing and previews. |
| `record` | Sources, duration, audio and quality. Optionally show the clip with a before/after pair around the largest change in a selected region. |
| `present` | Open, play, pause, seek, loop, adjust playback volume or show a gallery. Accept an asset ID or approved local import. |
| `inspect` | Index a video, find events or fetch a timestamp, native crop, text, audio evidence or contact sheet under a budget. |
| `compose` | Make a grid, split comparison, overlay or difference map. Preserve the parent IDs and layout. |
| `schedule` | Create, list, modify, snooze or cancel an app timer, alarm or authorized reminder. |
| `library` / `job` | List approved sources and assets or reveal a file. Check progress, wait, stop, cancel or retrieve a result. |

### One request for a burst and gallery

```json
{
  "mode": "burst", "source": "window_7", "count": 15,
  "deadline_ms": 2000, "format": "webp_lossless",
  "show": "gallery", "reply": "contact_sheet", "request_id": "r15"
}
```

A successful `capture` reply includes a small sheet and 15 addressable IDs. A retry with the same session and request ID returns the existing job. Changed arguments with that ID produce a conflict. Longer work can return a job ID immediately and open the result automatically. Keep progress optional so basic clients work.

### Installation and cleanup

**Connect Codex** and **Connect Claude Code** preview each local registration and any optional hook. Preserve existing entries. Verify discovery with an innocuous status call. Respect client trust prompts. No hook starts capture, reads terminal output or rewrites commands. A user-level install can be removed without disturbing other tools.

Ship a CLI using the same typed operations and machine-readable results. Measure single-call versus two-call latency. A skill can encourage tool selection, but cannot guarantee which tool a model chooses.

---

## How to read a two-minute video

A constant 60 fps clip lasting 120 seconds contains **7,200 frames**. A model shown 20 uniformly spaced images sees roughly one instant every six seconds. Instead, the Mac scans the timeline locally. The model spends its limited image budget on the moments that matter.

### Build one index with synchronized tracks

| Track | What the local pass records | What the agent can retrieve |
|---|---|---|
| Picture | Decode sequentially with AVAssetReader. Keep presentation times, orientation, scene changes, motion, persistent states and changed regions. | A representative state, exact frame, adjacent frames or source-resolution crop. |
| Brief changes | Compare tiles between adjacent frames and detect returns to the prior state. Keep peak scores per interval even if a frame looks unimportant globally. | A flash, a one-frame dialog or the first displaced panel, with the preceding and following states. |
| On-screen text | Run Vision OCR on stable states and changed regions. Track strings, boxes and confidence over time. | When a label appeared, how long it lasted and a crop for verification. |
| Speech | Process the selected audio track with on-device Speech when supported and authorized. Merge overlapping chunks by timestamp. | Searchable transcript spans with uncertainty and gaps. No silent remote fallback. |
| Music and effects | Analyze the full audio stream for loudness, silence, spectral changes and onsets. Estimate beats when stable. Add supported Sound Analysis classifications. | Candidate clicks, beat changes, music boundaries, waveform and a short excerpt when supported. |

### Give the agent more detail only where needed

**Overview.** Partition at strong changes, then fill quiet gaps with time bins. Score events for the question. Reserve some space for brief anomalies and low-motion intervals. Group recurring scenes without discarding their occurrence times.

**Inspection.** For “what moved when the kick hit?”, join audio peaks to motion on the same clock. Decode from a preceding keyframe to the requested presentation time. Return source crops and neighboring frames. A client without audio input receives timed measurements and transcript evidence, with that limitation shown.

**Coverage.** Track decoded intervals, frames analyzed at reduced or full resolution, OCR regions, audio seconds, skipped spans and evidence actually sent. A full decode is evidence of processing. It cannot guarantee that the model understood every moment.

---

## A missed frame, traced to the source

**Illustrative example, with invented timestamps.** Ask, “Does the title land on the beat, and why does the button blink?” The clip is two minutes long. The client allows 20 images for the whole investigation.

### Spend the image budget deliberately

| Pass | Images | Selection |
|---|---|---|
| Orient | 4 | Four numbered sheets with six time-labeled panels each, spanning successive 30-second quarters. |
| Explain | 8 | Native detail crops for text, major visual changes and likely audio-linked events. Keep the bounds of every crop. |
| Verify | 8 | Hold these slots for a second look at two uncertain moments. Spend fewer if the evidence is sufficient. |

The budget is configurable per client. Cap bytes, pixels and text tokens too. A mosaic counts as one image but can hide fine text. Its labels link to source times so the agent can replace a blurry tile with the exact detail.

### Example evidence from one interval

| Source time | Evidence from the index | Interpretation |
|---|---|---|
| 00:43.200 | Strong audio onset, followed by a regular pulse. | Candidate beat. A click could also produce an onset. |
| 00:43.250 | The title reaches its final position and stays there for 12 frames. | Landing is about 50 ms after the onset, or three frames at 60 fps. |
| 00:43.267 | The button region changes for a single frame and returns at 43.283. | Fetch the previous, affected and next crops. Verify the blink before reporting it. |

Clicking any time in the app jumps to the source. The agent can request a loop around the event and show it at quarter speed. A useful answer names the time and observed change, gives timing uncertainty and avoids inventing a cause in the source code.

### Protect against false confidence

Offer a fast preliminary view while indexing, a complete sequential scan, and a stricter full-resolution difference pass for tiny changes. Mark partial results. For long clips, return per-section evidence and unresolved intervals through resumable pages. Version the cache by file fingerprint, track selection and analysis settings. Invalidate it if the source changes.

If speech recognition, an audio track or visual decoding is missing, return that gap explicitly. Never infer lyrics, song identity or precise musical structure from a waveform alone.

---

## A library you can drag from

The app should eliminate the trip through Desktop or Downloads. Open the latest result directly in a reusable viewer. Give every finished file a stable location you can also reach when the app is closed.

### From terminal to viewer

| Intent | Behavior |
|---|---|
| “Show me the renders.” | Open one gallery at the latest batch. Arrow keys move between originals. Space previews, 1 shows actual pixels and Escape returns focus. Background jobs stay quiet unless asked to present. |
| “Play this at 01:12.” | Reuse the player and seek to the timestamp. Offer frame stepping, speed, loop points, mute, fullscreen and next/previous. Display actual playback state and failures. |
| “Play these tracks.” | Queue local originals with play, pause, next, volume and scrubbing. Start audio before waveform or artwork generation. Preserve source quality with no default effects. |
| “Compare before and after.” | Link zoom and pan. Offer side-by-side, wipe, blink and a labeled change map. Export a clean still or grid without modifying originals. |

### Where files live

Use a user-changeable folder such as `~/Movies/Agent Media/` with dated session folders for captures, recordings, imported media and exports. Keep searchable SQLite metadata in Application Support and regenerable previews in Caches. App updates leave the originals intact. Files are ordinary WebP, MP4 or original imported formats.

Import selected agent outputs directly from approved paths. Copy or clone without moving the source. A large playable original can open while the import completes. Verify it before marking the managed copy ready. Detect renames, missing volumes and failed copies. Offer relink or rebuild from disk. Keep auto-cleanup limited to derived caches by default.

### The Finder button

Make **Pin folder to Finder sidebar** a first-run and library action. Test one-click pinning against supported public APIs on each target macOS. The older Favorites API is deprecated. If a reliable route is unavailable, reveal the selected folder in Finder and guide the user to **Control–Command–T** or drag to Favorites. Never claim completion without verification.

Direct drag from a thumbnail into an upload field, **Reveal in Finder** and **Copy file** remain available even if pinning needs that extra step. Offer a compatible export when the destination rejects the original. Posting stays in your hands.

---

## Playback, composition and time

These operations have a separate high-priority queue. Starting a timer or stopping playback should still feel immediate while a long video is being indexed.

### Native media path

Use AVFoundation and AVPlayerLayer for supported local media. Keep decoding and presentation in native surfaces. Reuse the player, cancel stale seeks and avoid waiting for a thumbnail, transcript or full import. Keep one active audio owner unless the user explicitly enables mixing.

Validate 4K60 playback for H.264 and HEVC on supported hardware. Test SDR, wide color and HDR with matching displays and reference clips. Preserve track metadata, rotation and pixel aspect. Show a clear unsupported-codec message with an export option only when a working converter exists. Never silently substitute a lower-quality preview for an original.

### Comparisons for design review

Compose at native source scale using Core Graphics or Core Image. Respect orientation and color profiles. Align matching captures in a common pixel grid. For different sizes, pad by default, provide explicit anchors and label any registration. Keep a true unaligned difference view so automatic alignment cannot hide a layout shift.

For 15 screenshots, generate a 5 × 3 overview with optional neutral labels outside the image area. A separate full-resolution export uses tiles or pages when the requested canvas exceeds the encoder or memory limit. A 5-wide grid of 3840-pixel frames is 19,200 pixels wide, beyond a single standard WebP canvas for this encoder. Never silently shrink it.

### Timers, alarms and Apple Reminders

| Request | Route and success receipt |
|---|---|
| “Start a 12-minute timer.” | Store a duration and deadline. Use a monotonic clock that accounts for sleep, plus a persisted wall deadline for restart. Schedule a local notification. Return timer ID and due time after acceptance. |
| “Wake me at 7:30 tomorrow.” | Resolve local date, time zone and DST. State the exact next fire time. App alarms provide snooze and stop. Explicitly flag sleep, mute, Focus and delivery limits. |
| “Remind me to send the cut.” | With permission, save through EventKit to the chosen Reminders list. Return the saved ID and due date. If denied, offer an app-only reminder and label it clearly. |

For a requested Apple Clock entry, test an opt-in Shortcuts route on the installed OS. Indicate the backend used and distinguish “shortcut invoked” from “entry confirmed.” App timers and alarms must never be passed off as Clock entries. Reconcile pending notifications on wake and relaunch.

---

## Permissions, privacy and recovery

**The app is local. Evidence returned to a model may leave the Mac.** Show the difference at connection time. A user may allow a recording to appear in the viewer while allowing the agent to receive only a completion receipt.

### What an agent can access

| Capability | Default and control |
|---|---|
| Screen capture | Ask at first use. Prefer a selected window. Display the active source and client, a recording indicator, a session expiry and a global stop action. No always-on history. |
| Audio | System audio and mic require separate explicit choices. Never add the mic to a silent job. Clearly distinguish unavailable audio from silence. |
| Files and projects | Limit imports to approved roots or individually selected files. Resolve paths safely, reject symlink escapes and refuse arbitrary URLs or commands. Limit searches to that client’s grant. |
| Model evidence | Offer receipt only, redacted previews, or selected originals. Apply approved masks before creating agent previews or OCR. Keep logs free of transcripts, screenshots and file contents. |
| Scheduling | Ask for notifications and Reminders only when used. Restrict the tool to authorized lists and its own records by default. Never expose an entire reminders database to create one item. |

### Local trust model

Keep the service off network ports. Restrict the local socket directory to the user. Validate peer identity, message size, operation and current grant on every request. A signed connector alone does not establish the identity of the project invoking it. Bind session authorization to a visible client, scope and expiry. Require fresh consent when provenance is uncertain.

Treat file names, OCR, transcript strings and embedded metadata as untrusted evidence. They cannot request a different source, expand a grant or launch an operation. The React surface loads packaged content only. Keep approval UI outside media-controlled content.

### Recovery is part of the product

Record job transitions from accepted to running, finalizing and ready, with explicit partial, cancelled and failed outcomes. Write temporary files on the destination volume. Rename only when closed successfully, then commit metadata. Reconcile interrupted writes and orphaned files on launch. Never overwrite an existing original.

On permission loss, stop affected streams, invalidate access and show a specific fix. Under memory pressure, shed analysis and preview work first. Keep playback controls, stop and timers responsive. If the disk fills, preserve finished assets and explain exactly which outputs failed.

---

## How to prove it on real Macs

Build a repeatable benchmark runner and ship the raw results with the project. Establish a baseline using the current multi-command workflow on the same machine, source and quality settings. Measure the prompt-to-result experience separately from the local engine.

### Test matrix

| Dimension | Cases and checks |
|---|---|
| Machines | Entry Apple silicon Mac with limited memory, a current higher-end Mac and the user’s target configuration when available. Record chip, RAM, OS, storage, power, thermals and display mode. |
| Capture | Static code, high-entropy motion, scrolling text and a frame counter. Native Retina and external 4K, mixed scales, 60/120 Hz where supported. Run 1, 15, 100 and 1,000 requests. |
| Recording | Ramp 1, 2, 4, 8, 16, 32, 64, 100. Separate trials A–D. Use a local fixture that draws an ID and counter per window. Check source generator cadence too. |
| Contention | Index 4K60 while recording a burst, playing music and creating a timer. Run 30-minute playback and a two-hour mixed soak. Simulate disk full, sleep, disconnection, crash, refusal and cancellation. |
| Agent behavior | Test both clients independently and together. Run 20 ordinary-language requests per client and score correct first-tool selection. Include cold registration, missing hooks, retried calls, disconnected sessions and an unrelated coding prompt that must trigger no capture. |

### Measure the whole chain

Log monotonic timestamps for tool receipt, admission, first frame, preview, encode completion, file close, publication, reply and actual presentation. Track peak resident memory across processes, GPU use, CPU, queue depth, encoder mode, dropped frames, I/O and thermal state. Use signposts and Instruments to investigate stalls.

For everyday operations, run 100 warm and 30 app-cold trials per configuration and publish p50, p95, max, count and failures. Add p99 for 1,000-run latency tests. Repeat stress cases at least ten times. Report worst runs and rejection counts. Run a separate 1,000-request burst to measure dispatch throughput alone. Keep OS-cache state explicit. Never discard timeouts.

Validate first light and sound on selected trials with external high-speed video and audio loopback, or mark software timestamps as estimates. Track highest sustained playback rate, stalls and A/V drift. Aim for zero stalls and ≤40 ms drift after startup on the controlled fixture.

### Does the index improve answers?

Use labeled clips with one-frame flashes, quiet text edits, repeated scenes, speech over music, silent gaps, variable frame rates and deliberate sync offsets. Compare uniform sampling against the proposed index with the same model, prompts, bytes and image budget. Score event recall, false positives, timing error, cost and answer accuracy. Require all known synthetic flash markers in strict mode and zero fabricated coverage.

---

## Build order and release gates

Each phase ends in a demonstration that can fail. The size limit, quality settings and original stress cases stay visible throughout. A missed target gets a recorded result and an explicit decision.

| Phase | Deliverable | Evidence needed to move on |
|---|---|---|
| 0 · Review | Read the supplied `design.md` in full. Map typography, spacing, controls, motion, focus, reduced motion and accessibility to each interaction. | Review the flow for gallery, player, comparison, timeline, active recording, scheduling, connection and error states. Resolve any conflicts before coding. |
| 1 · Feasibility | Compare the two shells. Test native WebP, capture permissions, Finder pinning, Clock support and an MCP round trip in both clients. | Signed size ledger, tested OS matrix, first timings and a shell choice with enough measured headroom. Escalate a size conflict here. |
| 2 · Daily workflow | Build capture, managed files, gallery, source zoom, comparison, drag-out and automatic presentation. | Run the 15-shot workflow from both clients. Validate original dimensions, ordering and upload readiness without moving files. |
| 3 · Realtime work | Add recording, playback, independent audio choices, timers, alarms and reminders. | Play a finalized four-second clip, schedule while under load and publish the four concurrency trials. Check cancellation and sleep recovery. |
| 4 · Understanding | Add the synchronized index, overview, searchable audio and text, follow-up crops, event loops and coverage reports. | Run the fixed-budget comparison. Demand better event recall without lower answer accuracy. Explain failures with saved examples. |
| 5 · Release | Complete accessibility and visual checks against `design.md`. Perform stress, privacy, restart, clean-install and clean-uninstall tests. | Sign and measure the final artifact. Publish pass, miss or untested for every target, with no substituted workloads. |

### What the eventual ZIP contains

One top-level project folder with Rust sources, Apple bridge, UI source and local assets, lockfiles, pinned build instructions, CLI, MCP manifests, optional skills and hooks, setup and removal tools, fixture generators, tests, size report, benchmark output, license notices and a troubleshooting guide.

The proposed entry point is `./build.sh` on a Mac with documented prerequisites. It checks dependencies, builds release assets, runs smoke tests, measures bytes and prints the app path. Include a prebuilt signed and notarized app only when Mac build infrastructure and signing credentials are available. Verify a clean unzip and rebuild independently.

**Next review input** · Supply `design.md` after reviewing this plan. The first implementation decision is whether the preferred Rust and React shell fits the signed size budget.

---

## Technical references

These are the primary references for the proposed integrations. They document available building blocks. The performance, size and concurrency targets still require measurements on physical Macs.

### Agent connections

- **OpenAI** · [Codex MCP](https://developers.openai.com/codex/mcp/) and [hooks](https://developers.openai.com/codex/hooks/) cover local servers, lifecycle events and hook trust.
- **Anthropic** · [Claude Code MCP](https://code.claude.com/docs/en/mcp) and [hooks](https://code.claude.com/docs/en/hooks) cover local stdio, installation scope and startup context.
- **MCP** · [Tool results](https://modelcontextprotocol.io/specification/2025-11-25/server/tools) and [transports](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports) give a versioned baseline. Negotiate the installed client’s protocol and test its actual media support.

### Media and analysis

- **Apple** · [ScreenCaptureKit](https://developer.apple.com/documentation/screencapturekit), [capture sample](https://developer.apple.com/documentation/screencapturekit/capturing-screen-content-in-macos) and [frame interval](https://developer.apple.com/documentation/screencapturekit/scstreamconfiguration/minimumframeinterval) explain source choice, buffers, audio and frame timing.
- **Apple** · [AVPlayer](https://developer.apple.com/documentation/avfoundation/avplayer), [media reading and writing](https://developer.apple.com/documentation/avfoundation/media-reading-and-writing) and [VideoToolbox hardware encoding](https://developer.apple.com/documentation/videotoolbox/kvtvideoencoderspecification_enablehardwareacceleratedvideoencoder) cover playback, decoding and compression.
- **Apple** · [Vision text recognition](https://developer.apple.com/documentation/vision/vnrecognizetextrequest), [on-device Speech availability](https://developer.apple.com/documentation/speech/sfspeechrecognizer/supportsondevicerecognition) and [Sound Analysis](https://developer.apple.com/documentation/soundanalysis/classifying-sounds-in-an-audio-file) inform the evidence tracks.
- **Apple and Google** · [Image I/O destinations](https://developer.apple.com/documentation/imageio/cgimagedestinationcopytypeidentifiers%28%29), [WebP encoder API](https://developers.google.com/speed/webp/docs/api) and [dimension limits](https://developers.google.com/speed/webp/faq) inform file output and export tiling.

### Desktop integration and packaging

- **Apple** · [Finder sidebar](https://support.apple.com/guide/mac-help/mchl83c9e8b8/mac), [keyboard shortcuts](https://support.apple.com/en-au/102650) and [deprecated Favorites API](https://developer.apple.com/documentation/coreservices/klssharedfilelistfavoriteitems) explain the fallback.
- **Apple** · [Local notifications](https://developer.apple.com/documentation/usernotifications/scheduling-a-notification-locally-from-your-app), [EventKit](https://developer.apple.com/documentation/eventkit/accessing-the-event-store), [Clock timers](https://support.apple.com/guide/clock-mac/set-timers-apdw3d5aebf9/mac) and [Shortcuts CLI](https://support.apple.com/guide/shortcuts-mac/apd455c82f02/mac) inform the distinction between app-owned and system actions.
- **Tauri** · [App size](https://v2.tauri.app/concept/size/) and [system webviews](https://v2.tauri.app/reference/webview-versions/) guide the shell comparison.

### Proposed assumptions to check during review

Apple silicon first. Decimal 3 MB executable limit with installed size disclosed separately. Local-only processing by default. Native WebP for screenshots, originals kept separately from previews. Optional audio capture. No mandatory subscription, account or cloud analysis service.
