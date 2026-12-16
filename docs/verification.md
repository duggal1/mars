# Verification record

This record separates historical fixtures from current platform checks. The Apple silicon build is signed locally and is not notarized.

## Completed in Linux

- Compiled and ran the C image and signal tests. They check alpha conversion, odd edge tiles, audio RMS, identical frames and a synthetic flash sequence. The test identified all 75 inserted impulses on 7,200 already sampled 160 × 90 planes. No claim is made about spotting a one-pixel event before downsampling.
- Ran the lossless WebP benchmark with 4 workers on x86-64 Linux. **1,000 distinct 3840 × 2160 images took 48.969 seconds**, 20.42 images/s, 1,006,910 bytes of compressed output in aggregate. Every pixel matched after decoding. The simple repeated background and changing binary counter compress especially well. Work includes fixture changes, encoding, decoding and comparison. Screen acquisition, file writes and app dispatch are excluded. The one-second objective was missed.
- Parsed the shell entry points, combined frontend and tool schemas. Checked eight tool names against native routes. Loaded the React runtime and checked the bundled renderer against design.md.
- Rendered first-run layouts in an offscreen Qt Chromium browser at 1440, 1024 and 390 pixels. Checked individual deselection and Select All, terminal command changes, empty library, timer form, recording setup and a 1,000-item gallery with long names. The test used an in-memory bridge, compatibility translations for old Chromium's JS syntax and flex spacing, and no live brand artwork. It does not certify macOS WebKit behavior.
- The design source scans found one false positive. React DOM includes a query selector for existing radio inputs. Mars draws its own segmented controls and checkboxes with buttons. The production runtime is unmodified in this regard.

## Mac checks

The local Apple silicon build passed its Rust tests, isolated client setup and removal tests, MCP handshakes for both clients, and codesign verification. The interactive scenarios below remain a manual checklist.

Run the following in a clean checkout on Apple silicon.

1. Run `./build.sh` and read `build/size.txt`. Ensure the executable is below 3,000,000 bytes. Verify that the separate installed size includes the local React runtime, icon and fonts.
2. Close the build copy. Run `./install.sh`, open Agents, toggle each checkbox with Space, copy the command and connect. Start fresh sessions in the selected clients. Review any trust prompts and call `library` from each. Test denial, retry and revocation. Check the native file picker, drag-out, Finder selection and custom window actions.
3. Record a moving, numbered window. Compare actual native pixel sizes against its backing scale. Verify clips in a second player. Test silent, system audio, 4K60, a window spanning two displays, and a static screen. Grant access only to test sources.
4. Index a known two-minute clip. Compare timestamps against source counters, an injected flash and an audio click. Try speech on a supported locale. Check failure states with a silent clip, an unsupported file and offline speech unavailable. Check the file table after a relaunch.
5. Test VoiceOver, full keyboard navigation, contrast, reduced motion, transparency, first-launch permissions, notification delivery with Focus, reconnection, full disk and cancellation. External first-light or audio loopback is still needed for end-to-end playback measurements.

## Headless web capture

Run `./tests/web.sh` on Apple silicon with Google Chrome installed. It drives the production code with a temporary library and a local page. On an M1 with 8 GB, a scrolling 20-second recording at 2880 × 1800 averaged 58 to 59 fps with no dropped frames. CI runs a shorter version without the speed requirement. Heavy sites are limited by how fast Chrome draws them: recent.design, which plays many videos while scrolling, averaged 36 fps with no dropped frames.

It checks exact sizes, duration, colors, rejected addresses and arguments, agent permissions, stopping early, a browser crash, a Mars force quit and leftover processes or profiles. It also samples the screen throughout and fails if the hidden browser becomes frontmost or shows a window.

These still need a person: approving **Headless web recording** in Agents, and confirming in a live Claude Code and Codex session that the hook blocks `open https://example.com`. The Codex reply format was checked against the installed binary, not in a live session.

## Stress commands

These commands create real files. Use non-sensitive content and check available space first. The Python runner uses only the standard library. It is optional, and is never part of Mars.

```sh
make stress
mars library '{"action":"sources"}'
python3 tests/bench.py burst --count 15 --runs 10
python3 tests/bench.py burst --count 1000 --deadline-ms 1000
python3 tests/bench.py record --source window:123 --source window:456
python3 tests/bench.py list --runs 100
```

Substitute IDs from the current session. Repeat the record trial with 1, 2, 4, 8, 16, 32, 64 and up to 100 distinct sources. Look at start skew, duration, drops and playable counts. Work that exceeds the capture memory budget can be rejected. The five-second criterion requires all requested files. Use different visible reference counters and independently validate file contents. No duplicated recording counts as an independent encoder. CLI elapsed times include approval and polling. The service time starts after approval and excludes client startup.
