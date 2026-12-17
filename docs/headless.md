# Headless web recording

Build spec for headless web recording. It shipped in 0.3.x (`record` and `capture` with `url`); keep it as the reference for those rules.

## The problem

A user asked an agent to "screen record recent.design". The agent opened the site in the user's own Chrome, activated it and tried to scroll it with key presses while the user was working. This is the worst failure Mars has: people hate it.

It happened because `record` and `capture` only accept windows and displays that are already on screen. There is no headless way to record a web page, so agents improvise on the user's desktop.

## The outcome

```json
{"url":"https://recent.design","seconds":20,"scroll":true}
```

One `record` call returns a job ID. Mars loads the page in its own hidden Chrome, records it and saves an MP4 in the library. The user sees nothing: no window, tab, Dock icon, focus change, pointer movement or key press.

Three layers are required. All of them ship together.

1. **Capability:** Mars records and captures URLs headlessly.
2. **Instructions:** the skill and session context tell agents to use it for every web page.
3. **Enforcement:** a `PreToolUse` hook and a host check stop agents that try to use the user's browser anyway.

## Rules that must never break

- Never open, activate, resize, scroll or type into an app the user is running.
- Never fall back to the visible screen. If headless recording fails, return an error and stop.
- Never use the user's Chrome profile, cookies or logins.
- Never call `front()` or `present()` for a web recording unless the caller explicitly passes `show:true`.
- Never bundle a browser, Node or FFmpeg. Never download one.
- Keep eight Mac tools. Extend `record` and `capture`; do not add a ninth.

## Decisions already made

Do not reopen these.

| Topic | Decision |
| --- | --- |
| Engine | The user's installed Google Chrome, run with `--headless=new` and a temporary profile |
| Control | Chrome DevTools Protocol over `--remote-debugging-pipe` (fds 3 and 4), never a TCP port |
| Frames | `Page.startScreencast`, JPEG quality 90, acknowledged per frame |
| Encoding | Native `AVAssetWriter`, H.264 MP4, variable frame timing |
| Permission | A new `web_capture` capability, approved once by the user in Agents |
| Finished video | Stays in the library. It opens only when the user asks |
| Platform | macOS only. Windows and Linux are unchanged |

## Measured on the target Mac

M1, 8 GB, macOS 27.2, recent.design, a throwaway Node script and no video encoding.

| Check | Result |
| --- | --- |
| Frontmost app during the runs | Never changed |
| 1440 × 900 while scrolling | 50 to 59 fps |
| Retina through a launch flag (2880 × 1626) while scrolling | 49.5 fps |
| Launch to controllable page | 0.7 to 1.2 s |
| Summed RSS of all Chrome processes | 0.7 to 1.2 GB, counting shared memory more than once |
| Parent killed with SIGKILL | Every Chrome process was gone within 2 s |

Encoding at the same time is **not proven**. Prove it first, in step 1.

### Traps found while testing

- `Emulation.setDeviceMetricsOverride` with `deviceScaleFactor: 2` still produced 1440 × 900 frames. Launch with `--force-device-scale-factor=2` instead and do not set that override.
- `--window-size=1440,900` gave an 813 px tall viewport. Read `innerWidth` and `innerHeight` after launch, correct the size with `Browser.setWindowBounds`, then check the dimensions of the first frame.
- Screencast sends frames only when the page changes. A static page sends very few. Keep the real timestamps and extend the last frame to the requested duration.
- recent.design grows as it scrolls (1,893 px to 6,210 px). Scroll for a fixed duration. Never scroll "until the bottom".

## Step 1: the recorder

Add `native/Browser.inc` and include it from `native/Mars.m` after `Capture.inc`. Add a class such as `MarsPage` that owns one browser process, one page and one output.

**Launch**

- Look for Google Chrome in `/Applications`, then `~/Applications`, then through `NSWorkspace` with bundle ID `com.google.Chrome`.
- Use `posix_spawn` with file actions for fds 3 and 4, in a new process group. `NSTask` cannot map those descriptors. Mark Mars' own pipe ends close-on-exec.
- Flags: `--headless=new --remote-debugging-pipe --user-data-dir=<temp> --force-device-scale-factor=<scale> --window-size=<w>,<h> --no-first-run --no-default-browser-check --disable-extensions --disable-background-networking --mute-audio --use-mock-keychain about:blank`. Do not pass `--no-sandbox`.
- Create the profile with mode 0700 under `cache`, named `web-<job id>`.
- Protocol messages are JSON separated by a NUL byte in both directions. Read and write off the main thread, and handle partial reads and writes.

**Load**

- Create a target, attach with `flatten:true`, and enable `Page` and `Runtime`.
- Navigate, wait for the load event for up to 20 seconds, then let the page settle for 1 second.
- Treat `errorText` from `Page.navigate` as a failure. If the load event is late but the page has content, continue and return `"load":"timed_out"` on the item.

**Record**

- Start the clock on the first frame after the page settles, so loading never appears in the video.
- Decode each JPEG off the main thread into a pixel buffer from the writer's adaptor pool, and append it using the screencast `metadata.timestamp`.
- Acknowledge every frame. Keep a short bounded queue; when it is full, drop the frame and increase `dropped`.
- End the writer session at exactly `seconds`. A static page must still produce a full-length video.
- With `scroll:true`, scroll smoothly at about 500 px/s with `Input.synthesizeScrollGesture`. If it errors, use `mouseWheel` events through `Input.dispatchMouseEvent`. These act only inside the hidden browser.
- Reuse `outputPath`, `storeFile`, `startJob` and `finish`. Return the same item fields as a window recording, with `source` set to `web:<host>`. Do not store the full URL: query strings can hold secrets.

**Gate:** before going further, record a moving local page at 2880 × 1800 for 20 seconds with encoding on. It must average at least 45 fps. If it does not, profile decoding and encoding first. Do not quietly lower the resolution.

## Step 2: connect it to the tools

`integration/tools.json`, for both `record` and `capture`:

| Argument | Type | Default | Limits |
| --- | --- | --- | --- |
| `url` | string | none | `http` or `https` |
| `width` | integer | 1440 | 320 to 3840 |
| `height` | integer | 900 | 240 to 2160 |
| `scale` | integer | 2 | 1 or 2 |
| `scroll` | boolean | false | `record` only |

- In `capture()` in `native/Capture.inc`, branch on `url` before any ScreenCaptureKit call. Web jobs must work **without** the macOS Screen Recording permission.
- `capture` with `url` saves one lossless WebP through the existing image path, using `Page.captureScreenshot` as PNG. `compare_to` must keep working.
- Reject `url` combined with `source`, `sources`, `system_audio:true`, or a `count` above 1.
- `job` stop and cancel, and `stopAllRecordings()`, currently assume `MarsStream`. Give `MarsPage` the same `stop` method and register it in `recorders`. Stopping a recording early keeps a playable file.
- Allow one browser at a time. Return `MARS_WEB_BUSY`, retryable, for a second request. Include the browser in the `reservation` memory check.
- Keep output dimensions even for H.264.

**Errors.** Return these with `marsFail`, since `classify()` leaves results that already have a `code` alone.

| Code | When |
| --- | --- |
| `MARS_BROWSER_UNAVAILABLE` | Chrome is missing or will not start |
| `MARS_URL_NOT_ALLOWED` | The scheme is not `http` or `https` |
| `MARS_PAGE_LOAD_FAILED` | DNS, TLS, connection or navigation failure |
| `MARS_WEB_BUSY` | Another web job is running |
| `MARS_USE_HEADLESS` | An agent tried to record a browser window (step 4) |

## Step 3: permission, safety and cleanup

- Add `web_capture` to `allCaps()` in `native/Policy.inc` and to `capNames` in `ui/views.js`, labelled "Headless web recording". In `requiredCaps()`, a call with `url` needs `web_capture` instead of `screen_capture` or `screen_recording`.
- Do not add the capability to existing agent grants silently. They get `MARS_SCOPE_NOT_AUTHORIZED` until the user approves once in Agents.
- `ensureTerminalPolicy()` only writes a policy when none exists, so an existing terminal grant will not gain `web_capture`. Make sure the Mars window gives the user a way to add it.
- Validate the URL in the host, not only in the schema. Block `file:`, `chrome:`, `data:`, `javascript:` and embedded credentials. Allow localhost, because testing local apps is a main use.
- Deny downloads with `Browser.setDownloadBehavior`. Dismiss dialogs through `Page.javascriptDialogOpening`. Keep the recording on the original target if the page opens a popup.
- On finish, failure, stop, revoke and quit: close the pipe, wait up to 2 seconds, then signal the process group. Delete the profile after the processes are gone.
- Chrome exits by itself when Mars is killed, but the profile folder stays. On launch, delete leftover `web-*` folders inside Mars' own cache directory, and nothing else.

## Step 4: hooks and enforcement

Instructions alone have already failed. Add both guards.

### PreToolUse hook

Add a `mars guard` command in `src/macos.rs`. It reads the hook JSON from stdin and looks at `tool_input.command`.

When a command would take over the user's browser or screen, print this and exit 0:

```json
{"hookSpecificOutput":{"hookEventName":"PreToolUse","permissionDecision":"deny","permissionDecisionReason":"This would disturb the user's screen. For web pages call Mars record or capture with url. It runs in a hidden browser."}}
```

Otherwise print nothing and exit 0, so normal permission handling continues.

| Deny | Allow |
| --- | --- |
| `open https://…`, `open -a "Google Chrome" …`, `open page.html` | `open .`, `open notes.txt` |
| `osascript` that activates or controls a browser, or sends keys or clicks through System Events | `osascript` that only reads, such as the frontmost app's name |
| `screencapture …` | `grep screencapture README.md` |
| `python -c "import webbrowser…"` | Headless Playwright, Puppeteer or Chrome |

- Match real command positions: the start, after `;`, `&&`, `||`, `|` or a newline, and after environment assignments. Text inside a search pattern, commit message or file being written must not trigger it.
- Allow a command prefixed with `MARS_VISIBLE=1`. The skill must say this is only for when the user explicitly asked to see something open.
- Fail open. Bad input or an internal error prints nothing and exits 0. Never start the Mars app or contact the host from the guard. Keep it under 50 ms.
- This is a guard against mistakes, not a security boundary. Do not describe it as one.

### Installing the hook

`src/setup.rs` only installs `SessionStart` today.

- Extend `patch()` to manage `PreToolUse` as well, with matcher `Bash`, command `'<exe>' guard` and timeout 5.
- Preserve every other hook. This user's Codex config already has a `PreToolUse` entry from another app. Removing Mars must remove only the Mars entries.
- Running setup twice must not create duplicates. Upgrading a SessionStart-only install must add the new hook.
- Claude Code uses the format above. Codex reads `hooks.json`, but its deny format and shell tool name were **not verified**. Check them against the installed Codex version before relying on them. If Codex cannot deny, install only the context hook there and say so.

### Host check

In `captureCore`, when an external client records a `window:` source owned by a browser (Chrome, Safari, Arc, Edge, Brave or Firefox), return `MARS_USE_HEADLESS` unless `visible:true` is passed. Add `visible` as a boolean to the `record` schema: "Only when the user asked to record their own browser window." Screenshots and non-browser windows are unaffected.

## Step 5: instructions

Add this near the top of `integration/SKILL.md` and, shortened, to `integration/context.txt`:

> Web pages: always call record or capture with `url`. Mars uses its own hidden browser. Never open a site in the user's browser, and never activate, scroll, click or type in their apps. If it fails, report the error. Do not fall back to the visible screen. Record a window or display only when the user asks for something already on their screen.

Then fix the existing text that conflicts with it:

- `SKILL.md` tells agents to find a window ID for recordings. Limit that to things already on screen.
- Both files tell agents to open finished videos in Mars. Add an exception: for web recordings, say the video is ready and open it only when asked, because opening Mars takes focus.
- Update the `record` and `capture` descriptions in `tools.json`, plus `README.md` and `integration/help.txt`.

## Step 6: tests

Run everything headlessly. Use a local fixture page with a moving frame counter, served from localhost. Never test against the user's browser.

**Automated**

- `cargo test`: a table of guard cases covering both columns above, quoting, heredocs, malformed input and the `MARS_VISIBLE=1` prefix.
- `cargo test`: `patch()` for install, reinstall, upgrade, removal and other apps' hooks.
- `tests/setup.sh`: both hooks are installed and removed for a mocked client, and existing hooks survive.
- `tests/check.mjs`: the new schema fields exist and there are still eight tools.

**On the Mac**

Run these from the new build with the user's agreement to restart Mars. Only one host can own the socket.

- [ ] A 20 s recording of the fixture averages 45 fps or more at 2880 × 1800, and lasts 20 s ± 0.1 s.
- [ ] A static page produces a full 20 s playable video.
- [ ] The frontmost app, sampled every 250 ms, never changes, and no new on-screen window belongs to Mars or its Chrome.
- [ ] The user's own Chrome has the same tabs before and after.
- [ ] Finish, stop, revoke and `kill -9` of Mars each leave no Chrome process. No profile folder remains after the next Mars launch.
- [ ] It works with macOS Screen Recording off for Mars.
- [ ] `file:///etc/passwd`, a bad hostname, missing Chrome and a second simultaneous job each return the right error.
- [ ] Existing window and display recording, bursts and `compare_to` still work.
- [ ] recent.design records with one call and no other commands.

## Step 7: install it without interrupting anyone

The installed app predates the repo's current headless rules, so source changes alone change nothing for the user.

- **`install.sh` ends by running `"$bin"`, which opens the Mars window and takes focus.** Make it start in the background, or not at all, unless the user passes `--open`.
- **`install.sh` writes to `~/Applications`, but this user's copy and hooks use `/Applications/Mars.app`.** Update the existing copy in place. A second copy makes `setup` refuse with "Remove the previous installation from its original path first", and the two builds compete for one socket.
- Keep the same signing identity, or macOS may ask for Screen Recording again.
- Run `mars setup claude codex` from the installed copy to refresh the skill and hooks.
- Tell the user about the two things only they can do: approve "Headless web recording" in Mars, Agents, and restart their agent sessions.

Ask before replacing the installed app, changing the user's real agent settings, committing or pushing.

## Not in this version

Clicks and typing, page audio, logged-in pages, other browsers, several pages at once, Windows and Linux. Pages appear logged out, and some sites may block headless browsers. Report that plainly when it happens.

## Finished means

Every box in step 6 is checked with real output, `./build.sh` passes, and the signed executable is still under 3,000,000 bytes. In the final report, list anything skipped or unproven. Do not claim it works because it compiles.
