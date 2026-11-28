# Speed on BlackBerry 10 hardware

What limits this browser, what the app now does about it, and what is left
for an engine build. Sources: Berry Browser's own measurements on a Passport
(`deploy/CACHING_PERF_NOTES.md`, `deploy/THINLTO.md`, `deploy/PGO.md` and the
commit log on `berry-v3` in sw7ft/chromium-for-bb10) and webmee's
`docs/performance.md`.

## The hardware

| Phone | SoC | CPU | GPU | RAM |
|---|---|---|---|---|
| Passport | Snapdragon 801 | 4 × Krait 400, 2.26 GHz | Adreno 330 | 3 GB |
| Classic (Q20), Z30 | Snapdragon S4 Pro | 2 × Krait, 1.7 GHz | Adreno 320 | 2 GB |
| Q10, Q5, Z10, Z3 | Snapdragon S4 Plus / 400 | 2 × Krait, 1.2–1.5 GHz | Adreno 225 / 305 | 1.5–2 GB |

All 32-bit ARMv7. Berry's finding (notes §7): on heavy sites the multi-second
stalls are single-threaded JavaScript at the Krait's ceiling. No V8 flag,
process model or GC setting changed them. What helps is running less
JavaScript, not re-downloading or re-decoding, and keeping the other cores
free for the main thread.

The engine's watchdog logs them (`QNX:MT stall=…ms … non-GC(JS/paint)`). On
a Q10 on 2026-10-25, one session of ChromeBerry on news sites logged 173:
median 4.6 s, 90th percentile 10.7 s, longest 37.6 s. Berry Browser's own log
from the same phone has the same median (4.7 s), so they are the engine's,
not the app's or its blocklist's. Anything that waits for the main thread
(DevTools' `Page.captureScreenshot`, `Runtime.evaluate`) waits as long; the
app avoids it where it has to be quick.

## What the app does (0.3.0)

| Change | Why | Source |
|---|---|---|
| ~~Pauses the page while the app is minimized~~ (removed in 0.5.0) | `Page.setWebLifecycleState` "frozen" also marks the page hidden, and "active" does not show it again (Chromium 120 `PageHandler::SetWebLifecycleState`): the page stayed white until the engine restarted. Nothing else over DevTools shows it, so a minimized browser keeps running scripts and animations. | Chromium 120 page_handler.cc |
| **128 MB decoded-image budget** (`--enable-features=ImageDecodeConfigurableFeature:DecodedImageWorkingSetBudgetBytesForLowEndDevice/134217728`) | Low-end mode cuts it to 32 MB, so images are dropped and re-decoded on every scroll. | berry-v3 a1a2948 (build 107) |
| **Raster threads = CPU cores** (4 on quad-core, 2 on dual-core) | Four raster threads on a dual-core Q10 compete with the main thread. | notes §6 |
| **Frame cap by CPU**: 45 fps on quad-core, 30 on dual-core; Settings → Frame rate cap | Fewer frames on animated pages leave the main thread more time. | notes §6, launcher `QNX_MAX_FPS` |
| **Lighter WebAssembly** (Settings; `--no-wasm-tier-up --wasm-lazy-validation`) | Tier-up recompiles hot WASM on every core just as web apps start. Berry's WhatsApp app ships this way. Off by default. | notes §18a |
| **Lists load only while their sheet is open** (history, bookmarks, tabs, downloads) | They were rebuilt on every page visit and download-progress event, on the UI thread, while the page loaded. | — |
| **Snapshot of the page under the menus and the address**, read from the engine's window (`screen_read_window`) and handed to Cascades as pixels | The engine window must be hidden under Cascades UI; a picture of it keeps the stock look. `Page.captureScreenshot` (still the fallback) waited for the stalled main thread, so menus opened over a blank page. | — |
| **Trackpad scrolling as a mouse wheel** (`Input.dispatchMouseEvent`) | The compositor scrolls it off the main thread, so it moves during stalls; `window.scrollBy` would wait for them. | — |
| **Content blocklist on a worker thread** (0.6.0), with its own DevTools connection (`src/blocker.cpp`) | The engine holds every request until the blocklist has checked it. On the UI thread each one waited for whatever the interface was doing, and the UI thread parsed it; the 1.8 MB list also loaded there, just as the first page appeared. The list is now built while the app starts, before the engine loads its first page (`content blocklist: … in N ms`). | — |
| **Snapshot at the engine's render size, into a pixmap kept between snapshots, pixels swapped with NEON** (0.6.0); the log gives read and convert times (`page snapshot …`) | The menus and the address open only once the snapshot is ready. On a Classic at the window's 720×694 it took 31–120 ms (0.6.0.69), and 19 ms at 540×521 (0.6.0.71); the window only shows the 540×521 (or 360×347) render enlarged. | — |
| **History saved on a pool thread; the History sheet filtered in C++** (0.6.0) | Saving up to 1,000 entries as JSON, 2 s after each page, ran on the UI thread; the sheet handed all of them to QML on every key typed in its filter. | — |
| **A faster start** (0.6.0): history read on a pool thread, the Settings sheet built when first opened, the engine launched 50 ms after the web view's last size instead of 400 ms | The first two ran on the UI thread before the first frame: the JSON of up to 1,000 entries, and about 400 lines of Settings controls. On a Classic only one size arrives (663 ms after the app starts), so the 400 ms were pure delay (0.6.0.71's log: engine at 1,086 ms). | — |

Already on before 0.3.0 (Berry's launcher defaults): GPU rasterization,
low-end device mode, accessibility off, a 256 MB HTTP and media cache, mobile
user agent, render resolution below panel resolution, and the engine's
built-in ad/tracker blocking (on unless `BERRY_ADBLOCK=0`). Settings →
JavaScript off and Load images off are the biggest levers on a slow page; the
DuckDuckGo Lite search works without JavaScript.

## What comes from the engine build

The bundled engine is Berry Browser **build 114** (2026-11-24, the releases
of sw7ft/chromium-for-bb10), so it has all three below. Over build 112, its
release notes list: no more `posix_madvise(POSIX_MADV_DONTNEED)` on freed
memory, which on BB10 returns nothing, costs about 5 ms per 256 KB and makes
the memory slower to touch afterwards (Speedometer 3.0, ten DOM-heavy suites
on a Passport: 9.8% less time per iteration; a repeat Amazon search page
about 30% faster, less certain); zero-filled allocations such as
`new Uint8Array(n)` that could hold another page's freed data (every earlier
build); and a crash on text selection. This app keeps selecting with its own
script (`assets/page.js`), so the engine's new long-press Cut / Copy / Paste
menu and Share target are not what it uses.

Over build 106,
which this app bundled until 0.5.1, its release notes list: correct
JavaScript math (`Math.sin`, `Math.pow`, `%` on non-integers and `**` could
return wrong values until a function had run a thousand times), no stray
`load` event for an iframe inserted and then given a URL, and a binary
optimised at link time as well as profile-guided (Speedometer 3.0 on a
Passport: 8% less time per iteration than build 109's engine).

Build 112 still runs V8 in its memory-saving mode, and its notes measure 17%
less time per iteration with `--js-flags=--no-optimize-for-size` (the
JavaScript heap peaked at 154 MB on Messenger; tested on a Passport only).
Berry's launcher reads that from a `misc/berry-jsflags` file. This app
builds its own `--js-flags` and passes it by default: Settings → Faster
JavaScript, to turn off on a phone that runs short of memory. Not yet
measured on a Q10 or Classic.

1. **ThinLTO (builds 95+).** 96 → 86 MB, fewer worst-case load stalls.
   Needs only GN args (`use_lld = true`, `use_thin_lto = true` on top of
   `out/qnx-arm/args.gn`) and four QNX fixes, all committed on `berry-v3`.
   Runbook: `deploy/THINLTO.md`. About 2.5 h on 24 cores.
2. **PGO (builds 97+)**, on top of ThinLTO: about 5–10% on native hot paths
   (Skia, net, compositor). Their `berry-qnx-arm.profdata` is **not in the
   repository**, so you would build the instrumented engine
   (`chrome_pgo_phase = 1`), browse with it on a phone to collect profiles,
   merge them, and build phase 2. Runbook: `deploy/PGO.md`.
3. Engine fixes after build 106 that the launcher cannot reach: the hang
   detector (b7bf89c) and the telemetry-blocklist stall fix (8fd8aa0; this
   app does not pass that blocklist, so it is not affected).

To use a newer engine here, package it as Berry Browser does and point
`tools/fetch-engine.sh` at that `.bar`. The app only depends on command-line
flags that build 84 already accepts, and on the engine's DevTools port.

Berry's engine starts its DevTools server, which this app drives it
through, only when `QNX_DEVTOOLS` is set (`shell_browser_main_parts.cc` on
`berry-v3`; `--remote-debugging-port` alone is not enough). Builds 84, 106,
112 and 114 all read it, and the app sets it.

Tried upstream and ruled out: multi-process (unstable), always-Sparkplug,
fewer raster threads plus lower resolution against the JS stall (within
noise), PartitionAlloc as malloc (hangs at start).
