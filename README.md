<p align="center">
  <img src="logo.svg" width="112" height="112" alt="Mars">
</p>

<h1 align="center">Mars</h1>

<p align="center">
  Screen capture for AI agents.<br>
  Ask Codex or Claude Code to see your screen, inspect a recording, or show you the result.
</p>

<p align="center">
  <a href="https://duggal1.github.io/mars/">Website</a> ·
  <a href="https://github.com/duggal1/mars/releases/latest">Downloads</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#performance">Benchmarks</a>
</p>

## What is Mars?

Mars is a local [Model Context Protocol](https://modelcontextprotocol.io/) server. It gives an agent a way to capture the screen and return the image in the same conversation. On macOS it can also record a window, record a website in a hidden browser, compare frames, inspect audio, and open the result in a native player.

> Record the checkout window for ten seconds. Find the frame where the total changes and show me the before and after.

The Mac host can start in the background. A capture stays out of your way until you ask to see it. The media library stays on your computer. Images, audio excerpts and text returned to an agent can be sent to its model provider.

### Record a website without touching the screen

> Record recent.design for twenty seconds while it scrolls.

```json
{"url":"https://recent.design","seconds":20,"scroll":true}
```

For authenticated pages supply authorized cookies as ["session=value"] before navigation and wait_for a visible signed-in CSS selector (wait_timeout_ms defaults to 30000). Never copy a personal profile. For full-length screenshots use full_page:true and scale:1. For parallel pages pass urls instead of url (1–32, four at once, same origin with cookies), show:false. Check indexed items and errors. If the MCP schema is stale, pipe the same JSON to `mars capture -` over stdin to keep cookies out of shell arguments.

Pass `url` to `record` or `capture`. Mars loads the page in its own headless Chrome and saves the result to your library. You see no window, tab, focus change or pointer movement, and your own browser is never used. macOS Screen Recording permission is not required.

- **Needs** Google Chrome on the Mac, and **Headless web recording** switched on for the agent in **Agents**.
- **Defaults** to 1440 × 900 at Retina density. Set `width`, `height` and `scale` for other layouts.
- **Private.** Each job gets a temporary profile that is deleted afterwards, and starts logged out unless you supply cookies. Only `http` and `https` addresses work, including localhost. Downloads are blocked.
- **Limits.** Independent jobs can run concurrently. `capture` accepts `count` from 1 to 1,000 and reuses one hidden page for the burst. `deadline_ms` includes startup, loading and capture; completed frames are returned even if a later frame fails. There is no page audio yet, and some sites block headless browsers.

Connecting an agent also installs a hook that stops shell commands which would open, scroll or type into your browser. It prevents mistakes. It is not a security boundary.

## Downloads

| Platform | Edition | Requirements |
| --- | --- | --- |
| [macOS ↓](https://github.com/duggal1/mars/releases/latest/download/Mars-macOS-arm64.zip) | Native app, CLI and all nine MCP tools | Apple silicon, macOS 14+ |
| [Windows ↓](https://github.com/duggal1/mars/releases/latest/download/Mars-Windows-x64.zip) | Screenshot CLI and three MCP tools | x64 desktop, Windows PowerShell |
| [Linux ↓](https://github.com/duggal1/mars/releases/latest/download/Mars-Linux-x64.tar.gz) | Screenshot CLI and three MCP tools | x64 desktop, scrot on X11 or grim on supported Wayland compositors, xdg-open |

[Release checksums](https://github.com/duggal1/mars/releases/latest/download/SHA256SUMS)

## Quick start

### macOS

1. Paste this in Terminal. It installs the latest release, or updates the copy you have, without an administrator password or a macOS warning.

   ```sh
   curl -fsSL https://duggal1.github.io/mars/install.sh | bash
   ```

   The [script](web/public/install.sh) checks the download's checksum and that it was signed with the Mars release key.
2. Open **Agents**, select Codex or Claude Code and choose the capabilities you want to share. Click **Authorize & Connect**. Install the relevant agent CLI first.
3. Allow Screen Recording in macOS when prompted. Restart the selected client and ask it to capture a window.

**Prefer the zip?** Move **Mars.app** to Applications and open it. Mars is signed with its own free key and is not notarized by Apple, so macOS blocks the first launch of a browser download. Open System Settings, Privacy & Security, and choose **Open Anyway**. You only do this once.

![Illustrated Agents view with capture, recording and playback selected](docs/readme/agents.svg)

The macOS permission belongs to the app. The grant inside Mars belongs to an agent. You need both to capture the screen. You can revoke access from **Agents**.

<details>
<summary>Build from source and use the Mac CLI</summary>

Install Xcode Command Line Tools, Rust and WebP. The installer can use Homebrew to install missing Rust and WebP dependencies.

```sh
git clone https://github.com/duggal1/mars.git
cd mars
./install.sh
```

This installs the app in ~/Applications, or updates the copy in /Applications if you have one, and puts the launcher in ~/.local/bin. It does not open Mars unless you pass `--open`. Keep a single installed copy. Run `./build.sh` instead to build and test without installing.

```sh
mars doctor
mars library '{"action":"sources"}'
mars capture '{"count":15,"show":false}'
mars record '{"seconds":4,"system_audio":false}'
mars record '{"url":"https://example.com","seconds":20,"scroll":true}'
mars play ./demo.mp4
mars permissions
```

Use the returned job ID with the job tool to check a recording. To disconnect the clients, run `mars remove codex claude`. The media library is retained.

</details>

### Windows and Linux

Extract the archive and run the executable in a desktop session. Use `./mars` on Linux or `.\mars.exe` in PowerShell. The portable edition stores screenshots in the Mars folder under Pictures. It uses the primary screen on Windows and the desktop capture tool on Linux.

```sh
mars capture
mars library
mars present mars-123.png
```

Replace the example ID with one from your library. To give a trusted MCP client screenshot access, set its stdio command to the full executable path and pass the following arguments.

```json
["mcp", "--allow-screen"]
```

The flag enables capture for that server process. Remove the server entry and stop the process to withdraw access. Portable builds have no Mac grant manager, recorder or embedded player.

## How it works

| Tool | What the agent gets |
| --- | --- |
| **capture** | A screenshot. On Mac, request a window, a display or a burst of up to 1,000 frames. |
| **library** | Saved media IDs. On Mac, discover capture sources and search the catalog. |
| **rename** | Short, clear file names, for any number of files in one call. On Mac. |
| **present** | Open a result. On Mac, play, pause, seek or loop media. |
| **record** | A background job for H.264 video of a window, a display or a web page. System audio is opt-in. |
| **inspect** | A timeline, overview, exact frame, crop, OCR or short audio excerpt. |
| **compose** | A grid, split view, overlay or difference image. |
| **schedule** | Timers, alarms and reminders. |
| **job** | Status, progress and cancellation for background work. |

The first three tools are available on every platform. [Mac schemas](integration/tools.json) · [Portable schemas](integration/portable.json)

### Clean up the library

Choose **Filter** to show the checkboxes. Click a file to pick it, or use **Select All** (⌘A) for everything that matches the current tab and search. Shift-click picks a range. **Done** or Escape hides the checkboxes again. **Delete**, or the Delete key, moves the files to the macOS Trash after you confirm, so you can still restore them in Finder. Agents cannot delete media.

### Preview on a device

Open an image or a video and choose **Phone**, **Tablet** or **Desktop** under it. Mars frames the file, turns the device to match its shape, and lets you scroll a long page. **Rotate** turns it the other way. The frame shows the pixels you captured. To see a site's real mobile layout, capture it at phone size first, for example `width` 390 and `height` 844.

### What changed on screen?

In **Library**, select two images in before/after order and choose **Compare**. Drag the divider or use the arrow keys. Home and End reveal either original. **Focus change** frames the changed pixels. **Difference** isolates the visual changes. **Save diff** writes a separate image to the library.

Mac captures save a full lossless image. By default the agent gets a preview. To compare a single screenshot against an earlier one, pass its image ID as `compare_to` on the same source.

```json
{"source":"window:123","compare_to":"previous-image-id","show":false}
```

Mars returns `diff.changed`, the changed pixel count and, for changes, a top-left bounding rectangle in native pixels. MCP sends only that crop. Unchanged screens send no image. A resize counts the whole new frame as changed. Set `show: true` to open the comparison in Mars. The default stays headless. Comparisons require screen capture, media library and image composition grants. Use `compose` with `mode: "diff"` to save a separate difference image.

## Architecture

![Mac architecture from the MCP client through Rust and the host to capture, storage and playback](docs/readme/architecture.svg)

**One host owns the Mac session.** Each client starts a Rust stdio process. The [protocol layer](src/protocol.rs) dispatches JSON-RPC requests, checks argument types and allows up to 16 tool calls in flight per connection. The [Mac bridge](src/macos.rs) connects to a per-user Unix socket and starts the host in the background if necessary. The native host checks the peer, evaluates the [client grant](native/Policy.inc), and routes the operation. A stable request ID lets the host recognize a retry.

**Updates do not disconnect agents.** From 0.3.1, an open session notices that Mars was replaced and passes each call to the installed version with the same credential. New tools appear in clients that support tool list changes. [The update test](tests/update.py) replaces Mars underneath a live session.

**Capture has a bounded memory budget.** [ScreenCaptureKit](native/Capture.inc) provides pixel buffers. Opaque displays can go directly from BGRA into lossless WebP. For window screenshots the compositor converts to sRGB and Mars restores straight alpha before encoding. Per-stream and global semaphores limit outstanding work. When capacity runs out, the stream counts dropped frames. On a static screen, fewer distinct frames may arrive before the deadline.

**Web pages never reach the screen.** [The hidden browser](native/Browser.inc) is the installed Chrome, controlled over an inherited pipe with no debugging port. Frames decode in parallel and are encoded in order. Chrome exits when its pipe closes, even if Mars is force quit, and the next launch removes any leftover profile.

**Media files and metadata have different lifetimes.** [The library](native/Library.inc) writes media under `~/Movies/Mars/YYYY-MM-DD/` before adding a row to SQLite. The catalog uses write-ahead logging. [Analysis](native/Analysis.inc) decodes frames, samples luminance on a 160 × 90 grid and records change events. Vision runs OCR on up to 16 high-change moments. An agent can request the original frame when a small detail matters.

**Presentation is explicit.** Capture, recording and composition default to hidden for external callers. [The host](native/Host.inc) loads the WebKit interface when there is something to show. AVPlayer reuses an unchanged local item on replay. During scrubbing, Mars keeps the latest pending target and skips intermediate requests. The portable [Rust implementation](src/portable.rs) shares the MCP transport and delegates capture and viewing to the desktop.

## Performance

**Apple M1 · 8 GB RAM** · [Method, sample counts and raw JSON](benchmarks/README.md)

| Native operation | Before | After |
| --- | ---: | ---: |
| Recorded window frame to saved WebP and preview | 108.74 ms | 78.49 ms |
| Compose and save difference image | 209.22 ms | 146.42 ms |
| Replay to decoded frame, 1080p60 | 210.89 ms | 173.36 ms |
| Replay to decoded frame, 4K30 | 236.87 ms | 210.42 ms |
| Different 4K crops at one timestamp, with OCR | 464.72 ms | 12.64 ms |
| Identical 4K inspect request, warm cache | 480.78 ms | 0.55 ms |
| New 4K timestamps, with OCR | 305.44 ms | 336.13 ms |

These medians exclude MCP transport. Window processing starts with captured pixels. Gains above 100× apply only to cache hits. New 4K timestamps were slower in this run.

### Earlier development runs

| Measurement | Result | Scope |
| --- | ---: | --- |
| Cold screenshot | 644 ms | Includes headless startup |
| Warm screenshot | ~165 ms | One CLI request |
| 15-frame burst | 579 ms | One request |
| 100-frame burst | 5.7 s | 100 frames returned |
| Lossless WebP encode | 89 ms | One 2880 × 1800 frame, previously 4,401 ms |
| 50 concurrent screenshots | 0.75 s | 50 successful replies. Unique files were not counted. |
| 50 video frame crops | 3.2 s | 50 completed |
| 50 library queries | 0.21 s | 50 completed, median 36 ms |
| 20 image compositions | 3.67 s | 20 completed |
| 50 simultaneous recordings | 14 accepted | 24 completed with retries in a separate run |

The historical **3.3×** compares 50 concurrent CLI calls per side. Apple’s `screencapture` ran once per PNG and succeeded 44/50 times in 2.51 s. Mars returned 50/50 in 0.75 s including WebP saves and SQLite indexing. Calls can share frames. It was never a direct ScreenCaptureKit benchmark. [Full methodology](benchmarks/README.md#what-the-33-figure-measured)

A single 50-frame burst took 4.05 s with zero drops. Video recording is memory intensive. Run smaller groups on an 8 GB machine.

| Footprint | Measured |
| --- | ---: |
| Signed Mac executable | 934,992 bytes |
| Full Mac app bundle | 4,103,855 bytes |
| Codex MCP process | 2.8 MiB |
| Separate Mac host | 48.2 MiB |

The size figures are from the optimized signed build. The memory figures are earlier physical footprint snapshots from vmmap. The bridge alone does not represent the full application. [Benchmark runner](tests/bench.py) · [Verification notes](docs/verification.md)

## Development

- **Mac** — `./build.sh` compiles the native host, runs tests, signs the bundle and checks the executable size.
- **Web capture** — `./tests/web.sh` records a local page at 2880 × 1800 in a hidden browser. It needs Chrome and fails below 45 fps.
- **Windows and Linux** — `cargo test --locked --release` then `cargo build --locked --release`.
- **Documentation** — `python3 scripts/readme.py` regenerates the illustrations and copies the original logo unchanged.
- **Website** — `cd web && npm ci && npm run dev`. The production build is static. It also writes `llms-full.txt`, a plain-text copy of this README and the benchmark notes for agents.

[Build workflow](.github/workflows/release.yml) · [Third-party notices](NOTICE.md)

## License

Mars is open source under the [GNU Affero General Public License v3.0](LICENSE) (`AGPL-3.0-only`). Copyright (C) 2026 harshit duggal.

You can use, study, change and share it, including commercially. If you distribute Mars or a modified version, you must provide the complete source under the same license. The same applies if you let people use a modified version over a network. It comes with no warranty.

[Third-party components](NOTICE.md) keep their own licenses.
