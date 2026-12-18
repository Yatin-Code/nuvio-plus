# Nuvio Plus

**The official Nuvio TV experience, rebuilt in native C for fast, responsive TV performance.**

Nuvio Plus is an independent native client written in C on top of **SDL2**, **OpenGL ES 2.0**, and each TV's native media pipeline. The goal is straightforward: deliver **exact visual and behavioral parity with the official Nuvio TV app (`NuvioTVSmart 1.4.9`)** while keeping smooth 60 fps frame pacing, quick startup, and low memory usage on Smart TVs.

> **Status:** Active development. Host functional suites and memory-safety checks are passing, and pixel-by-pixel visual parity against `NuvioTVSmart 1.4.9` is actively being measured and closed route by route. Real Samsung TV hardware and live-account verification remain separate final acceptance steps.

---

## Exact-Copy Parity Progress

Nuvio Plus tracks visual parity against the pinned official `NuvioTVSmart 1.4.9` renderer (`24f6ad7`) using unmasked 1080p (`1920x1080`) per-pixel RGB comparison under matched state, focus, data, and locale.

### Overview (as of 18 Dec 2026)

| Metric | Current State | Notes |
|---|---|---|
| **Target Scope** | **31 routes** (plus **9 shared overlays**), **55 specs** | Full coverage against `NuvioTVSmart 1.4.9` |
| **Routes Paired & Scored (Unmasked)** | **23 / 31 routes** (**25** screen/panel captures) | `account` + `settings` (3 panels) + 21 routes across Batches 1–3; `castDetail` finishing Batch 3; **6** queued (`catalogSeeAll`, `tmdbEntityBrowse`, `folderDetail`, `collections`, `collectionEditor`, `watchParty`); `player` awaiting fresh C-02 recapture |
| **True 0-Diff Unmasked Routes** | **0 / 31** | Pixel-stamping/masking is excluded; genuine font (`Inter`) & `Material Icons` resource alignment is required for 0-diff |
| **Guest Sign-In & Back Flow (C-01)** | **Implemented & Verified** | `Continue without account` / `Continuar sin cuenta` (`auth_qr_continue_without_account`) synced across **29 languages** (`6,671` keys); persisted device flags + Back navigation pass host tests |
| **Playback Teardown Stability (C-03)** | **Fixed & Verified** | Joinable intro/parental workers + OpenSSL pre-load pass `posplay` + 4 consecutive `ASan + UBSan` runs (exit `0`, zero findings) |
| **Host Functional Suites & Syntax** | **Passing** | `login_nuvio`, `clone02_nuvio`, `clone02_panels_shot`, `biblioteca_nuvem`, `posplay`, and `-DNV_TPK` syntax checks exit `0` |
| **Hardware & Live Account Gates** | **Pending TV Run** | Specs 47, 48, 53, 54, 55 (Samsung TV decoder/resume, P2P, remote delay, frame pacing) and live-service flows |

### Measured 1080p Unmasked RGB Scores

All scores below reflect genuine native C rendering against headless Chrome captures of `NuvioTVSmart 1.4.9` (`24f6ad7`) with **no screenshot masking, cropping, or tolerance**:

| Route / Panel | Unmasked RGB Match | Differing Pixels | Primary Remaining Gap |
|---|---:|---:|---|
| `addonOrder` | **99.10%** | 18,658 | `JetBrainsSans` vs `Inter` font & offline icon font |
| `detail` | **99.01%** | 20,573 | Extra `...` overflow button, `"No synopsis."` vs `"No description."`, font |
| `syncCode` | **98.91%** | 22,520 | `JetBrainsSans` vs `Inter` font & offline icon font |
| `catalogOrder` | **96.90%** | 64,269 | Font & icon resource alignment |
| `serverConnection` | **95.80%** | 87,009 | Font & icon resource alignment |
| `discover` | **92.04%** | 165,051 | Font, icon, and layout delta |
| `authQrSignIn` (`es`) | **92.01%** | 165,614 | Guest label matched; font/icon alignment remains |
| `account` (signed out) | **90.05%** | 206,221 | Rail scroll within 1 px; font/icon alignment remains |
| `plugin` | **87.87%** | 251,471 | Font/icon + layout delta |
| `authSignIn` | **85.67%** | 297,117 | Initial focus lands on password instead of email + font/icon |
| `essentialAddonSetup` | **84.48%** | 321,893 | Font/icon + visual delta |
| `experienceModeSelection` | **84.40%** | 323,433 | Font/icon + visual delta |
| `library` | **81.66%** | 380,319 | Font/icon + layout delta |
| `debrid` (Settings) | **69.42%** | 634,181 | Rail within 1 px; font/icon + panel spacing |
| `playback-expanded` (Settings) | **61.17%** | 805,099 | Rail within 1 px; font/icon + row alignment |
| `supportersContributors` | **59.83%** | 833,027 | Font/icon + view layout |
| `animeskip` (Settings) | **54.46%** | 944,292 | Rail within 1 px; font/icon + panel layout |
| `licensesAttributions` | **54.29%** | 947,883 | Font/icon + view layout |
| `plugins` | **39.48%** | 1,254,877 | Layout & empty-state alignment |
| `home` | **35.58%** | 1,335,820 | Official captured mid-spinner vs empty native seed |
| `profileSelection` | **0.34%** | 2,066,645 | Native dark theme vs official light gradient |
| `trakt` | **0.14%** | 2,070,615 | Initial focus on Trakt vs MDBList + leading icon tiles |
| `debugConsole` | **0.02%** | 2,073,178 | Native App log overlay needs redesign to match `ConsoleDebugScreen` |
| `search` | **0.001%** | 2,073,574 | Background shade, placeholder copy, blank leading icon |
| `stream` | **0.000%** | 2,073,600 | Official captured loading state vs native stream sheet |

> **Why are layout-matched screens not at 100.00% yet?** Native C builds currently render `JetBrainsSans` via SDL/TTF while the official app renders `Inter`, and the offline official fixture lacks the `Material Icons` webfont. Swapping native rendering to the matching font/icon assets and closing the layout/theme gaps above are the active C-02 focus.

---

## Features & Scope

- **Account, Onboarding & Sync:** QR and email sign-in, guest entry (*Continue without account*), server connection & sync code flows, PIN-protected profiles, per-profile Trakt and Simkl tracking, and Nuvio account sync.
- **Home & Discovery:** Modern, Classic, and Grid Home layouts, trailer hero, Continue Watching, Collections & Collection Editor, Discover filters, Search, Cast detail, TMDB entity browsing, and Library / Cloud Library.
- **Media Servers & Add-ons:** Stremio add-ons, Nuvio plugins runtime, catalog/provider ordering, and Jellyfin / Emby / Plex media server integration.
- **Native Playback Pipeline:** Hardware-accelerated video output on TVs (HDR10 / HDR10+ on Samsung, Dolby Vision on MP4 on supported devices, audio passthrough, optional DTS audio fallback via LGPL FFmpeg), debrid providers (Real-Debrid, TorBox, Premiumize), `libass` ASS/SSA subtitle rendering, skip intro/credits, Next Episode prompts, and Watch Party.
- **Performance First:** Designed around minimal main-thread blocking, bounded texture caching, and native C rendering (`SDL2` + `GLES2`).

---

## Supported Platforms

| Platform | Target / Package | Status |
|---|---|---|
| **Samsung Tizen 6.0 – 9.0** | Native `.tpk` (`NuvioTpk60`, `NuvioTpk65`, `NuvioTpk`) | Primary parity target; host & Tizen syntax passing; TV acceptance pending |
| **Samsung Tizen 4.0 – 5.5** | Native `.tpk` (`NuvioTpk40`) & WebAssembly `.wgt` (5.5+) | Supported in build tooling |
| **LG webOS 3+** | Native `.ipk` (`SDL2` + `GLES2` + TV media pipeline) | Supported in build tooling |
| **Android TV & Mobile** | APK (`SDL2` + `GLES2` + `libmain.so`) | Supported in build tooling |
| **Linux & macOS** | Desktop UI preview (`--preview` guest browse) | Used for host verification & automated 1080p capture suites |

---

## Building & Testing

### Desktop UI Preview (Linux / macOS)

Install `sdl2`, `SDL2_image`, `SDL2_ttf`, `glesv2`, `egl`, and `zlib` development packages (plus a C compiler and `pkg-config`), then run:

```bash
bash tools/linux.sh --build    # Compile the Linux desktop preview binary
bash tools/linux.sh --preview  # Browse the UI without signing in (no video playback)
bash tools/mac.sh              # Build and run UI preview on macOS
```

### Target Packages

```bash
bash tools/tpk.sh              # Build Samsung Tizen native .tpk packages (Docker + .NET 8)
bash tools/tizen.sh            # Build Samsung WebAssembly target
bash tools/tizen-wgt.sh        # Package Samsung WebAssembly .wgt
bash tools/release-samsung.sh  # Build and verify all Samsung release packages
bash tools/arm.sh --ipk        # Cross-compile LG webOS .ipk in container
bash tools/android.sh          # Build Android TV / Mobile APK
```

### Host Parity & Regression Suites

Automated C/shell test harnesses in `tests/` validate layout, state transitions, settings persistence, i18n, and memory safety (`ASan`/`UBSan`) on the host:

```bash
bash tests/login_nuvio.sh
bash tests/clone02_nuvio.sh
bash tests/posplay.sh
bash tests/biblioteca_nuvem.sh
```

### Local Configuration & Secrets

Server URLs and public client identifiers are **never stored in Git**. Local builds optionally read an untracked `local.properties` file via `tools/env.sh` (excluded by `.gitignore`).

---

## Disclaimer & License

- **License:** Source code in this repository is licensed under the [GNU General Public License v3.0](LICENSE).
- **Attribution:**
  - Settings UI icons use [Lucide](https://lucide.dev) (ISC license; see `deploy/app/art/icones/lucide/`).
  - Optional DTS audio fallback builds bundle [FFmpeg](https://ffmpeg.org/) libraries under **LGPL 2.1 or later** (`tools/build-dts-ffmpeg.sh`).
- **Trademarks & Independence:** Nuvio Plus is an independent native rewrite and is not affiliated with NuvioMedia, Stremio, Samsung, LG, or any media/debrid provider. The `"Nuvio"` name, logo, and wordmark belong to their original authors; runtime metadata and artwork belong to their respective owners.
- **No Content Included:** Nuvio Plus is a media player client only. It ships with no content sources and does not host, index, or distribute any media.
