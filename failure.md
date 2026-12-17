# Mars stress test failures

The installed Mars was tested through its MCP stdio server, the way an agent uses it. A watcher checked the frontmost app and Mars's Dock state the whole time.

| # | Failure | Cause | Fix | Status |
|---|---------|-------|-----|--------|
| 1 | The Mars icon and window appeared while agents used it headlessly | The client ran `open Mars.app` whenever the socket was slow to answer. If Mars was already running, macOS turned that into a reopen, which calls `front()` | `src/macos.rs`: launch only when no Mars app process is running | Fixed |
| 2 | A Dock icon could flash when Mars launched for an agent | `Info.plist` had no `LSUIElement`, so macOS started Mars as a Dock app before it switched to accessory | `LSUIElement` set to true. `front()` still switches to a regular app when the user asks to see something | Fixed |
| 3 | Captures and recordings opened the Mars gallery unless the agent passed `show:false` | `show` defaulted to true | `src/protocol.rs`: agent calls default to `show:false`. `present` and `show:true` still open Mars | Fixed |
| 4 | `MARS_WEB_BUSY` for minutes at a time: only one web capture could run | One global `activePage` slot, plus a memory budget that rejected the next page | Each call runs its own hidden Chrome in parallel. The busy and memory rejections are gone | Fixed |
| 5 | `16 calls in flight`, `Too many requests` and `Speech recognition is busy` rejections | Hard caps in the stdio server, the socket server and transcription | Caps removed. Transcriptions queue instead of failing | Fixed |
| 6 | figma.com and stripe.com timed out with 10 sites loading at once | Fixed 20 s load and screenshot limits failed straight away under load | Load gets up to 4 extra readiness checks. A stalled screenshot is requested again twice. Chrome start limit raised to 45 s | Fixed |
| 7 | Screen Recording permission was requested again after a rebuild | The rebuild was signed with "Mars Local Development" instead of "Mars Release Signing", so macOS saw a new app | `build.sh` prefers "Mars Release Signing", so the signer stays the same | Fixed |
| 8 | Agents could not set a theme, scroll to a section or space burst frames | Missing options | Added `color_scheme`, `scroll_to` and `interval_ms` to web `capture` (`color_scheme` and `scroll_to` also on `record`) | Added |
| 9 | No fallback when Mars kept failing | The instructions forbade every other tool | After three retryable errors in a row, agents may use a headless tool that never shows a window, then return to Mars | Changed |

| 10 | Parallel 5-shot bursts of 10 heavy sites hit the 60 s default deadline | Default deadline too short under load | Default is now 180 s (up to 300 s) | Fixed |
| 11 | Stopping a web recording before its page loaded failed the job | Stop before the first frame was treated as failure | Saves a 1 s clip once the page is ready | Fixed |
| 12 | A 40-image Retina grid failed: WebP size limit | Grid canvas exceeded 16383 px | Tiles shrink to fit | Fixed |
| 13 | Dock icon flashed on the first launch after install | Launch Services cached the old Info.plist | install.sh re-registers the app | Fixed |

The final full rerun was stopped at the user's request because it made the Mac lag, so fixes 10 to 13 have not been re-verified by a full rerun.

Not a Mars bug: the first diff check expected `changed: true`, but Mars returns `changed: 1`. The diff values were correct.
