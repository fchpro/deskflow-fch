# PROJECT.md — deskflow-fch

## Overview

Personal fork of [Deskflow](https://github.com/deskflow/deskflow), an open-source keyboard/mouse sharing app (share one keyboard and mouse across multiple computers over the network, client/server model). This fork exists to apply personal customizations while staying updatable from upstream releases. Not intended for redistribution.

## Tech Stack

- C++20
- CMake (>= 3.24)
- Qt 6 (GUI)
- vcpkg optional on Windows (`VCPKG_QT` option)
- Qt Test (unit tests in `src/unittests`)
- Platform backends: Windows, macOS, Linux (X11/Wayland)

- GStreamer 1.28.7 SDK (optional `BUILD_STREAMING=ON`; native capture/audio and VP8/Opus transport with sender/receiver GUI and file playback implemented; cross-device acceptance pending). Windows SDK installed at `C:\Work\tools\gstreamer\1.28.7`.
- Native capture: WinRT WGC/D3D11 on Windows; ScreenCaptureKit builds natively on Mac with capture acceptance pending; Linux portal/PipeWire/XComposite awaits native build/acceptance. See `docs/project/streaming.md`.

## Project Structure

- `CMakeLists.txt` — root build config, version (currently 1.26.0 fallback, git-derived when available)
- `src/apps/deskflow-core` — core CLI app (client/server engine)
- `src/apps/deskflow-daemon` — background daemon
- `src/apps/deskflow-gui` — Qt GUI app
- `src/lib/` — libraries: `arch` (OS abstraction), `base`, `client`, `server`, `net`, `platform` (per-OS input/screen), `deskflow` (core logic), `gui`, `common`, `io`, `mt`
- `src/lib/streaming/` — authenticated session broker/TLS/private IPC, core-owned desktop-control leases/native input, capture adapters, bounded frames/FileSource playback, audio and VP8/Opus transport
- `src/lib/gui/streaming/` — sender launcher, receiving viewer, authorized file controls and one consent-gated media worker for both roles
- `src/unittests/` — Qt Test unit/integration tests mirroring lib layout
- `tools/check_headless.py` — runs unchanged CTest on an unselected Windows desktop so native test windows stay hidden
- `tools/capture_probe.py` / `tools/CaptureProbe.cpp` — controlled native capture fixture on an unselected desktop; capture rejection is reported without switching desktops
- `tools/control_probe.py` / `tools/ControlProbe.cpp` — owned control fixture; default inactive-desktop rejection without injection, optional separately authorized native input through real TLS/private IPC
- `cmake/` — CMake modules
- `deploy/` — packaging/installer resources
- `docs/` — upstream docs (`docs/dev/build.md` = build instructions)
- `translations/` — Qt translation files
- `docs/project/` — fork-specific reference docs (create as needed)
- `docs/tasks/` — active task files
- `docs/worklists/` — staged multi-item worklists; finished folders move under `docs/worklists/done/`

## Fork & Update Workflow

- `master` — mirrors upstream Deskflow; never customized directly.
- `fch` — custom branch; all personal edits live here.
- Remote `origin` = `fchpro/deskflow-fch` (personal GitHub fork).
- Update flow when upstream releases a new version:
  1. User fetches/pulls upstream into `master` (git mutations are user-run).
  2. Rebase or merge `master` into the custom branch (user-run).
  3. Resolve conflicts, rebuild, re-verify customizations.
- Keep customizations small and isolated to ease upstream merges; document each one in `docs/project/customizations.md`.

## Detailed Documentation Guide

| Doc | Topic | When to read |
|---|---|---|
| `docs/dev/build.md` | Upstream build instructions | Before building |
| `docs/Configuration.md` | App configuration | When changing config behavior |
| `docs/dev/protocol_reference.md` | Network protocol | When touching client/server/net |
| `docs/project/customizations.md` | List of personal customizations | Before any edit or upstream update |
| `docs/project/streaming-packaging.md` | Private media runtime, native package prerequisites, notices and validation matrix | Before packaging or diagnosing installed streaming |
| `docs/project/macos-validation.md` | Local toolchain, automatic acceptance install and outstanding Mac checks | Before Mac builds or acceptance work |
| `docs/project/streaming.md` | Streaming/media architecture, control ownership and native permission contracts, dependencies, validation and platform limits | Before streaming implementation or validation |

## Unfinished Tasks and Worklists

- `docs/tasks/stream-acceptance-and-mac-clipboard.md` — automatic stream acceptance and Mac-to-Windows screenshot clipboard diagnosis/verification.
- `docs/tasks/left-modifier-swap-verification.md` — Mac-side visual verification after enabling the left Ctrl/Windows swap.
- `docs/worklists/2026-09-13-1250/worklist-2026-09-13-1250.md` — complete screen/window/video streaming feature; phase 2 sequential execution authorized.

## Quick Check

Mac command: `QT_QPA_PLATFORM=offscreen ctest --test-dir build/src/unittests -LE streaming-extended --output-on-failure` after `build-validation`. Preserve/restore the general clipboard around this command. Current Mac result40/48 in91.21s is failing and over budget; see `docs/project/macos-validation.md`. The commands below describe Windows.

Quick check = run fast registered tests against the last build (~24 s locally; extended media/network scenarios excluded by label). From a VS x64 dev prompt (`VsDevCmd.bat -arch=x64`) with `C:\Qt\6.10.3\msvc2022_64\bin` and `build\vcpkg_installed\x64-windows-release\bin` prepended to PATH (also `C:\Work\tools\gstreamer\1.28.7\bin` when `BUILD_STREAMING=ON`):

```
cd build\src\unittests && ctest -LE streaming-extended --output-on-failure
```

Full validation (minutes): `cmake --build build --target build-validation -j12` then the hidden exhaustive command below. `build-validation` builds every registered C++ test consumer and application without launching tests. The default `all` target also runs CTest and can create native test windows; without Qt on PATH tests exit 0xc0000135.

- Headless Windows quick check: `python tools/check_headless.py --log temp/proof-of-work/quick-check.txt` with the same Qt/vcpkg PATH. Runs the quick selection on a separate unselected Windows desktop; never switches the user's desktop. `QT_QPA_PLATFORM=offscreen` alone cannot hide native Win32 test windows.
- Known headless limitation: unchanged `MSWindowsForegroundWatcherTests::watcherStartupDetectsForeground` requires an active foreground desktop and fails on an unselected desktop. A fully passing check currently needs authorized native test windows; the hidden runner reports this failure without skipping or altering that test.
- Current item-10 protected-test blocker: StreamingAudioTests::asynchronousDeviceFailure expects a raw backend diagnostic; sanitized runtime output intentionally fails that old expectation. Exact protected assertion update awaits approval. Hidden checks therefore currently fail this test and the foreground watcher; overload also has a separately retained intermittent full-suite failure. See active worklist item10.
- Focused streaming integration: `ctest --test-dir build/src/unittests -R Streaming --output-on-failure` (real TLS loopback and private IPC; no visible windows).
- Exhaustive automated test command (`test:all` equivalent): `ctest --test-dir build/src/unittests --output-on-failure`; includes extended media/network scenarios beyond the quick-check budget. Use `python tools/check_headless.py --full --log temp/proof-of-work/full-check.txt` for exhaustive hidden Windows execution. Capture frame-pipeline tests use real GStreamer raw-video production. File playback tests generate owned fixtures with the test-only FFmpeg CLI on PATH and exercise real installed GStreamer decoders; no user media or visible windows. The explicitly approved controlled Windows-window probe captured changing native pixels; full source/lifecycle/platform acceptance remains incomplete. Build changed targets first; a cached test result does not validate changed source.
- Build while current app binaries are running: configure `-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=<absolute-alternate-output>` then build normally. This cache option defaults to `<build>/bin` and is currently reset to `build/bin` (2026-09-16). `build/bin-streaming-validation` holds older validation outputs.
- Installed app the user runs: taskbar-pinned shortcut `Deskflow FCH` -> `dist/<YYYY-MM-DD>/deskflow.exe` (currently `dist/2026-11-16`, gitignored; no desktop shortcut exists). The Mila watchdog (`mila/workstation/windows/keep-linked.ps1 -Role apps`) relaunches the shortcut target when the GUI is absent. Update flow: build `deskflow deskflow-core deskflow-daemon`, then `cmake --install build --prefix C:/Work/projects/deskflow-fch/dist/<new-date>` (fresh directory; bundles Qt, CRT and the private GStreamer runtime), repoint the shortcut. Running from `build/bin` needs GStreamer `bin` on PATH; the shortcut has none.

**Local toolchain**: MSVC 2022 Community, Qt 6.10.3 at `C:\Qt\6.10.3\msvc2022_64` (installed via aqtinstall), vcpkg at `C:\Work\tools\vcpkg` (openssl via manifest), Ninja via pip (`%APPDATA%\Python\Python313\Scripts\ninja.exe`). Configure command used: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.10.3\msvc2022_64 -DCMAKE_TOOLCHAIN_FILE=C:\Work\tools\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-release -DBUILD_INSTALLER=OFF`.

## Master Tests

Unit tests (Qt Test): 63 C++ test binaries plus one Python package suite / 67 CTest registrations with `BUILD_STREAMING=ON` (25 upstream + 38 fork C++ binaries) under `src/unittests`; includes StreamingControlBoundaryTests, StreamingControlTests, StreamingControlLifecycleTests, StreamingControlHookTests and the extended StreamingControlTransportTests. Run via `ctest` from `build\src\unittests` (see Quick Check for the required PATH). No external master-test project. Previously completed streaming tests remain protected master tests.

## Architecture and Workflow Notes

- Taskbar reopening (2026-09-22): MainWindow drains and releases duplicate-launch local sockets before restoring the window, preventing pending-queue exhaustion. `InstanceActivationTests` joins quick/exhaustive checks (`ctest --test-dir build/src/unittests -R InstanceActivationTests --output-on-failure` with the documented PATH). Build and focused suite pass; hidden quick58/60 in38.09s retains foreground/audio failures and exceeds the30s target. Installed at existing `dist/2026-09-16`; backup `.ltemp/package-before-taskbar-activation`.100 installed relaunches retained one GUI process; user reported reopening works. See customizations section6.
- Streaming acceptance (2026-09-21 product decision): MainWindow enables automatic acceptance of new authenticated offers after opening the viewer. Windows/macOS use their enumerated native default audio output; missing defaults require output selection. Stop and separate desktop-control grants remain. Embedded launchers/viewers default to manual acceptance. Windows update installed at the existing dist/2026-09-16 path. Mac report: signed build/TLS restored; acceptance7/7, quick39/47; production worker tests refuse the absent lock-state key on macOS26.5.1, but installed-app stream failure was not directly reproduced. User confirmed Mac screenshot transfer into Windows Paint/Claude. ChatGPT paste remains unresolved; see the native bitmap publication note below. Capture teardown follow-up is installed on both systems; native Mac launcher teardown and lifetime checks now pass. See the coordinated Mac follow-up below for current failures. See `docs/tasks/stream-acceptance-and-mac-clipboard.md` for backups and evidence.
- Core ownership (2026-11-16): the GUI stops any pre-existing core (even matching version) and starts its own; on Windows the core joins a kill-on-close job so a GUI crash cannot leave an orphan holding stale settings (e.g. exclusion list). See customizations section 10.
- Client/server architecture: one machine runs the server (keyboard/mouse owner), others run clients; `src/lib/net` handles transport, `src/lib/platform` handles per-OS input injection/capture.
- Version is derived from git describe; fallback version is hardcoded in root `CMakeLists.txt`.
- Fork policy: never commit personal customizations to `master`; that branch must stay clean for upstream syncs.
- Mouse send-rate limiter (server): `MouseMoveCoalescer`, setting `server/mouseSendRateHz` (default 250, 0 = off); see `docs/project/customizations.md`.
- Windows boundary bounce: remote mouse deltas use the parked cursor center because the relay hook suppresses motion; queued events must not subtract each other's positions. `MSWindowsMouseMotionTests` joins quick/exhaustive checks. Installed in dist/2026-09-16 on 2026-09-21; backup .ltemp/package-before-mouse-boundary. No Mac changes; intermittent physical acceptance pending. See `docs/project/customizations.md`.
- Client entry guard (server, 2026-11-12): `ScreenEntryGuard` holds the edge a client was entered from until >`server/entryGuardPixels` (default 64, 0 = off) of push; stock code gives clients no entry margin, which caused the remaining Mac bounce. `ScreenEntryGuardTests` joins quick/exhaustive checks. Installed at dist/2026-09-16; backup .ltemp/package-before-entry-guard. Live guarded synthetic check passed (small push held, larger push returned); physical acceptance pending. Never inject test input while a game or anti-cheat runs. See customizations section 9.
- Windows V5 clipboard publication: complete V5 converter output is also published as CF_DIBV5 because Windows native synthesis from a Mac CF_DIB can fail. The complete original stays in CF_DIBV5; standard sRGB BGRA screenshots get a40-byte BI_RGB CF_DIB with unchanged pixel rows for legacy readers. Other profiles/masks and older bitmap paths are preserved. MSWindowsClipboardNativeBitmapTests joins quick/exhaustive checks. Installed at dist/2026-09-16; backup .ltemp/package-before-clipboard-v5. Windows-only update; ChatGPT paste acceptance remains pending. See the active clipboard task.
- Clipboard image sharing: default `server/clipboardSize` raised 3 -> 128 MiB (the limit applies to raw DIB size; screenshots exceeded 3 MiB). Clients enforce receive limit from their own local setting; see `docs/project/customizations.md` section 4.
- Background clipboard (2026-12-16) for the authenticated Windows server and Mac client pair transfers files and screenshots on screen exit. ClipboardFilesTests covers packing, exact contents, limits and unsafe names. See customizations section 12 for negotiation, native formats, lifetime and focused checks. This supersedes the synchronous path below for that pair only.
- Clipboard bitmap transport (2026-12-12): bitmaps cross the network as wire format 3 (DIB header/trailer verbatim + pixel rows as lossless PNG, rebuilt byte-exact on receipt); stock peers skip it (image lost, link kept). The server skips clipboard 1 when identical to clipboard 0 already sent to that client; clients reset the keep-alive alarm on any received message. Fixes 2 x 25 MB 4K sends that froze Mac input and dropped the link. `ClipboardBitmapCodecTests`, `ClientProxyClipboardTests` join quick/exhaustive checks. See customizations section 11.
- Game/app exclusion feature (Windows server only): see `docs/project/customizations.md` — settings key `server/excludedApps` in sibling `Deskflow-fch.conf` (separate from stock settings cleanup; legacy values migrate; explicit empty lists stay empty), watcher `MSWindowsForegroundWatcher` (events + 100 ms poll + pid snapshot + 300 ms resume debounce), hook-level pid guard, motion drop in `MSWindowsScreen`, 1 s watchdog. GUI: foreground label + `Excluded Apps` dialog (process picker with search) in the main window. BF6 policy restored and persistence fix installed on2026-09-22; backup `.ltemp/package-before-bf6-exclusion`. Gameplay acceptance unrun.
- Left Ctrl/Windows swap (Windows server): `server/leftCtrlSuperSwapScreen` in sibling `Deskflow-fch.conf` selects one canonical client name; legacy values migrate and explicit disabled targets survive stock-config cleanup. Restored/installed2026-09-22 with six persistence regressions; targeted4/4 pass and hidden quick57/59 in27.80s retains foreground/audio blockers. Physical Mac acceptance remains pending; local/right-side keys remain unchanged. Per-event physical modifier snapshots preserve shortcuts without changing the protocol. See `docs/project/customizations.md` section 5.
- Git mutations are normally user-run. For this streaming/clipboard conversation the user explicitly authorized the agent to manage Git syncing and builds on Windows and Mac; Windows acts locally and Mac executes coordinated prompts. Preserve local work; no force-push or destructive reset is authorized.

- Streaming ownership: core worker owns the input-exporter-bound TLS 1.3 broker/private IPC and one source-bound desktop-control lease. GUI cannot inject OS input. Grants require explicit interactive offer permission, source-local grant, valid matching presented-frame geometry and idle ordinary input ownership. Native/ordinary input gates suppress echo and release held state on revoke; failed native releases retain arbitration and retry. Input protocol 1.8 remains unchanged. File playback permission is separate. macOS backend builds natively with acceptance pending; X11 awaits native build/acceptance; standard Wayland physical-observer limitations require the documented product decision. Windows active-session service-core delegation is implemented with exact-logon native pipes but privileged runtime remains unaccepted; session zero remains rejected. Streaming-only login/power monitoring covers file/receiver/capture paths. macOS lock-state admission is unresolved and may refuse streaming; see the documented product decision.

### Capture development commands

- Configure media: add `-DBUILD_STREAMING=ON`, put `C:\Work\tools\gstreamer\1.28.7\bin` on PATH and set `PKG_CONFIG_PATH=C:\Work\tools\gstreamer\1.28.7\lib\pkgconfig`. The seven GStreamer modules must resolve >=1.28.7; libnice is also required; configuration fails if missing. OFF leaves native platform code buildable but disables GStreamer graphs.
- Build capture validation: `cmake --build build --target StreamingCaptureTests StreamingCapturePipelineTests StreamingCaptureProbe -j12` (Windows; PipelineTests requires ON).
- Focused capture tests: `ctest --test-dir build/src/unittests -R StreamingCapture --output-on-failure` with the same Qt/vcpkg/GStreamer PATH. No native windows are created by these unit/pipeline tests.
- Native controlled capture probe: `python tools/capture_probe.py`; creates its fixture only on an unselected desktop and records real capture/refusal logs under the item-03 proof folder. It cannot prove captured pixels when the OS denies inactive-desktop capture. It is separate from quick check/test:all because interactive capture acceptance needs explicit permission.
- Direct WinRT WGC replaces the initial GStreamer WGC-source choice: upstream 1.28.7 internally attempts DXGI if WGC construction fails. The native adapter has no source/API substitution path. Captured frames expose `coordinateMappingValid`; interactive input must remain disabled when false. Full details and remote-platform limitations: `docs/project/streaming.md`.
- Local file playback validation: `cmake --build build --target StreamingFileTests -j12`, then `ctest --test-dir build/src/unittests -R StreamingFileTests --output-on-failure`. Included in quick/exhaustive CTest; requires FFmpeg CLI for generated fixtures plus the documented Qt/vcpkg/GStreamer PATH. FileSource state/epoch/PCM integration API and tested format list are in `docs/project/streaming.md`.

- Audio validation: `cmake --build build --target StreamingAudioTests StreamingAudioProbe -j12` then `ctest --test-dir build/src/unittests -R StreamingAudioTests --output-on-failure`. PCM tests join quick/exhaustive CTest. The opt-in Windows StreamingAudioProbe emits an owned quiet tone and is separate from automated quick/test:all. Audio platform APIs, clock/queue contracts, exact command and unverified native/cross-device limits: `docs/project/streaming.md`. Linux BUILD_STREAMING additionally requires libpipewire-0.3 >=1.0 and a GStreamer PipeWire plugin with target-object/stream-properties; macOS adds CoreAudio/ScreenCaptureKit audio.

- Media transport validation: `cmake --build build --target StreamingMediaTests -j12`, then `ctest --test-dir build/src/unittests -R StreamingMediaTests --output-on-failure`. The extended registered suite exercises two separate endpoint processes using real broker-validated SDP/ICE and DTLS-SRTP, synthetic changing frames, actual FileSource/PCM, seek/resize, delayed consumption, encrypted-UDP loss and bandwidth emulation. It requires the documented SDK PATH and FFmpeg only for owned test-file generation. `StreamingMediaQuickTests` selects negotiation/pacing/epoch-zero and ordinary audio/video cases for quick check. No windows or audible output are created. `STREAMING_MEDIA_PROOF=<absolute-directory>` saves real decoded output PNGs; Qt Test `-o <absolute-log>,txt` captures full endpoint telemetry. Detailed limits and integration contracts: `docs/project/streaming.md`.

- Streaming policy validation: `cmake --build build --target StreamingPacerTests StreamingContextTests -j12`; quick/exhaustive CTest includes actual pacer admission/departure/expiry/reset guards and authenticated listener/client address publication policy.

- Sender UI validation: `cmake --build build --target StreamingSenderTests deskflow -j12`, then `ctest --test-dir build/src/unittests -R StreamingSenderTests --output-on-failure`. Included in quick/exhaustive checks; requires test-only FFmpeg for an owned 160x96 file and a separate headless DTLS receiver process. Set QT_QPA_PLATFORM=offscreen and QT_QPA_FONTDIR=C:\Windows\Fonts for isolated QWidget rendering on Windows; STREAMING_SENDER_PROOF selects a local screenshot output directory. Tests render the actual embedded StreamLauncher component without constructing MainWindow or accessing user settings/core singleton sockets. Full MainWindow/cross-device capture acceptance remains manual. See streaming.md for file preroll readiness and sender APIs.

- Receiver validation: `cmake --build build --target StreamingViewerTests deskflow -j12`; quick registration `StreamingViewerQuickTests` covers viewer policies and real separate-process file sender/receiver workflows. Exhaustive `StreamingViewerTests` also runs Windows native output/owned-process loopback and requires an enumerated **Steam Streaming Speakers** virtual endpoint; it fails explicitly if absent and never selects another device. Both need test-only FFmpeg and the same Qt/GStreamer PATH. `STREAMING_VIEWER_PROOF=<absolute-directory>` saves real receiver widgets and decoded source references; use offscreen plus the Windows font directory. The tests use isolated private IPC and widgets without MainWindow/settings/current core. Cross-device playback, physical audibility and global input-hook shortcut isolation remain manual acceptance.
- Receiver epoch rule: send Ready on first decoded video before waiting for audio. Preserve one next-due and one latest video frame; acknowledge GUI delivery. Flush both tracks on newer epochs and hold the output clock until the first new PCM is available. Receiver scheduling explicitly adds 40 ms to audio PTS and subtracts the same margin from video presentation time; legacy AudioOutput callers default to zero. This margin contributes to the documented latency/buffering budgets and does not establish physical A/V acceptance. Bind video source identity through encoding and authenticated identity/Opus priming/padding metadata through decoding before appsink can drop buffers; local jitter timestamps can repeat and cannot uniquely identify PCM. Invalid overlapping PCM ends the stream rather than being retried as backpressure.
- Paused seek ordering: keyframe requests target the selected frame's transport running time so a queued older raw frame cannot consume the request. Sender revalidates received playback-command epochs against its current FileSource and rejects overlapping seeks recoverably; broker validation alone cannot close that queued-command race.

- Control validation: `cmake --build build --target StreamingControlBoundaryTests StreamingControlTests StreamingControlLifecycleTests StreamingControlHookTests StreamingControlTransportTests StreamingControlProbe deskflow deskflow-core -j12` (Windows ON). Quick includes policy/lifecycle/actual low-level-hook dispatch boundary tests; exhaustive also includes real exporter/TLS/private-IPC control routing with an explicitly substituted native API boundary. `python tools/control_probe.py` verifies inactive-desktop refusal; `python tools/control_probe.py --verify-core-guard` also refuses if any Deskflow GUI/core/daemon is running. Neither injects input. The headed 20-second owned fixture requires separate approval and user closure of current Deskflow; see streaming.md. Existing running binaries are never stopped or replaced by validation.
- macOS build uses user-local Qt6.10.3/GStreamer1.28.7 with `BUILD_STREAMING=ON`; all registered consumers compile. This supersedes the original Homebrew/OFF-only build. OBJC/OBJCXX languages are enabled in the root `CMakeLists.txt`; enabling them in a subdirectory breaks generation and recompiles `.m` files as ObjC++. C++-only declarations in headers shared with `.m` files need `#ifdef __cplusplus`. Install steps: see memory/mac install notes (macdeployqt, core `install_name_tool`, Developer ID signing).
- Linux X11 control adds pkg-config dependencies `xcb-xinput`, `xcb-xtest`, `xcb-keysyms`, `xcb-randr` when `BUILD_X11_SUPPORT=ON`. Native control uses the exact captured XID/process birth/monitor and current source layout. macOS adds ApplicationServices/Carbon and exact sample ScreenCaptureKit geometry; missing metadata disables mapping. These sources have no local Windows-native validation claim.

- Recovery validation: `cmake --build build --target StreamingRecoveryTests StreamingWindowsIpcTests StreamingEnvironmentTests -j12`; `ctest --test-dir build/src/unittests -R "Streaming(Recovery|WindowsIpc|Environment)Tests" --output-on-failure`. Recovery requires BUILD_STREAMING=ON; Windows IPC and message-only session-notification checks also build OFF. All join quick/exhaustive checks. Session/lease-bound queued commands, initial capture state, backend-error privacy, early-epoch PCM and controller-exit detachment have dedicated regressions. Real isolated launcher screenshots use `STREAMING_RECOVERY_SCREENSHOT=<absolute-png>` with offscreen/font paths. Remote/native acceptance and the macOS lock API decision remain explicit limitations in streaming.md.

- Extended recovery/resources: `cmake --build build --target StreamingRecoveryResourceTests -j12`; `ctest --test-dir build/src/unittests -R StreamingRecoveryResourceTests --output-on-failure`. Windows ON only; real owned FileSource/PCM, private IPC/broker and separate receiver with repeated sessions in one controller. Requires FFmpeg and StreamingSenderTests (build dependency); hidden exhaustive includes it and quick excludes it by streaming-extended label.

- Streaming packaging: Windows packages pin Qt6.10.3/GStreamer1.28.7 and deliberately select SDK OpenSSL3.5.0 for the process after import/export checks. Private plugins/scanner and temporary registries override development discovery. CMake development markers are explicit and build-bound. Packaging rejects stale plugins, forwarded exports and CRT versions older than the compiler; local CRT14.44.35211 covers compiler14.43. See streaming-packaging.md for clean staging, notices and commands. macOS packaging is built and Developer ID signed locally; Linux packaging remains uncompiled. Full UI/clean-machine/device acceptance remains pending.

- Windows package outputs: local portable7Z and MSI build successfully with compatible extracted CRT and owned WiX4.0.6 toolchain. MSI payload inspection is read-only; service installation and full clean-host UI/device acceptance remain manual. Exact local WiX commands are in docs/dev/build.md.

- FileSource timestamps are media stream time derived from each GStreamer sample segment; raw decoder PTS can contain MP4 reorder/edit-list offsets. `StreamingFileTimelineTests` checks both decoded tracks at startup and seek in quick/exhaustive CTest.

- Post-first-frame recovery: authenticated newer video identities without decoded progress for3s terminate both peers with an actionable restart message. Static/paused identities remain valid; initial timeout and total-video-blackhole liveness are separate. `StreamingDecodeProgressPolicyTests` joins quick; `StreamingDecodeProgressTests` joins exhaustive with real selective encrypted-video loss, bilateral Stop/cleanup and same-instance reuse. Current quick/exhaustive selections contain59/66 registrations.

- Automatic receiver acceptance checks: build `StreamingAutoAcceptTests`; `ctest --test-dir build/src/unittests -R StreamingAutoAcceptTests --output-on-failure`. Included in quick/exhaustive checks. Covers private IPC/broker automatic Accept and Stop, visible viewer policy and default/missing audio output. Use Qt offscreen/font paths for hidden rendering.

- Capture destruction: SenderWorker disconnects its capture observer before member teardown because native capture destructors can emit statusChanged. `StreamingCaptureLifetimeTests` joins quick/exhaustive; checks no callback during destruction and normal live-source Stop propagation. Native Mac lifetime4/4 and launcherStructure3/3 now pass; active-media/cross-device acceptance remains pending.

### Historical Mac installation, superseded by coordinated native follow-up

- Installed `/Applications/Deskflow.app` from `temp/stage-1110/Deskflow.app` after repairing incomplete packaging. GUI/core contain the shortened private-IPC endpoint fix. Embedded version remains `1.26.0.9999 (f9cf7f45)`; it does not identify the later IPC edit.
- Private GStreamer 1.28.7 dependencies bundled using the committed packaging script. Local packaging correction: plugins live in `Contents/PlugIns/gstreamer`, with `Contents/MacOS/gstreamer-1.0` as a relative symlink. The dotted directory name was rejected as an invalid bundle by codesign. The 2026-09-21 automatic-acceptance update incorporates this correction into the packaging template.
- Nested code and final bundle signed with the existing Developer ID identity, team `5KGS79Q5Y7`, with hardened runtime. Strict/deep signature validation and dependency closure for 88 Mach-O files passed; no notarization claim.
- Original app retained at `/Applications/Deskflow-pre-20260921.app` and `temp/backups/2026-09-21/Deskflow.app`. Settings/certificate backup: `temp/backups/2026-09-21/settings`. Certificate remains byte-identical; settings were subsequently updated for TLS as recorded below.
- GUI/core restarted and connected to `192.168.137.1:24800`. Private IPC connected and delivered `peerUnsupportedOrInsufficientTrust`. Initial installation kept TLS disabled; the subsequent authorized TLS change below supersedes that coordination state. Authenticated cross-device streaming remains unverified.
- Twelve private media factories loaded successfully with a fresh registry and packaged scanner. Logs: `temp/proof-of-work/install-2026-09-21/`. CTest quick/full checks were not run because the local build/test directory no longer exists. No protected tests changed.

- Subsequent TLS configuration, 2026-09-21: enabled `security/tlsEnabled` and retained `security/checkPeerFingerprints=true`. Added Windows SHA-256 `332081de50450a3eae242c326255a1ff0664aa3e423ab6be81f23160ebe6bf81` to `~/Library/Deskflow/tls/trusted-servers` using `v2:sha256:<hex>` format while preserving existing contents. Pre-change settings backup: `temp/backups/tls-2026-09-21/settings`.
- Restart established the ordinary client connection to `192.168.137.1` with TLSv1.3. No connection error observed. Warnings: missing remote `en` keyboard layout and cursor may not be visible. Physical Windows keyboard/mouse delivery still needs user confirmation because this session has no Windows input control. The separate streaming UI still reports `peerUnsupportedOrInsufficientTrust`. Local configuration/certificate checks: `temp/proof-of-work/tls-2026-09-21/verification.txt`.

### Historical Mac automatic acceptance update, superseded by coordinated native follow-up

- MainWindow enables automatic incoming acceptance after the viewer becomes visible. Embedded launchers/viewers remain manual by default. Audio selects only a native default flagged by the OS; absent defaults require user selection. Duplicate Accept is suppressed; Stop before broker acknowledgement sends Stop. Control grants and authenticated broker admission remain separate.
- Rebuilt all application/test consumers with Qt 6.10.3 and the existing user-local GStreamer 1.28.7 SDK, BUILD_STREAMING=ON. Installed Developer ID signed `/Applications/Deskflow.app`; ordinary client and compatible streaming connection restored. Settings/certificate/trust byte-identical to backup.
- Backup: `/Applications/Deskflow-pre-auto-accept-20260921.app` and `temp/backups/auto-accept-20260921/`. New focused suite: 7 Qt results pass, including native CoreAudio default UID. Mac quick selection: 39/47 pass; eight failures/aborts and 170.26 s duration remain explicit blockers. No protected tests changed. Commands, failures and installed evidence: `docs/project/macos-validation.md`.
- Existing clipboard converter fixes preserved. Owned PNG/TIFF conversion and clipboard restoration passed; cross-device screenshot delivery is still unverified. Local receiver media startup remains blocked by unavailable verifiable macOS lock state. Automatic viewer/Accept behavior was verified through isolated real IPC/broker, not a Windows-origin live stream.

### Coordinated Mac native follow-up, 2026-09-21

- Task-specific user authorization permits Mac Git/build/install despite the general user-only Git rule. Integrated source `e126d7fad7ca96a023d21c25c2d9638507143255` preserves Mac fixes and includes Windows capture teardown fix. Signed installed core identifies `e126d7fa`; prior bundle retained at `/Applications/Deskflow-pre-native-20260921.app`.
- Current Mac toolchain is Qt6.10.3/GStreamer1.28.7 with `BUILD_STREAMING=ON`, superseding the earlier OFF-only Mac notes. `build-validation` passed. Lifetime4/4, native launcher teardown3/3, acceptance7/7 passed. Quick40/48 in91.21s remains failing and over budget; full unrun. See `docs/project/macos-validation.md` for exact commands/failures.
- Native lock/unlock/sleep/wake probes confirm the private key appears only while locked on26.5.1/25F80; public on-console stays true. Private adapter proposal requires explicit approval and remaining session-switch validation. Product admission unchanged.
- Real shadow/opaque screenshot DIB conversion and installed-client bitmap export observed. Windows receive/paste and focus-return remain unverified. Settings/trust/certificate restored byte-identically; ordinary TLS reconnected after sleep. Installed capture needs Screen Recording authorization; streaming peer disconnected after wake. No operational media claim.

- Exclusion persistence validation (Windows): build `ExcludedAppsPersistenceTests`; `ctest --test-dir build/src/unittests -R ExcludedAppsPersistenceTests --output-on-failure`. Four isolated portable-process scenarios cover migration, stock-config cleanup, restart persistence, explicit removal and config-directory isolation. Included in quick/exhaustive checks. Latest hidden quick56/58 in27.76s retains the documented foreground/audio failures; targeted persistence/watcher/hook3/3 passes on the active desktop without creating visible windows.
