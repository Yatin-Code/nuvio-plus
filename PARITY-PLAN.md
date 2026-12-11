# Nuvio Tizen 6 — working checklist (screen by screen)

Source of truth: `nuvio-tizen6-screen-matrix.md` (approved 2026-11-28), 34 ordered steps
in four groups. This file is the live mark sheet; it does not replace the matrix.

**Official reference restored 2026-11-30:** `refs/NuvioTVSmart/` now holds the
NuvioTVSmart 1.4.9 tag (downloaded from the public repo, 48M). Earlier checkpoints
that were marked with "reference tree absent" (01.1, 04.6) can now be re-read
against the actual JS/CSS; their old marks stay as written until rechecked.

## Code audit — 2026-12-09 (against main `c773a79`)

Recount of this file's checkbox rows: **36 checked `[x]`, 11 unchecked `[ ]`,
31 partial `[~]`, 3 TV-blocked `[!]`** (36 of the 47 `[x]`/`[ ]` rows done).
The 11 unchecked: 3 TV-only (01.5 cold launch/resume, 04.8 autoplay +
Continue Watching prompt, 05.6 exit/resume same title), 1 backend-blocked
(25 collection editor — the native store has no collection write API,
`colecoes.h:19`), and the 7 shared umbrella rows in the Dialogs section,
each with its named sub-item residuals on its own line.
This audit rechecked rows 26, 30 and 31 against the main code and corrected
their stale notes: Appearance AMOLED Mode / Pure Black Surfaces are in
`ajustes.c` (`AJ_AMOLED_MODE`/`AJ_AMOLED_SURFACES`, Wave 1 integrated to
main); Watch Party realtime, presence statuses, playback sync, applied
rate nudge, coordinator wait-for-members and shared-stream broadcast are in
`festa.c` + `player.c` (commits `39e2106`, `c773a79`); the Ambient slide is
logo-or-title + genres only (`descanso.c`, commit `6d5bf70`). Shared rows
1–5 had no code change after pass 2 (REPORT.md pass 3), so their notes
stand. Latest clone `.tpk` build: GitHub Actions run 48334720569
(`c773a79`) SUCCESS, artifact `NuvioTpk60-clone` 37.1 MB. No box was
flipped by this audit: TV-only and live two-session checks cannot run on
this host (no Samsung TV or Tizen runtime here).

## GitHub issue lanes — Forge / Rivet (2026-12-10)

All 34 open issues on `Yatin-Code/nuvio-native-tizen` (one per checklist step,
created 2026-12-09) are split 17/17 below. The GitHub labels `agent:forge` /
`agent:rivet` mirror this table (applied 2026-12-10 via the repo credential;
the GitHub MCP/`gh` route still returns 404 for this private repo). Existing
lanes from issue comments were kept: Forge had #2, #4, #5, #21 (plus the actor
page #20 work below); Rivet had #32. Rules: one writer per file; progress is
commented on the issue, but an issue closes only when its slice is finished
and verified; Forge reviews and integrates, Rivet implements his lane in his
own worktree/branch (`rivet/parity-issues`), Forge in `forge/parity-issues`.

**Forge (17):** #1 Startup and shared navigation · #2 Modern Home (list-picker
landed `c7d06b0`) · #3 Movie details · #4 Source chooser (populated-sheet
fixture `5952c57`) · #5 Player (seek-bar chapter marks `d83a7a3`; other parts
already merged to main) · #6 Series details · #7 Account and sign-in · #9 Sync
code · #12 Add-ons manager · #14 Reorder Home catalogs · #16 Classic and Grid
Home · #17 Search · #18 Discover · #19 Catalog see-all · #20 Actor/person
details (typography `d3af92f`, expanded-bio hint `b33e94f`, count badge) · #21 TMDB entity
browse (error-frame recapture fixed) · #24 Collection folder.

**Rivet (17):** #8 Custom server · #10 Profile chooser and editor · #11
Experience and initial layout · #13 Essential add-on setup · #15 Add-on source
order · #22 Library · #23 Collections · #25 Collection/folder editor (still
backend-blocked: no native collection write API) · #26 Settings · #27 Media
Servers · #28 Tracking/Trakt · #29 Plugins · #30 Watch Party · #31 Ambient
Mode · #32 Supporters & Contributors (`3280685`, `7c65610`, `8da0748` pushed
on `rivet/parity-issues`, issue commented, left open) · #33 Licenses &
Attributions · #34 Debug console and About.

**Forge lane start audit — 2026-12-10** (all 17 triaged against their GitHub
gap lists; slices landed this round marked with their commit subject):
#17 Search start typography aligned (34/500 input, tertiary placeholder,
24px secondary empty-state line; `busca_shot` is macOS-only so no capture on
this host) · #19 See-all return-focus exercised proof added to
`tests/home.sh` (opens from the verTudo card with catalog identity, Home
focus intact; suite EXIT=0) · #20 born/age copy localized (`Nascimento` /
`%d anos` keys, official strings.xml wording in all tables; detail suite
token lines ok) · #5 speed-picker list top 143px -> 120px so the last row's
sub-label no longer clips (`nuvioSpeedTopo()`, player suite PASS both modes;
no shot scene exists for the dialog, arithmetic recorded in row 05.4).
Verified already-landed, no new code needed: #6 external-ratings row above
synopsis (`9a10392`, p20-06 asserts), credit line and shuffle hero button
exist flag-on (remaining: hold menus with no official frame, star rating
with no backend, 06.4 live comparison) · #9 implemented, TV check pending ·
#21 complete host-side, TV/live pending. Remaining host work queued in lane
order: #24 official folderDetail screen (CSS/JS now in refs: sticky header,
tabs, follow hero; native still opens the See-all overlay, needs its own
screen slice) · #3 footer-digit measure pair (recapture via
`detalhe_glass_shot`, same footer content both sides) · #18 populated/error/
loading Discover captures · #16 Grid like-for-like with Continue Watching ·
#2 Continue Watching hold-menu action set + 02.11 Next Up/empty visuals ·
#12 remaining row icons/fade (native primitives missing) · #7 custom-server/
guest routes (backend) · #14 store-blocked items (pinToTop field,
customTitles store, media-server catalogs, account writer by design).
TV-only, nothing host-doable: #1 (01.5 cold launch/resume, 01.6 timing) ·
#4 empty/retry on-TV compare · #9 TV check · #21 TV/live checks.

**Forge lane update — 2026-12-10 (later):** #17 `busca_shot` runs on Linux in
both modes (EXIT=0, 24 scenes) and the flag-on empty state passes the measured
side-by-side vs `17-search.png` (residuals: glyph stroke/metrics only) ·
#3 footer-digit measure pair done: duration style 32px -> 24px tabular
(digits 23px -> 17px band vs official 18px; detail suite 03.3 line ok) ·
#24 folderDetail scoped from official CSS/JS (header/tabs/rows tokens and the
`vertudo_colecao` entry recorded in row 24; own screen slice next, fixture
frame first). Still queued: #18 populated/error Discover captures · #16 Grid
with Continue Watching · #2 Continue Watching hold menu · #12 row icons/fade.

**Forge lane update — 2026-12-10 (later, full-lane push):** strict rule from the
user applied to both lanes (captures + fix loop, no stale comments; Rivet
messaged the same). Landed: #24 flag-on folderDetail TABBED_GRID slice in
`vertudo.c` (see row 24) · `vertudo_shot`/`explorar_shot` ported to Linux
offscreen (ES context, `NUVIO_FLAG=1`, ffmpeg PNG) + missing-portrait fallback
· #18 Discover-mode scenes in `explorar_shot` (loading via slow-host seed,
settled empty via invalid host; flag-on EXIT=0) · `homelayouts_shot` gains
`NV_HOME_EXP=1/2/3` (profile experience choice the flag-on renderer reads) +
Linux PNG conversion, giving true flag-on Modern/Grid captures with the seeded
Continue Watching row. Assessed, no cheap host slice (recorded, not stale):
#12 row icons/fade still need native primitives in `addonsui.c` · #7 host row
is [x] Wave-1; remaining is on-TV email entry + live · #14 `pinToTop`/
`customTitles` store fields still absent (`catalogos.c:26-38` dormant lock;
local pin exists at `colecoes.h` `col_local_pin_definir`, wiring it into the
order screen is the next slice) · #17 populated-results and #20 populated/
expanded official frames still to generate from the official fixture.

**Forge lane update — 2026-12-10 (byte-exact loop, Folder/Grid/Discover):**
same-fixture 1080p captures re-measured after fixes (native left, official
right; captures git-ignored under `build/parity-review/2026-12-10/`):
· #18 Discover settled grid (`explorar_shot` scene 9, EN + Branco theme,
local catalog fixture, 18 muted posters so row 3 peeks like the official
frame): 97.49% pixels exact, PSNR 26.97 dB vs `official-18`. Fixed this
round: white focus ring + 106px pickers + real chevron polygon, content
right padding 64 (tracks end x=1856), row pitch 400, watched badge (ink =
on-secondary #111 on #f5f5f5, 28px Material check polygon, 2px border
inset, layered shadow), title glyphs shifted to the measured y=33.
Residual: SDL_ttf glyph AA/metrics and the gaussian badge shadow (layered
discs approximate it) — renderer-class, not geometry.
· #24 Folder (`vertudo_shot` grade-painel vs generated `official-folder`,
same Netflix/Oscar fixture and deploy poster art): 49.4% pixels exact,
PSNR 25.95 dB whole-frame; header crop 95.4% exact. Poster interiors:
mean abs diff ~10/channel at shift (0,0) — browser image downscaling vs
GLES mip filtering, geometry/crop aligned (pitch 304 after right padding
64; eyebrow letter-spacing 0.08em added, title glyphs -4px to y=98).
Residual: poster resampling + tab-label font metrics (~6% narrower).
· #16 Grid (collapsed rail, EN; official frame carries live data, so this
is a structure/state comparison, not same-data): CW cards now official
geometry (326x186, pitch 342, no focus growth — CSS transform:none),
hero 443 + rows at 461 (title glyphs y=468 vs official 467), collapsed
rail reserves no 144px offset, EN badges ("1h 30m left"), no IMDb chip,
episode kicker/title/subtitle copy block. Data (hero art/title, posters)
still differs by fixture.
Checks: explorar_discover/cwhome/vertudo_estado/vertudo_pag/home EXIT=0
(both modes where the suite loops; legacy compile included);
home_classico_nuvio link failure (`registro_abrir_console`) reproduced on
the clean tree — pre-existing, untouched. Byte-identical PNG files are not
claimed: encoders, font rasterization and image resampling differ between
the web renderer and the native GLES/TTF stack; residuals above are the
measured remainder. TV remote/live checks remain the user's.

**Forge lane update — 2026-12-10 (bytefix loop 2, #18/#24/#16):**
· #18 Discover settled grid: 97.49% -> **98.73% pixels exact, PSNR
26.97 -> 29.84 dB** vs `official-18-discover-loading` (same fixture).
Fixed: picker rect y=139 + focus ring 4px + straight-edge paints (ring
rows 139-142 full, fringe rows/cols repainted to bg/black); watched
badge disc drawn 36px (full-res disc measures the official 34px), check
rasterised in square 0.25-step slices (dark core <60: 175 -> 235 px vs
official 270), shadow rebuilt as 11 layered discs dy=14 (official
profile 27/28/29/30/31/32/33 in ~3px rings, was plateaus 31/28/25);
card straight edges repainted (right/bottom AA fringe 7/24 and left 30
gone); card columns 4-5 +1px (official starts 1265/1569 measured);
chevron slices square (filled >90: 42 -> 47 vs official 56).
Residual: SDL_ttf vs browser text (InterDisplay vs Inter var + subpixel
AA; title/subtitle/label glyph edges), badge disc/shadow AA rings,
rounded corners. Renderer-class, not geometry.
· #24 Folder: header crop (0..233) 89.7% -> **97.37% exact**; whole
frame 49.39% -> 50.10%, PSNR 25.95 -> 26.91 dB. Fixed: native
"Exibição" pill no longer drawn in the flag-on folderDetail unless the
cursor moves onto its slot (official frame has none there); eyebrow
tracking 1.44 -> 2.19 (glyphs end x=164 as official); folder title +1px
(N glyph x=52 as official). Residual: poster resampling (browser
downscale vs scaled-decode + LINEAR, mean ~10/channel in poster
interiors — dominates the whole-frame number) and tab-label font
metrics (pills 9-11px narrower, InterDisplay vs Inter).
· #16 Grid (structure vs `official-16`, which carries live data — a
same-fixture official Grid frame is still not generated): CW row title
was falling back to the legacy 33px style; now TXT_W20_24B (24/600)
like the catalog rows, CW header height 44.8 and CW gap-after 40
(files `estiloTituloFil`/`alturaCabecalhoFil`/`fileiraGapDepois`,
gridContinue branches only; `home_layout.c` assert updated to the
measured 40). Measured after: CW title glyph box (25,467,233,489) vs
official (25,467,228,489); row-2 title (25,738,206,759) vs (24,738,
207,759) — position/size match; CW card tops 500-501 vs 505, poster
tops 772 vs 778 (~5px font-inset class). Hero art/title, CW episode
copy, rank badges and the collapsed-sidebar home disc remain
data/state-dependent (fixture has no episode/rank data; official frame
focus state differs).
Checks: explorar_discover/cwhome/home/vertudo_estado/vertudo_pag
EXIT=0 (both modes via the suites); syntax -fsyntax-only both modes
EXIT=0 (explorar.c/vertudo.c/home.c); captures under
`build/parity-review/2026-12-10/bytefix4/`. Byte-identical is NOT
claimed and #18/#24/#16 stay open: text rasterisation (different font
files + subpixel AA), poster resampling and the missing same-fixture
official Grid frame are the measured remainder. TV remote/live checks
remain the user's.

### Grid, Discover and Folder capture fixtures (2026-12-10)

- The reference is NuvioTVSmart 1.4.9 at `24f6ad7`. The browser pages use
  its real render functions with synthetic catalog data and artwork already
  in the native test resources. The viewport is 1920×1080, device scale 1.
- The Grid harness `tests/homelayouts_shot.c` exports the rows and playback progress
  it actually renders when `NV_GRID_FIXTURE` names an output file.
  Set `NV_HOME_EXP=2 NUVIO_SHOT_EN=1 NV_MENU=1` and compile with
  `-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME`. Run the reference page
  `tests/home_grid_reference.html` alongside the exported `grid.tsv`.
  The second focus state uses `?focus=right` and keeps the hero fixed.
- The Discover reference `tests/discover_reference.html` reads the same local catalog
  JSON as `NUVIO_DISCOVER_BASE` in `tests/explorar_shot.c`. The
  `?art=placeholder` mode shows the same 18 items with blank poster art.
  Set `NUVIO_DISCOVER_POPULATED=1` for the native capture with real
  fixture artwork. The capture waits for every poster texture. Use
  `?state=empty`, `?state=loading`, or `?art=placeholder&picker=type`
  for the empty grid, loading spinner at 1000 ms, or open Type picker.
- Serve these fixtures from `build/parity-review/2026-12-10/bytefix5/fixture-inter/`.
  It maps the release's `css`, `js`, `res` and `assets` plus the native
  `deploy/app/art`. Its local `inter.css` mirrors the release's Inter
  variable face so the browser does not capture a fallback font. Use
  `NUVIO_FOLDER_SETTLED=1` with `vertudo_shot` for a Folder capture
  that checks the fixture's poster textures before saving. The browser
  page `tests/folder_reference.html` likewise checks that all 12 posters have
  decoded. Its capture has zero RGB differences against the settled Folder
  reference from the first pass.

### 1080p results from matched fixtures

| Screen | Exact RGB pixels | Mean RGB difference | Open items |
| --- | ---: | ---: | --- |
| #18 Discover with placeholder art | 98.63% (28,362 differing) | 0.45 / 255 | Text edges, chevrons and watched badge edges |
| #18 Discover with 18 loaded posters | 55.43% (924,130 differing) | 1.95 / 255 | Poster filtering, text, provider genres and live TV navigation |
| #24 Collection Folder with 12 loaded posters | 51.27% (1,010,558 differing) | 2.87 / 255 | Poster filtering, typography, `FOLLOW_LAYOUT` and on-TV behavior |
| #16 Grid with Continue Watching | 20.90% (1,640,138 differing) | 5.61 / 255 | Artwork filtering, headline and progress rendering, Classic and on-TV behavior |

The Discover placeholder comparison improved from 60.54% against this same
1920px browser reference after the horizontal spacing and background were
corrected. The earlier 98.73% result used a different, cropped reference.
Folder moved from 50.14% to 51.27% against the settled Inter reference,
with the header reaching 98.05%. Grid Right keeps the first hero pixel
identical to its own pre-press capture and advances focus to episode S1 E4
without moving the visible shelf. Its full-frame match against the official
Right state is 20.90%. Side-by-sides and difference maps are in
`build/parity-review/2026-12-10/bytefix5/deliver/`.

Host checks passed for Home in both modes, the opt-in Continue Watching
menu suite, Discover in both modes, Folder state and pagination, and final
Linux C syntax in both modes. All three capture programs rendered with
GLES. Samsung Tizen runtime, live account data and a fresh GitHub Actions
package remain open. #16, #18 and #24 remain open.

#### Follow-up on loading, pickers and the Folder grid

| Matched frame | Exact RGB pixels | Mean RGB difference |
| --- | ---: | ---: |
| #18 Discover empty | 99.22% (16,120 differing) | 0.43 / 255 |
| #18 Discover loading at 1000 ms | 99.16% (17,413 differing) | 0.47 / 255 |
| #18 Discover open Type picker | 96.84% (65,567 differing) | 0.60 / 255 |
| #24 Collection Folder with 12 loaded posters | 53.45% (965,363 differing) | 1.92 / 255 |

Discover retains the official empty-results message while the first request
loads, with the spinner centered under the grid. The first-load spinner ink
occupies x930–990 and y413–436 on both captures. The Type picker follows the
number of choices, with a two-choice height of about 181 px, down from the
fixed 620 px native menu. Residuals include text edges and the blurred menu
shadow. In Folder, the 15 px scrollbar gutter and pixel-aligned poster art
reduce the mean RGB error from 2.87 to 1.92 per channel. The header's
98.08% exact result for y0–223 is unchanged. Rendering differences remain
in the poster art. See `bytefix5/second-pass/` for the native captures.

Discover now treats selecting the active Type, Catalog or Genre option as
dismissing the picker. The capture harness selects a second movie catalog,
confirms the active Movie type and asserts the loaded catalog revision is
unchanged. The assertion failed on the prior renderer and passed after the
fix. The Type picker capture still measures 96.84% exact pixels.

#### #24 Folder Follow Layout and Rows

The account pull and packaged collection import now carry the collection's
`viewMode` into the existing `vertudo_colecao()` route. A real TV folder
opens Modern-style source rows for `FOLLOW_LAYOUT` or when the Home
preference is Modern. Otherwise it uses the saved Rows or Tabbed Grid mode.
This follows `folderDetailScreenMethods-01-get-route-state-key.js:167–169`.
Each source has its own load state and row. Legacy still opens the same
screen for all three saved modes. The legacy fixture renders produced
identical PNGs for all three.

| Same 1920×1080 fixture | First pass exact RGB | Fixed pass exact RGB | Mean RGB error before → after |
| --- | ---: | ---: | ---: |
| Follow Layout, first poster focused | 34.75% | 36.19% | 7.63 → 6.39 / 255 |
| Rows, first poster focused | 31.56% | 34.65% | 4.77 → 2.38 / 255 |

The source rows use the same 12- and 4-item fixture pages and local art in
the browser and native captures. The Rows title now spans x100–287,
y382–429 in both. The Follow Layout title still ends 3 px wider and 2 px
lower. Follow Layout also differs in backdrop brightness and poster
resampling. Rows still differs in poster resampling, focus borders and
text rasterization. Captures and RGB difference maps are under
`build/parity-review/2026-12-10/folder-modes/`. Use
`folder_reference.html?layout=follow|rows` and `NUVIO_FOLDER_MODE=FOLLOW_LAYOUT`
or `ROWS` with the native shot harness. In the same harness, `modern`
with a saved Tabbed Grid mode produces the identical Follow Layout PNG.
Native assertions pass for source identity, D-pad focus and return to the
previous column, OK opening a title, and Back leaving the folder.

The official All tab and automatic in-row pagination are still open. The
native preview keeps a 12- or 20-item row limit and opens the full source
at the end when more items are available. Hold-menu behavior and Back
after returning from a real title, live TMDB/Trakt and add-on rows, and
real Samsung rendering and remote timing still need verification. ARM
Tizen syntax, the collection store and both pagination modes passed.
The supplementary Linux exhibition harness stops on a Timeline cell
overlap that also reproduces on the starting revision.

#### #18 Discover genre options

The flag-on picker now reads the selected catalog's `extra.genre.options`
from the native manifest cache and sends the declared value unchanged to
the catalog loader. This follows `discoverScreenMethods-01-clear-closing-picker.js:295–305`.
The 1080p placeholder fixture uses the official renderer and the same
`discover-manifest.json` as the native picker. The open Genre menu
measures 96.54% exact RGB pixels with mean error 0.97 / 255. Text edges,
menu shadow and the precise poster columns still differ. Captures and
the difference map are under `build/parity-review/2026-12-10/discover-genres/`.

The native D-pad test confirms the second declared option
`Experimental & Noir` and receives the one-title response for that
encoded path. The headless Back check passes with the flag on and off.
To reproduce, load `discover.html?art=placeholder&picker=genre`, serve
`tests/fixtures/discover-manifest.json` as `discover-manifest.json`, and
serve `discover-genre-result.json` at the first filtered request
`catalog/movie/movies/genre=Experimental & Noir&skip=0.json` under the
same sample native catalog base. Set `NUVIO_DISCOVER_GENRE_BASE` to that
base for `explorar_shot`. Catalogs still come from native published
rows, so live-only catalog availability and TV navigation remain open.

#### #16 Classic and Grid Home

Classic now uses the official Continue Watching card treatment already
used by Grid, including artwork without focus scaling, the time badge,
episode code and subtitle, and a 3 px progress strip. Its 432×247 px
outer box and 428×243 px image match the browser measurements. Classic
also shares Grid's hero copy with the rating and year on one line.
Grid's first progress fill now occupies y684–686 in both renders.

| Same 1920×1080 fixture | Previous exact RGB | Current exact RGB | Mean RGB error before → after |
| --- | ---: | ---: | ---: |
| Classic with Continue Watching | 6.82% | 8.58% | 60.04 → 56.12 / 255 |
| Grid with Continue Watching, first card | 20.92% | 20.94% | 5.69 → 5.43 / 255 |

Grid still differs in artwork filtering, fonts, focus border color and
spacing. Both retain open TV navigation and timing checks. Evidence for
this pass is under `build/parity-review/2026-12-10/classic-continue/`.
Run `home_grid_reference.html?layout=classic` with the same exported
`grid.tsv`, and set `NV_HOME_EXP=3` in the native capture harness.
The Classic test checks layout choice persistence and card sizes.
Both flag modes passed when linked against their corresponding Linux
objects. The shell harness now uses one flag mode across all its
objects, including the settings and console modules.

#### #16 Classic Home geometry follow-up

The matched fixture measures a 444 px browser hero and its first shelf
starts at y462. The native hero now uses those dimensions, the centered
cover crop and the browser's vertical gradient. Source:
`components-12.css:426–439`, `components-13.css:284–297,335–345` and
`components-15.css:195–221`. The catalog shelf includes 8 px of track
padding and its portrait art has the 4 px combined card and frame inset
defined in `components-14.css:79–161`. Classic row headings use white.

| Same fixture at 1920×1080 | Exact RGB pixels | Differing pixels | Mean RGB error before → after |
| --- | ---: | ---: | ---: |
| First Continue Watching card focused | 639,101 / 2,073,600 (30.82%) | 1,434,499 | 56.121 → 3.648 / 255 |
| Second card focused, shelves from y444 | 563,967 / 1,221,120 (46.18%) | 657,153 | 59.471 → 3.380 / 255 |
| First catalog row region, y800–1079 | 243,703 / 537,600 (45.33%) | 293,897 | 58.796 → 2.787 / 255 |

The first pair uses identical exported titles, playback progress and
artwork. Native D-pad input reached Continue Watching column 0 and
Right moved to column 1. After that movement the native hero intentionally
follows the focused title, while the web fixture keeps the initial hero.
The full second pair has 563,975 matching and 1,509,625 differing pixels.
The Continue Watching heading ink starts at y468 native and y467 web.
The catalog heading starts at y829 native and y827 web, measured as the
first row with more than five near-white glyph pixels. Text wrapping,
poster and background resampling, focus border, and native TV navigation
and timing remain open. The Classic test passed with the feature on and
off, and ARM Tizen syntax passed for both. The browser and native frames,
side-by-sides, and pixel count log are in
`build/parity-review/2026-12-10/classic-geometry/`.

## Strict parity implementation — 2026-12-03

**Review update — 2026-12-05:** Rivet's original Media Servers draft was
separate from `nuvio-yatin-sync` and predated integrated Custom theme and
clipping changes; a scoped replacement patch was subsequently integrated.
The draft's recorded Settings shell and Add-ons test exit files both report
zero; these results do not establish visual parity or live-server behavior.
Forge's review of the scoped patch found that editing an address writes the
provider configuration before Connect, and that Sign out has no confirmation.
The connected-provider action also checks draft credentials before reaching
its reload path. Rivet's revised patch addresses those issues, but Forge's
review found that the first Connect only starts address verification and
returns without starting sign-in. A further revision must cover asynchronous
verification, login, cancellation and the one-server-per-provider limit before
integration. The next revision adds asynchronous sign-in and in-memory rollback,
but the probe can write the staged identity before authentication succeeds;
a crash could lose the previous account. The Settings tests simulate the
backend. Rivet revised the patch to leave the old file untouched during
verification and use an atomic, flushed commit after authentication. Forge
applied it provisionally to `nuvio-yatin-sync` and reran both Jellyfin and
Emby fake-server backend suites successfully in both flag modes, including
process-interruption/reload cases. Host Tizen-mode syntax passed for both
changed C files in both modes; SDK and real power-loss checks remain open.
Three independent full Settings runs were terminated before finishing. The
Custom theme runner initially failed its flag-on link because its hard-coded
object cache predated the new backend functions. Rivet supplied a fresh-cache
runner and Forge integrated it. The first combined rerun found that the
Add-ons test still selected the new Media Servers row; Forge restored Rivet's
test update and reran the complete combined suite. Custom, Media Servers,
Settings shell and Add-ons all passed in both modes (exit 0), including
Add-ons return focus. Host syntax and `git diff --check` also passed. The
existing 1080p add-form capture exposed an extra heading and subtitle. Rivet's
scoped fix is integrated: media views omit both, while the Content & Discovery
root keeps them. The [reviewed comparison](build/parity-review/2026-12-03-strict/27-settings-media-add-server-heading-comparison.png)
still shows shorter native rows and a different focus ring. Forge independently
reran all four Settings suites in both modes (exit 0), host Tizen-mode syntax
in both modes and `git diff --check`. SDK and TV checks remain open.
Current-provider controls, confirmed
removal, multiple servers per provider, a fresh visual capture, live-server
authentication and Samsung TV checks remain open; no strict parity sign-off.
The official connected-server view (`settingsMediaServersSection.js:108–198`)
includes per-server toggles, library selection and refresh, sign-in again,
and removal with a confirmation defaulting to Cancel. Native provider APIs
expose library refresh and account removal (`src/jellyfin.h:165,194,245–258`);
the connected view and confirmation still need implementation and tests.
Rivet's separate form-layout review is in progress; a follow-on management
slice has been queued. No live account or TV operation has been attempted.
Rivet's initial connected-management draft added refresh, reauthentication and a
Cancel-first removal dialog, but remained isolated: Forge found it drew the
server heading before Back, whereas the official renderer places Back first.
A matched official fixture and a profile/account-bound removal confirmation
with stale-confirmation coverage were requested before integration.
Rivet's revised slice corrects that order and binds removal to the displayed
profile session, provider and account; Forge integrated it and independently
reran `settings_media_servers_nuvio.sh` in both modes (exit 0), plus host
Tizen-mode syntax and `git diff --check`. The suite covers Refresh, Sign in
again, Cancel, confirmed removal and stale profile/provider/account states.
The [connected-view comparison](build/parity-review/2026-12-03-strict/27-media-management-comparison.png)
and [confirmation comparison](build/parity-review/2026-12-03-strict/27-media-removal-comparison.png)
use fake provider state. The official toggles and library selector are still
missing; dialog copy, focus highlight and backdrop also differ. Rivet is
working on the visual differences. No live-server, real power-loss or TV
verification has been performed.
Rivet's next isolated visual draft adjusts the dialog and Add Server rows, but
Forge's capture review found the confirmation obscures the connected controls
entirely instead of showing them beneath the scrim as the official app does.
A corrected background render and matched capture are pending; that draft has
not been integrated.
Rivet's corrected visual patch is now integrated: the connected controls are
painted behind the removal scrim, Cancel stays focused, and Add Server rows
use the revised geometry with focus-aware scrolling. Forge inspected the
[official/native comparison](build/parity-review/2026-12-03-strict/27-media-removal-underlay-comparison.png)
and independently reran the Media Servers suite in both modes (exit 0), host
Tizen-mode syntax in both modes, and `git diff --check`. The capture uses fake
server state; the native sidebar and missing backend controls still differ.
Rivet is evaluating an actual per-provider Enabled implementation; selection,
metadata and watch-state controls, live-server and Samsung TV checks remain
open. No package build was run.
After Rivet's provider stopped responding twice, Luna took the Enabled slice
in an isolated worktree; Rivet later completed it together with the
connected-view vertical patch. Forge reviewed both, added reload and
profile-switch fetch gating so a disabled server stays manageable without
fetching libraries, and integrated them on 2026-12-08. The official repository
checks `enabled` for catalog, metadata, stream and stream resolution
(`mediaServerRepository.js:355,417,555,601,725`); native requests fan out
through `src/servidores.c` and `src/addons.c`. The Media Servers suite and the
Jellyfin/Emby backend suites pass in both modes, Tizen syntax passes off/on,
and flag-off preprocessing is identical to the previous integration for
`ajustes.c` and `jellyfin.c`. Live-server, power-loss and Samsung TV checks
remain open.
Per-server library management and multiple servers per provider remain open,
as do live-server and Samsung TV checks. Package builds remain paused.

### Host audit — 2026-12-08

Forge reran the host suites against the integrated `nuvio-yatin-sync` tree
after the interrupted audit. Six passed unchanged (login, details, source,
player, player panels, episode streams). Six failed only at link because
their scripts compiled `jellyfin.c` and `registro.c` once without the flag
while the flag-on `ajustes.c` referenced the new Media Servers accessors and
the debug console; those scripts now compile both units per mode. All six
pass in both modes after the harness change: `addons_manager`,
`app_experience`, `essencial`, `catalogos`, `ordemaddons`, `source`
(exit 0). `clone02` exposed two stale test expectations, not a code
regression: the official rail label is "Tracking"
(`settings_tracking_title`), and the Appearance carousel opens on the
official White theme, so Left first moves to Custom before leaving the rail;
the test now parks the carousel on its first card for the rail-return check.
`clone02` passes in both modes after the update. The native speed suite
passes; its Android helper still stops on a missing Kotlin stdlib jar in the
local Gradle cache. These are host checks only: no new 1080p visual
comparison, live-server call, Tizen runtime or Samsung TV run, and no
checkmark above changes from this audit.

The current target is all 34 checkpoints against official NuvioTVSmart 1.4.9 (`24f6ad7`). Match layout and copy, four-way remote navigation, Back and hold behavior, animation, and each feature's populated, loading, empty, error and recovery states.

Tizen package builds are paused. The QR sign-in run was cancelled and its build wait was closed. The source at `2c249fc` includes the QR sign-in, spinner and first-save changes and is the baseline for this round. Desktop renders and host tests continue. [Cancelled GitHub Actions run](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/47045818573)

| Owner | Checkpoints | Work started |
| --- | --- | --- |
| Luna / Home | 01–02, 16 | Review and finish the Grid renderer and remote navigation in the Home worktree |
| Luna / Browse | 17–21 | Search, Discover and the Catalog See All grid are integrated locally. Actor Details and TMDB entity browse are in progress. |
| Luna / Library | 22–25 | Library filter rows and navigation are integrated locally. Collections, folders and editor are open. |
| Rivet and Luna | 03–06 | Rivet implemented source retry and started the pause overlay. Luna took over Player after Rivet hit its model limit. Details awaits a rendering change. |
| Luna / Settings | 26 | Work started on the section list and remote navigation at the Settings entry point |
| Queued | 07–15, 27–34 | Account and onboarding, integrations and remaining screens |

Use isolated local worktrees with one writer per file. Luna and Rivet own implementation, including the shared route changes. Forge coordinates file ownership, reviews diffs, and verifies the combined result. Before closing a checkpoint, compare the same content and focus in official and native 1920×1080 captures, exercise the feature through its normal entry point, and run applicable host checks with the parity flag on and off. Record actual Samsung TV and live-account checks separately until they can run.

The integration branch has the persisted Grid preference and host checks confirm it survives a profile reload. Forge integrated the Grid renderer, source-request Retry and Search/Discover work locally. The retry test passed with the flag on and off. The Browse fixture tested Search, Discover, Back and restoration of the original poster through the app's normal route. On the host, Forge reran the profile experience and Classic Home suites and the existing player panels suite. All three returned successfully.

The integration branch passed fresh Home, sidebar and source-picker host tests in both variants. The injected request failure exposes its Retry action and a healthy empty provider tab keeps its own message. The Search font style now loads only in the parity variant. Forge verified the shared font files preprocess byte-for-byte as before with parity off, and Search and text compile locally in both modes. Historical checkmarks below record their original acceptance criteria. A strict checkpoint still needs the visual and input evidence described above.

## Visual review — 2026-12-02

**Goal.** Reimplement the official Nuvio TV 1.4.9 experience as a smooth native C app for Tizen 6. Compare the same account, screen, title, layout and focus state whenever possible. The pictures below use the actual official release in a browser, with the sample-data renderer examples called out in the index. They are visual references. TV rendering, remote repeat and media playback need a package run on Tizen 6.

**Scope of this review.** Finish the existing Classic Home checkpoint, build in the user's private GitHub repository, collect official and native evidence, and review differences here. The current scope is the strict parity implementation above.

**GitHub build complete.** The private GitHub Actions run succeeded for commit `5f27776` on `forge/parity-review-2026-12-02`. This includes the finished Classic Home rendering checkpoint. Home, Classic Home, profile chooser and profile data tests passed, including the applicable flag-off and flag-on checks. The downloaded 37.2 MiB archive passed its integrity check. Its manifest targets Tizen 6 and its native library is ARM32. The library contains the configured sign-in backend, DTS/TrueHD conversion support and libass subtitle code. Those checks confirm packaging. The device launch and playback checks are pending. [GitHub Actions run](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/46830181422) · [GitHub Tizen 6 artifact](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/46830181422/artifacts/15581756899).

**Device status.** This server is x86-64 and has no compatible Tizen TV runtime or connected TV. The package uses the standard native Nuvio app ID `NuvioTV002.Nuvio`, so installing it can replace a native Nuvio installation with that ID. Use Apps2Samsung to sign it for the TV. No screenshots or timings in this review come from running the ARM package.

### Approved implementation round

The user approved the first visual fixes, then the remaining partials, then a new live-backend Tizen 6 package in their personal GitHub Actions repository. Work starts from the reviewed build revision `5f27776` on a separate local branch, `forge/parity-fixes-2026-12-02`. Each change stays behind the parity flag and needs native captures and input tests before review.

| Order | Work | Acceptance evidence |
| --- | --- | --- |
| 1 | Profile chooser | Render the wordmark, real avatars, Add Profile, primary treatment and hold hint. Verify focus order, select/hold/Back, entitlement and account errors. Test writes with a fixture or disposable profile. |
| 2 | Sidebar | Compare the collapsed Home control and expanded panel against the user's capture. Official `components-07.css:532-540` sets a 416px surface with 28px left, 32px top and 24px bottom insets. `components-08.css:169-266` covers the profile header, selected route and focused row. Verify close and reopening restore the originating poster, and honor the official layout preferences. |
| 3 | Home and Search navigation | Correct Classic navigation and banner indicators. Match each row type's edge and focus behavior, including Left from the first poster, Right through the edge and Back from Details or Search. Use the official Search entry with the Discover shortcut and empty prompt, and keep usable text entry on the device. |
| 4 | Partial checkpoints | Read each closure check below, fix implementation gaps and compare the reachable states. Carry a specific test into the TV checklist when the remaining proof requires a device. |
| 5 | GitHub TPK | Build the reviewed revision with the same live GitHub Actions workflow. Download and check the archive and manifest. Check that the backend, DTS audio conversion and libass subtitles are still present. |

### Native fixes in this implementation round

Navigation work is committed locally as `1cbcd66`. The sidebar and Home checks passed. The native desktop app opened Search, took the Discover shortcut, returned to Search on Back, and restored the same Home poster when exiting Search. The same test passed the sample Play, Resume, Save and Watched routes. The default build has byte-identical preprocessed output for the changed C modules. The TV remote and real playback remain separate checks.

- Sidebar uses a floating inset panel when Modern Sidebar is enabled. The fixed sidebar preference remains available. Active Home and focused Search have separate treatments. The profile header uses the active profile's image when available. This sample preview has no signed-in profile. [Native sidebar](build/parity-review/2026-12-02/native/fixes/01-floating-sidebar-search-focus.png)
- Classic Home places the page indicators under the banner and drops the extra row counter. With the compact sidebar enabled it reserves no full-height navigation column. [Native Classic Home](build/parity-review/2026-12-02/native/fixes/16-classic-home-indicators.png)
- Modern rows align the selected card toward the track's left edge while room remains and clamp at the right edge. The implementation follows `homeScreenMethods-15-schedule-focused-poster-flow.js:292-320`. The host Home tests cover advancing one card per press, left alignment, and clamping. [Native row after seven Right presses](build/parity-review/2026-12-02/native/fixes/02-modern-row-at-right-edge.png)
- Search has the official focused entry field, minimum-length prompt and Discover shortcut. The system keyboard opens on Enter where supported. The native keyboard remains available on systems without it. The populated results still use the existing renderer and need a separate comparison. [Native Search entry](build/parity-review/2026-12-02/native/fixes/search-start.png)
- The chooser now renders the wordmark, the primary badge, profile pictures when available, and an Add Profile card. The remote can move onto Add Profile and open its editor. The Profile Options editor can save a name change. Both operations read the current account list first, preserve the other profile fields and keep the editor open on failure. Fixture tests cover refused, stale-session and offline saves. Avatar and background editing, copy and delete still need implementation. [Profile chooser](build/parity-review/2026-12-02/native/fixes/10-profile-chooser.png) · [Add Profile focused](build/parity-review/2026-12-02/native/fixes/10-add-profile-focused.png) · [Create Profile editor](build/parity-review/2026-12-02/native/fixes/10-add-profile-editor.png). Screenshots use sample profiles in the native desktop renderer.
- The Sources sheet now shows the two-line empty result with no sources, plus separate causes for a failed request, filters and native playback requirements. Its Reload action is retained. The seek track uses the 8px reference styling when actively seeking. The delayed pause overlay and the in-player Streams panel still need work.
- The experience chooser sizes its cards to the rendered description. Back from Manage from phone now returns to Essential setup, where the first card regains focus. The movie details footer uses a larger tabular font for runtime.
- Holding OK on a catalog poster opens Go to details, Add to library, and Mark as watched for the app's local library. A desktop fixture ran Details, Add, Remove and Watched, and each returned to the same poster. It used a sample catalog title and a previously chosen library destination. The first-save destination dialog and the separate Continue Watching menu remain open for comparison. [Native catalog hold](build/parity-review/2026-12-02/native/fixes/02-catalog-hold.png)


### Follow-up package — 2026-12-03

GitHub Actions completed successfully at 01:20 UTC for commit `19b5a1c72536593f029da547d20ab3377df4211e` on `forge/parity-fixes-2026-12-02`. The run built and uploaded `NuvioTpk60-live-clone`. [GitHub Actions run](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/47005939714) · [GitHub artifact](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/47005939714/artifacts/15673881491)

- The downloaded 37.2 MiB package passed ZIP integrity checks. Its TV manifest targets Tizen 6 and declares app ID `NuvioTV002.Nuvio`. The embedded `libnuvio.so` is ARM32. Its three live sign-in settings match the expected configuration. The library defines the DTS and TrueHD decoders, the AC-3 encoder, and the libass rendering functions for styled subtitles. [Downloaded TPK](build/parity-review/2026-12-02/followup/Nuvio-2.0.8-NuvioTpk60.tpk)
- The desktop checks passed for profile data and the chooser, Home, Details, player controls, experience and essential setup, source priority, and legacy and parity sign-in. The final source-sheet rerun passed in both modes after correcting test linking. It covered provider tabs, focus expansion, Back, and excluding a failed source from automatic playback. The catalog hold fixture passed Details, Add, Remove, and Mark Watched with an existing library destination and returned to the same poster.
- At that build the checklist had 20 partials and 16 device or live-session checks. The catalog first-save destination prompt and Continue Watching action set remained open for that build; the first-save prompt is fixed in the local follow-up. TV launch, remote timing, live sign-in and playback, including audio conversion and styled subtitles, remain unverified on this package.

### Catalog hold menu follow-up

The local source now saves the title directly from **Add to library** on a Home catalog poster, including the first save. The menu closes without the destination prompt. The host test covers the three action labels and order, add/remove, watched/unwatched, opening Details, and the existing Continue Watching route. A fresh desktop run also held OK, saved without a destination prompt, and returned to the same poster. This change is newer than the attached package from `19b5a1c`. The Continue Watching action set and external-library behavior still need comparison against the official app.

### Loading animation follow-up — 2026-12-03

The reference is the shared 96px indicator in `js/ui/components/loadingIndicator.js:56–104,208–229` and its 2,000ms keyframes in `css/components-06.css:415–430` and `css/components-07.css:1–489`. The arc has round ends, accelerates and decelerates as it grows and shrinks, and turns clockwise through each cycle. The initial Home gate and playback rebuffering use it. Home cached rows and artwork placeholders belong to separate loading states.

For 01.6, 02.11 and 05.1, check a cold Home load, a fast load with cached rows, buffering during playback, and recovery after a stalled or failed source. Record the official and native motion on the same TV. Check when the arc appears and disappears, the two-second loop, and whether Home keeps advancing during load. The attached package was built before this follow-up.

**Implemented 2026-12-03.** The native renderer now draws the official rounded arc instead of the 12-dot ring. `plrui_anel_nuvio()` in `src/plrui.c/.h` (flag-guarded) uses the web geometry: 96px box, 0.75 sprite scale, 150*k centre radius, 50*k stroke (10.2857px at 96), round caps, and the default white mapped to the reference `#f5f5f5`. `plrui_giro_fase()` ports the `loadingIndicator.js` timing — 363°/2s, `cubic-bezier(0.333,0,0.667,1)`, start/end growth, 2,000ms wrap — and the player buffering ring uses it under `NV_TPK_NUVIO_HOME` (05.1). The initial Home gate draws the same 96px arc on a cleared background with the fixed-sidebar inset and the official 5s cap; cached rows keep their own state. Reduced-motion freezes the arc mid-cycle.

Host proof: `tests/plrui_anel_nuvio.sh` passes the phase at 0, 1/6, midpoint, 5/6, the wrap and a range sweep. A 121-frame 96px render of the native primitive was compared with the official CSS keyframes rendered by cairo: mean absolute channel difference 0.44/255 over the cycle (max 1.12), visually identical. Evidence: [contact sheet](build/parity-review/2026-12-03/spinner/spinner-contact-sheet.png) · [side-by-side video](build/parity-review/2026-12-03/spinner/spinner-official-vs-native.mp4). `ctxhome`, `home`, `home_classico_nuvio`, `clone01_nuvio` and `perfilsel` suites pass; host syntax off/on is clean; Legacy preprocessing of `plrui.c/.h` and `player.c` is byte-identical to HEAD.

The player now also matches the official trigger and fade: the buffering arc appears on the first buffering event after the first presented frame (the web has `BUFFERING_SPINNER_STALL_MS = 0`) and fades in/out over 180ms with the CSS `ease` curve. Legacy keeps its 600ms anti-flicker and hard cut. `tests/player_nuvio.sh` asserts the fade endpoints, the midpoint and a smooth reversal.

Remaining: the TV capture for real motion, Home load timing, and the buffering trigger under a live stall. The attached package predates this change.

### Tizen QR sign-in follow-up

The package shown in the TV photo still used the Legacy background and title, stacked actions and an empty QR area after expiry. The replacement uses the 1.4.9 signed-out layout from `css/components-01.css:37–273,314–407` and `js/ui/screens/account/authQrSignInScreenMethods-01-mount.js` in NuvioTVSmart. It draws the dark background, colored wordmark, centered copy, short-code instructions and horizontal Refresh QR and Back actions. The QR stays visible at expiry, and the screen requests a new code after an active poll finishes.

[1080p comparison](build/parity-review/2026-12-03/sign-in/qr-sign-in-comparison.png) shows official 1.4.9 on the left and the native desktop renderer on the right. The active state is on top and the expired state is below. Each source capture uses the same sample URL with a QR generated by its app. [Native loading](build/parity-review/2026-12-03/sign-in/native-loading.png) and [native refreshed code](build/parity-review/2026-12-03/sign-in/native-refreshed.png) also use sample data.

The desktop login suite covers arrow focus, Back, expiry and refresh. On the native signed-out gate, Back exits the app because there is no previous native screen. The menu still offers the existing email fallback. The official custom-server route, guest continuation, connected-account view and on-TV behavior remain open.

The session fixture verified Refresh pressed during a pending server check and received a replacement code after that check finished. The locale-table validation and host syntax checks passed. The flag-off sign-in, session and text code preprocesses identically to the prior commit. The user paused packaging, and GitHub confirmed cancellation of the Tizen 6 run at `2c249fc`. That revision also contains the spinner and first-save fixes. [Cancelled GitHub Actions run](https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/47045818573)

### Evidence for the next partials

- **04.6 Sources.** The empty official panel has two lines. “No streams found” and “Try installing more addons to find streams” come from `res/values/strings.xml:1422,1553`. The separate failed request panel shows its error plus a focusable retry button. See `streamScreenMethods-09-render.js:112-127`. This package adds the two-line empty state and keeps request failures, filtering, and native playback guidance distinct. Compare the empty, filtered, and failed request states on TV.
- **10.7 Profile PIN.** The native box row now moves through the 260 ms keyframes from `components-04.css:10,184–207`. Verify the motion and its reduced-animation setting on TV.
- **11.1 Experience cards.** `components-55.css:142-190` uses intrinsic card height, with no forced two-line description. The native renderer reserves two lines even when text fits. Correct the final text width and height together, and compare both mode and layout pickers.

### What the current pictures show

The current desktop captures use the C renderer from `5f27776` with sample titles. The older signed-in desktop frames cover the same live account as the official profile and setup screens. The official browser uses the 1.4.9 release with a local capture wrapper to select views. Classic and Grid were selected for the browser preview. Browser and desktop comparisons establish visual and interaction differences. Same-title and same-remote checks are still needed for end-to-end comparisons.

| Screen | Official 1.4.9 | Native evidence | Change or verification |
| --- | --- | --- | --- |
| Profile chooser | [Live chooser](build/parity-review/2026-12-02/official/10-profiles.png) | [Signed-in side-by-side](build/parity-review/2026-12-02/native/profile-comparison.png) | Resolve real avatars, show the wordmark and Add Profile, correct the profile badges and remove the unrelated status label from this screen. |
| Modern sidebar | [Search focused](build/parity-review/2026-12-02/official/01-expanded-sidebar.png) | [Search focused in desktop preview](build/parity-review/2026-12-02/native/01-current-desktop-sidebar.png) | Inset and round the panel, add the avatar/name header, lower the menu rows and dim the active Home item when Search has focus. Keep the two states distinct. Test close and Back with the same poster focused. |
| Modern Home | [Continue Watching](build/parity-review/2026-12-02/official/02-home-loaded.png), [catalog focused](build/parity-review/2026-12-02/official/02-home-trending-focused.png), [row scrolled](build/parity-review/2026-12-02/official/02-home-trending-scrolled.png) | [Current sample Home](build/parity-review/2026-12-02/native/02-current-desktop-home.png) | Compare the compact Home button, logo and progress treatment, landscape catalog cards, and row anchor and clipping under repeated D-pad presses. The official browser track and the [native sample track](build/parity-review/2026-12-02/native/02-desktop-poster-row-after-seven-right.png) both moved horizontally across the edge. The native harness returned to the original poster after seven Left presses. Test the same row type and motion timing on TV. |
| Classic and Grid Home | [Classic](build/parity-review/2026-12-02/official/16-home-classic.png), [Grid](build/parity-review/2026-12-02/official/16-home-grid.png) | [Current Classic](build/parity-review/2026-12-02/native/16-current-desktop-classic.png) | Classic still shows the native full-height icon rail and a row counter. Official shows a compact Home button, banner indicators and its own row widths/insets. Compare the same title, remove the Classic extras from the parity menu, and implement Grid as its own layout. |
| First-run experience | [Live chooser](build/parity-review/2026-12-02/official/11-experience.png) | [Signed-in side-by-side](build/parity-review/2026-12-02/native/experience-comparison.png) | Correct card height and text width. Verify the same profile reaches the same next screen. |
| Search | [Empty Search](build/parity-review/2026-12-02/official/17-search.png) | [Native Search](build/parity-review/2026-12-02/native/17-desktop-search-fixture.png) | Official entry gives Discover a separate button and shows an empty prompt beneath a full-width field. Native opens a custom keyboard, a full rail and suggested rows. Match the launch state before comparing typed results. |
| Movie Details | [Play](build/parity-review/2026-12-02/official/03-movie-play.png), [Resume](build/parity-review/2026-12-02/official/03-movie-resume.png) | [Play](build/parity-review/2026-12-02/native/movie-details-play.png), [Resume](build/parity-review/2026-12-02/native/movie-details-resume.png) | The native sample harness completed Play, Resume, Play from Beginning, Save, Watched and Back to the same poster. Use the same title in both apps to compare type and metadata. |
| Player | [Delayed pause overlay fixture](build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png) | [Player controls fixture](build/parity-review/2026-12-02/native/05-desktop-player-controls-fixture.png) | The native fixture simulates playback readiness and shows controls. Capture a real pause and seek in both apps before judging timing or sizing. |

<table>
<tr><th>Official sidebar · browser</th><th>Current native sidebar · desktop</th></tr>
<tr><td><img src="build/parity-review/2026-12-02/official/01-expanded-sidebar.png" width="500" alt="Official rounded sidebar with avatar and dark active Home"></td><td><img src="build/parity-review/2026-12-02/native/01-current-desktop-sidebar.png" width="500" alt="Native flush sidebar with placeholder and white active Home"></td></tr>
<tr><th>Official Classic Home · browser</th><th>Current native Classic Home · desktop</th></tr>
<tr><td><img src="build/parity-review/2026-12-02/official/16-home-classic.png" width="500" alt="Official Classic Home with banner indicators and compact Home button"></td><td><img src="build/parity-review/2026-12-02/native/16-current-desktop-classic.png" width="500" alt="Native Classic Home sample with full icon rail and row counter"></td></tr>
</table>

<a href="build/parity-review/2026-12-02/native/profile-comparison.png"><img src="build/parity-review/2026-12-02/native/profile-comparison.png" width="860" alt="Official browser profile chooser next to the signed-in native desktop preview"></a>

<a href="build/parity-review/2026-12-02/native/experience-comparison.png"><img src="build/parity-review/2026-12-02/native/experience-comparison.png" width="860" alt="Official browser experience picker next to the signed-in native desktop preview"></a>

### Official screen inventory and comparable states

The packaged router exposes 30 registered routes. The 34 checklist steps also include alternate Home and player states, several Settings sections, and the Ambient display. [Official Nuvio 1.4.9 release](https://github.com/NuvioMedia/NuvioTVSmart/releases/tag/1.4.9). All 34 steps now have at least one reference linked below. A reference may cover a shell or sample state, with live or platform-specific states listed as pending. Browser capture sheets group related screens and mask sign-in codes, diagnostics and account identifiers.

| Step | Official evidence | Native work or remaining verification |
| --- | --- | --- |
| 01 Startup and navigation | [Expanded sidebar, Search focused](build/parity-review/2026-12-02/official/01-expanded-sidebar.png) | Match active Home vs focused Search, floating rounded panel, verified profile avatar/name, Back to the same poster, cold launch and resume. |
| 02 Modern Home | [Loaded Continue Watching](build/parity-review/2026-12-02/official/02-home-loaded.png), [loading](build/parity-review/2026-12-02/official/02-home-loading.png) | Compare both hero contexts, title row padding, edge-triggered poster scrolling, Next Up, empty state, hold actions and return focus. The live Continue Watching hero displays a logo and episode metadata, separate from the sample featured-banner frame. |
| 03 Movie Details | [Play](build/parity-review/2026-12-02/official/03-movie-play.png), [Resume](build/parity-review/2026-12-02/official/03-movie-resume.png) | Check title actions, footer figures, cast, rating, comments and related titles with populated data. |
| 04 Source picker | [Source picker reference](build/parity-review/2026-12-02/official/04-source-picker.png) | Check real providers, tab and row focus, empty, timeout, retry and returning to the same source. |
| 05 Player | [Error fixture](build/parity-review/2026-12-02/official/05-playback-error.png), [delayed pause overlay fixture](build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png) | Capture real playing, immediate pause, seek and recovery states. Compare remote buttons and panels while preserving DTS and ASS playback. |
| 06 Series Details and next episode | [Series resume](references/official-tv-photos/04-detail-resume-one-piece.jpg), [episode tabs](references/official-tv-photos/05-series-season-tabs-episodes.jpg), [cast](references/official-tv-photos/06-detail-cast-network-production.jpg) | Check resume target, season tabs, spoiler blur, shuffle configuration and next-episode overlay. |
| 07 Account and sign-in | [Signed-out account and Tizen QR screens](build/parity-review/2026-12-02/official/07-08-account-and-server.png) | The packaged Tizen 1.4.9 route uses QR and phone sign-in. Review native on-TV email entry against that evidence and retain the phone email flow. |
| 08 Custom server | [Custom server, lower-right](build/parity-review/2026-12-02/official/07-08-account-and-server.png) | Implement connect, discovery, rejection, reset and Back with an isolated test server. |
| 09 Sync code | [Empty sync code, upper-left](build/parity-review/2026-12-02/official/09-13-28-sync-setup-and-tracking.png) | Compare enter, invalid, clear and return without altering the owner's code. |
| 10 Profile chooser, editor and PIN | [Live official profiles](build/parity-review/2026-12-02/official/10-profiles.png), [paired capture](build/parity-review/2026-12-02/native/profile-comparison.png), PIN fixtures below | Resolve real avatars, Add Profile, primary star, background, logo, extra native “Nothing to continue” label and card placement. Cover profile create/edit/save, options, live PIN paths and Back. |
| 11 Experience and first layout | [Experience](build/parity-review/2026-12-02/official/11-experience.png), [layout](build/parity-review/2026-12-02/official/16-layout-picker.png), [paired capture](build/parity-review/2026-12-02/native/experience-comparison.png) | Native cards are taller and wrap the detail copy. Match the rendered copy, spacing and route order. Official reached live Home after re-entry without selecting a new layout. Re-test native with the same account and clean local session. |
| 12 Add-ons manager | [Live Addons screen](build/parity-review/2026-12-02/official/12-addons.png) | Wire Collections in Advanced, review exact first-screen copy, icons, QR return focus and refresh state. |
| 13 Essential add-on setup | [Setup, upper-right](build/parity-review/2026-12-02/official/09-13-28-sync-setup-and-tracking.png) | Use rendered 1.4.9 title and copy, and restore setup on Back from Manage from phone. |
| 14 Reorder Home Catalogs | [Populated list](build/parity-review/2026-12-02/official/14-catalog-order.png) | Match the one-column rows with separate reorder/disable focus targets. Support pin lock, custom titles, media-server catalogs and correct per-profile sync. |
| 15 Add-on order | [Populated list](build/parity-review/2026-12-02/official/15-addon-order.png) | Compare version and permission metadata, and verify actual source-request order and account persistence. |
| 16 Classic and Grid Home | [Layout choices](build/parity-review/2026-12-02/official/16-layout-picker.png) | [Classic Home](build/parity-review/2026-12-02/official/16-home-classic.png) and [Grid Home](build/parity-review/2026-12-02/official/16-home-grid.png) now have browser references. Match Classic navigation and indicators, then implement and verify Grid with the same catalog. |
| 17 Search | [Empty Search](build/parity-review/2026-12-02/official/17-search.png), [native Search preview](build/parity-review/2026-12-02/native/17-desktop-search-fixture.png) | Match the Discover shortcut, wide search field and empty prompt. Verify the on-TV keyboard, results, empty/retry, focus and Back. |
| 18 Discover | [Filters and loading grid](build/parity-review/2026-12-02/official/18-discover-loading.png) | Compare type/catalog/genre focus, loaded poster grid, edge scrolling and return into filters. |
| 19 Catalog See All | [Empty/loading shell, upper-left](build/parity-review/2026-12-02/official/19-21-24-browsing.png) | Capture populated row, page its results and confirm Back returns to the originating card. |
| 20 Cast detail | [Person and filmography, upper-right](build/parity-review/2026-12-02/official/19-21-24-browsing.png) | Add or align biography, portrait, filter tabs and filmography row. |
| 21 TMDB entity browse | [Production company with populated rows, lower-left](build/parity-review/2026-12-02/official/19-21-24-browsing.png) | Add account-optional entity route and restore Detail after Back. |
| 22 Library | [Saved tab with current account](build/parity-review/2026-12-02/official/22-library.png) | Verify Servers, Saved and Cloud, filtering, watched indication, poster clipping and account sync. |
| 23 Collections | [Current collection list](build/parity-review/2026-12-02/official/23-collections.png) | Map existing native collection data, add route and confirm delete/reorder using disposable data. |
| 24 Folder detail | [Missing-folder message, lower-right](build/parity-review/2026-12-02/official/19-21-24-browsing.png) | Capture a valid folder and its contents/tabs before implementing this route. |
| 25 Collection/folder editor | [New Collection editor](build/parity-review/2026-12-02/official/25-collection-editor.png) | Align display fields, pinning, focus glow, view mode, folder controls, validation and cancel. |
| 26 Settings | [Appearance](build/parity-review/2026-12-02/official/26-settings-appearance.png), [sections 1](build/parity-review/2026-12-02/official/26-settings-1.png), [2](build/parity-review/2026-12-02/official/26-settings-2.png), [3](build/parity-review/2026-12-02/official/26-settings-3.png), [About](build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png) | The browser displayed 13 navigation entries. Reconcile the conditional entries in the approved 14-section matrix on a Tizen 6 device in both experience modes. |
| 27 Media Servers | [Official entry under Content & Discovery](build/parity-review/2026-12-02/official/26-settings-1.png) | [Empty Add Server form](build/parity-review/2026-12-02/official/16-27-layouts-and-add-server.png) shows server type, address, username, password and Connect. Capture a connected state using a test server. |
| 28 Tracking / Trakt | [Tracking accounts, lower-right](build/parity-review/2026-12-02/official/09-13-28-sync-setup-and-tracking.png) | Compare MDBList, Trakt and Simkl visibility and the read-source selector, then verify a supported auth flow. |
| 29 Plugins | [Official renderer, limited runtime and empty repositories](build/parity-review/2026-12-02/official/29-plugins-limited-fixture.png) | The released browser route redirects without the TV plug-in service. Use the fixture for layout and verify the real Tizen availability, repository states and Back behavior. |
| 30 Watch Party | [Join form](build/parity-review/2026-12-02/official/30-watch-party.png) | Match code keyboard and focus. Use two authorized sessions for an actual lobby, bad code and disconnect test. |
| 31 Ambient Mode | [Settings](build/parity-review/2026-12-02/official/31-ambient-settings.png), [display fixture](build/parity-review/2026-12-02/official/31-ambient-display-fixture.png) | Match slide typography, artwork and transitions. Verify catalog selection, idle timeout and wake on TV. |
| 32 Supporters | [Contributors error state, upper-left](build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png) | Align shell, tabs and retry. Successful catalog depends on configured contributors service. |
| 33 Licenses | [Licenses & Attribution, upper-right](build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png) | Match information architecture and keep notices for the native dependencies. |
| 34 Debug / About | [Debug and About, lower row](build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png) | Compare release notice, version, navigation and redacted diagnostics. Test the platform update handoff on Tizen. |

### What closes the existing partial marks

| Mark | Close when |
| --- | --- |
| 02.2 | The same featured artwork and viewport show the intended crop in official and current native images. Check focus changes and first-paint crop on the device. |
| 02.11 | Pair the now-captured loaded and loading frames. Add official/native Next Up and empty frames and test state transitions and focus. |
| 02.12 | The [catalog hold dialog](build/parity-review/2026-12-02/official/02-poster-hold-menu-fixture.png) shows Go to details, Add to library and Mark as watched. Compare the Continue Watching menu separately. Test short press, long press, each action with disposable data, and return focus. |
| 03.3 | Measure the same footer values at 1080p and match width/baseline using an appropriate font or text metrics. |
| 03.5–03.6 | Capture populated cast, ratings/comments and related titles in both views. Confirm identical empty-state behavior and focus order. |
| 03.7 | Run the actual trailer start and Back sequence from Home into Details and prove the same title poster regains focus. |
| 04.6 | Use the restored official reference to identify exact empty/retry/failure layout and wording. Test a failed source, manual selection and retry in the built app. |
| 05.2 | Compare immediate pause and seek on TV, then the [delayed pause overlay](build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png). The delayed overlay has a clock, title, episode and cast. Keep that distinct from the immediate Paused label and seek controls. |
| 05.5 | Compare populated Episodes and Streams panels, including panel switching, supported shortcuts and Back. |
| 07.1–07.2 | Verify real QR/email sign-in, expiry, retry and Back on the TV. The host fixture now checks the server expiry. Custom server and Terms routes remain open. |
| 10.1 | Match real avatars and profile backgrounds, branding, Add Profile, primary treatment and focus geometry. Verify edit/save/permissions and Delete or Cancel with a disposable profile. |
| 10.2–10.6 | Host checks cover keypad order/size, copy, hints and cursor. These are now marked for device verification. Verify the states together in one PIN session. |
| 10.7 | The box row now uses 260 ms and the reference displacement points. Confirm animation and reduced motion with a wrong PIN on the TV. |
| 10.8 | Set, Change and Remove now have host route/state coverage in 10.12–10.14. Verify authenticated outcomes and retries on TV with a disposable profile. |
| 10.9–10.10 | Capture the actual editor and Options. Verify the real avatar choices, entitlement and save paths. Confirm 650ms hold, button focus, transitions, exact Back restoration and every offered action. |

**Checklist status.** 20 checklist rows have a concrete code or comparison gap. The duplicated Profile heading no longer counts as a checkpoint. Six earlier PIN rows moved to device verification when their follow-on work was found in the build. The new captures raised separate Home, setup and add-on differences. A checklist row closes when its stated check passes.

### Open work newly visible in captures

| Area | Acceptance check |
| --- | --- |
| 11.1 Experience cards | Match title, detail wrapping, card height and focus ring at 1080p. Verify the next screen on TV for Essential and Advanced. |
| 13 Essential add-on setup | Back from Manage from phone restores add-on setup and focus. Match the captured setup copy. |
| 14 Catalog order | Match separate reorder/toggle controls, pinning and disabled rows. Verify account scope and order after reopening. |
| 15 Add-on order | Verify the edited order is the order used for source requests. Match version details and edit permissions where the account supplies them. |
| 16.1 Classic layout | Match the navigation button, banner indicators, row styles and held D-pad behavior. Reopen the app to verify the chosen layout survives. |

### Implementation sequence for user review

1. Prove the first end-to-end route on the GitHub TPK. Open the app, choose a real profile, show the same Home layout, open a title, choose an authorized source, play and resume. Capture official and native states side by side and include a short remote video for motion.
2. Close Profile, sign-in and first-run gaps. Then fix Home row and poster geometry, focus ring alignment, horizontal edge scroll, backdrops/trailer handoff, Back and long-press. Test tap and held D-pad with matching catalogs at 1080p. Record time to first draw and dropped frames once on the same TV.
3. Use the route table to add missing official browsing, settings, media, tracking and service features. Confirm visible route, data, focus, empty/error state and return destination before marking a feature done.
4. Inventory native-only user-facing entries and defaults against the pinned official build. Candidate differences include extra native Home skins, social rows, and the standalone guide/agenda surfaces. Hide confirmed extras from the parity build's menus, routes and settings after testing migrations. Retain Legacy behavior outside the parity build. Keep DTS/TrueHD conversion and libass subtitle rendering as agreed technical capabilities, and keep their controls within the official-style playback sections where needed. Check other native-only exceptions with the user before changing their data or compatibility.
5. Promote a partial only after the exact missing evidence in its row exists. Use a device-pending marker for checks that depend solely on the TV, and keep implementation gaps visible with a specific work item. The screenshots, current package revision, and recorded D-pad steps are the acceptance evidence.

### Screens and actions to remove or add

| Current difference | Planned parity behavior |
| --- | --- |
| Classic Home and Search show extra navigation icons. | Use the official compact Home control and surface Discover from Search. Confirm Guide and Agenda have no equivalent in the corresponding official mode before hiding them across parity routes. |
| The native catalog hold menu comes from the Legacy action list. | Match the three captured catalog actions. Check the distinct Continue Watching context before filtering options such as Remove from Continue Watching. |
| Native modes expose extra Home skins, social rows and review controls through other entry points. | Audit each against Modern, Classic, Grid, Essential and Advanced. Hide confirmed extra surfaces for parity users and preserve settings data and Legacy behavior. |
| Official routes include Grid, sync code, custom server, collections, full profiles and other screens with open work above. | Add and verify each reachable route, including its data, errors, focus and Back behavior. |
| DTS/TrueHD conversion and libass subtitles are native playback capabilities. | Keep audio conversion and styled ASS subtitle rendering. Expose necessary controls through the playback settings and track selectors. |

### Current package TV checklist

1. Sign and install the GitHub Tizen 6 artifact with Apps2Samsung. Launch **Nuvio** and capture the profile chooser. Confirm profile pictures, logo and focused profile.
2. Sign in with your account. Capture the same Home layout and catalog in both apps at the same screen resolution. Test a single Right, a held Right across the edge, Left back to the first poster, Down across rows, and Back out of Search and Details. Record a short clip for animation and focus timing.
3. Open the same playable title and compare Details, source selection, play, pause, seek, audio/subtitle selectors, Back and resume. Use a source you have permission to play. Check DTS conversion and ASS subtitle rendering with suitable clips.
4. Enter and leave the first-run, profile, PIN and add-on flows using a disposable profile for changes. Attach captures and record the app version, TV model and remote sequence beside each result.

### Official screenshots

<a href="build/parity-review/2026-12-02/official/01-expanded-sidebar.png"><img src="build/parity-review/2026-12-02/official/01-expanded-sidebar.png" width="470" alt="Official Nuvio 1.4.9 01 expanded sidebar"></a>
<a href="build/parity-review/2026-12-02/official/02-home-loaded.png"><img src="build/parity-review/2026-12-02/official/02-home-loaded.png" width="470" alt="Official Nuvio 1.4.9 02 home loaded"></a>
<a href="build/parity-review/2026-12-02/official/02-home-loading.png"><img src="build/parity-review/2026-12-02/official/02-home-loading.png" width="470" alt="Official Nuvio 1.4.9 02 home loading"></a>
<a href="build/parity-review/2026-12-02/official/03-movie-play.png"><img src="build/parity-review/2026-12-02/official/03-movie-play.png" width="470" alt="Official Nuvio 1.4.9 03 movie play"></a>
<a href="build/parity-review/2026-12-02/official/03-movie-resume.png"><img src="build/parity-review/2026-12-02/official/03-movie-resume.png" width="470" alt="Official Nuvio 1.4.9 03 movie resume"></a>
<a href="build/parity-review/2026-12-02/official/04-source-picker.png"><img src="build/parity-review/2026-12-02/official/04-source-picker.png" width="470" alt="Official Nuvio 1.4.9 04 source picker"></a>
<a href="build/parity-review/2026-12-02/official/05-playback-error.png"><img src="build/parity-review/2026-12-02/official/05-playback-error.png" width="470" alt="Official Nuvio 1.4.9 05 playback error"></a>
<a href="build/parity-review/2026-12-02/official/07-08-account-and-server.png"><img src="build/parity-review/2026-12-02/official/07-08-account-and-server.png" width="470" alt="Official Nuvio 1.4.9 07 08 account and server"></a>
<a href="build/parity-review/2026-12-02/official/09-13-28-sync-setup-and-tracking.png"><img src="build/parity-review/2026-12-02/official/09-13-28-sync-setup-and-tracking.png" width="470" alt="Official Nuvio 1.4.9 09 13 28 sync setup and tracking"></a>
<a href="build/parity-review/2026-12-02/official/10-profiles.png"><img src="build/parity-review/2026-12-02/official/10-profiles.png" width="470" alt="Official Nuvio 1.4.9 10 profiles"></a>
<a href="build/parity-review/2026-12-02/official/11-experience.png"><img src="build/parity-review/2026-12-02/official/11-experience.png" width="470" alt="Official Nuvio 1.4.9 11 experience"></a>
<a href="build/parity-review/2026-12-02/official/12-addons.png"><img src="build/parity-review/2026-12-02/official/12-addons.png" width="470" alt="Official Nuvio 1.4.9 12 addons"></a>
<a href="build/parity-review/2026-12-02/official/14-catalog-order.png"><img src="build/parity-review/2026-12-02/official/14-catalog-order.png" width="470" alt="Official Nuvio 1.4.9 14 catalog order"></a>
<a href="build/parity-review/2026-12-02/official/15-addon-order.png"><img src="build/parity-review/2026-12-02/official/15-addon-order.png" width="470" alt="Official Nuvio 1.4.9 15 addon order"></a>
<a href="build/parity-review/2026-12-02/official/16-layout-picker.png"><img src="build/parity-review/2026-12-02/official/16-layout-picker.png" width="470" alt="Official Nuvio 1.4.9 16 layout picker"></a>
<a href="build/parity-review/2026-12-02/official/17-search.png"><img src="build/parity-review/2026-12-02/official/17-search.png" width="470" alt="Official Nuvio 1.4.9 17 search"></a>
<a href="build/parity-review/2026-12-02/official/18-discover-loading.png"><img src="build/parity-review/2026-12-02/official/18-discover-loading.png" width="470" alt="Official Nuvio 1.4.9 18 discover loading"></a>
<a href="build/parity-review/2026-12-02/official/19-21-24-browsing.png"><img src="build/parity-review/2026-12-02/official/19-21-24-browsing.png" width="470" alt="Official Nuvio 1.4.9 19 21 24 browsing"></a>
<a href="build/parity-review/2026-12-02/official/22-library.png"><img src="build/parity-review/2026-12-02/official/22-library.png" width="470" alt="Official Nuvio 1.4.9 22 library"></a>
<a href="build/parity-review/2026-12-02/official/23-collections.png"><img src="build/parity-review/2026-12-02/official/23-collections.png" width="470" alt="Official Nuvio 1.4.9 23 collections"></a>
<a href="build/parity-review/2026-12-02/official/25-collection-editor.png"><img src="build/parity-review/2026-12-02/official/25-collection-editor.png" width="470" alt="Official Nuvio 1.4.9 25 collection editor"></a>
<a href="build/parity-review/2026-12-02/official/26-settings-1.png"><img src="build/parity-review/2026-12-02/official/26-settings-1.png" width="470" alt="Official Nuvio 1.4.9 26 settings 1"></a>
<a href="build/parity-review/2026-12-02/official/26-settings-2.png"><img src="build/parity-review/2026-12-02/official/26-settings-2.png" width="470" alt="Official Nuvio 1.4.9 26 settings 2"></a>
<a href="build/parity-review/2026-12-02/official/26-settings-3.png"><img src="build/parity-review/2026-12-02/official/26-settings-3.png" width="470" alt="Official Nuvio 1.4.9 26 settings 3"></a>
<a href="build/parity-review/2026-12-02/official/26-settings-appearance.png"><img src="build/parity-review/2026-12-02/official/26-settings-appearance.png" width="470" alt="Official Nuvio 1.4.9 26 settings appearance"></a>
<a href="build/parity-review/2026-12-02/official/30-watch-party.png"><img src="build/parity-review/2026-12-02/official/30-watch-party.png" width="470" alt="Official Nuvio 1.4.9 30 watch party"></a>
<a href="build/parity-review/2026-12-02/official/31-ambient-settings.png"><img src="build/parity-review/2026-12-02/official/31-ambient-settings.png" width="470" alt="Official Nuvio 1.4.9 31 ambient settings"></a>
<a href="build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png"><img src="build/parity-review/2026-12-02/official/32-34-support-licenses-and-debug.png" width="470" alt="Official Nuvio 1.4.9 32 34 support licenses and debug"></a>

<a href="build/parity-review/2026-12-02/official/02-home-trending-scrolled.png"><img src="build/parity-review/2026-12-02/official/02-home-trending-scrolled.png" width="470" alt="Official Modern Home after moving across the right edge"></a>
<a href="build/parity-review/2026-12-02/official/16-home-classic.png"><img src="build/parity-review/2026-12-02/official/16-home-classic.png" width="470" alt="Official Classic Home, browser preview"></a>
<a href="build/parity-review/2026-12-02/official/16-home-grid.png"><img src="build/parity-review/2026-12-02/official/16-home-grid.png" width="470" alt="Official Grid Home, browser preview"></a>
<a href="build/parity-review/2026-12-02/official/16-27-layouts-and-add-server.png"><img src="build/parity-review/2026-12-02/official/16-27-layouts-and-add-server.png" width="470" alt="Official layout previews and empty Add Server form"></a>

<a href="build/parity-review/2026-12-02/official/29-plugins-limited-fixture.png"><img src="build/parity-review/2026-12-02/official/29-plugins-limited-fixture.png" width="470" alt="Official Plugins management using an example runtime state"></a>
<a href="build/parity-review/2026-12-02/official/31-ambient-display-fixture.png"><img src="build/parity-review/2026-12-02/official/31-ambient-display-fixture.png" width="470" alt="Official Ambient Mode using one sample slide"></a>
<a href="build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png"><img src="build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png" width="470" alt="Official delayed pause overlay using sample metadata"></a>
<a href="build/parity-review/2026-12-02/official/02-poster-hold-menu-fixture.png"><img src="build/parity-review/2026-12-02/official/02-poster-hold-menu-fixture.png" width="470" alt="Official catalog poster hold dialog using a sample title"></a>

[Source-rendered example scripts](build/parity-review/2026-12-02/fixtures/README.md) use the official release code with sample inputs.

<a href="references/official-tv-photos/04-detail-resume-one-piece.jpg"><img src="references/official-tv-photos/04-detail-resume-one-piece.jpg" width="470" alt="Official TV photo of series Details and Resume"></a>
<a href="references/official-tv-photos/05-series-season-tabs-episodes.jpg"><img src="references/official-tv-photos/05-series-season-tabs-episodes.jpg" width="470" alt="Official TV photo of season tabs and episode cards"></a>
<a href="references/official-tv-photos/06-detail-cast-network-production.jpg"><img src="references/official-tv-photos/06-detail-cast-network-production.jpg" width="470" alt="Official TV photo of cast and production sections"></a>
<a href="build/official-capture/r10.12/official-pin-create.png"><img src="build/official-capture/r10.12/official-pin-create.png" width="470" alt="Official renderer fixture for creating a profile PIN"></a>
<a href="build/official-capture/r10.13/official-verify-change.png"><img src="build/official-capture/r10.13/official-verify-change.png" width="470" alt="Official renderer fixture for verifying PIN before change"></a>
<a href="build/official-capture/r10.14/official-verify-remove.png"><img src="build/official-capture/r10.14/official-verify-remove.png" width="470" alt="Official renderer fixture for verifying PIN before removal"></a>

### More native desktop screenshots

<table>
<tr><th>Official Search · browser</th><th>Current native Search · desktop fixture</th></tr>
<tr><td><img src="build/parity-review/2026-12-02/official/17-search.png" width="500" alt="Official Search with Discover button and empty prompt"></td><td><img src="build/parity-review/2026-12-02/native/17-desktop-search-fixture.png" width="500" alt="Current native Search with custom keyboard and suggestions"></td></tr>
<tr><th>Official scrolled catalog</th><th>Native scrolled sample catalog</th></tr>
<tr><td><img src="build/parity-review/2026-12-02/official/02-home-trending-scrolled.png" width="500" alt="Scrolled official Modern catalog with landscape cards"></td><td><img src="build/parity-review/2026-12-02/native/02-desktop-poster-row-after-seven-right.png" width="500" alt="Native sample catalog scrolled to eighth poster"></td></tr>
</table>

[Native Play](build/parity-review/2026-12-02/native/movie-details-play.png) ·
[Native Resume](build/parity-review/2026-12-02/native/movie-details-resume.png) ·
[Native player controls, simulated clip](build/parity-review/2026-12-02/native/05-desktop-player-controls-fixture.png).

## Rules

- **Implement all 34 steps** in parallel where file ownership and dependencies allow. Forge reviews each checkpoint and runs its named checks before closing it.
- Keep coding, visual comparison, TV and live-session gaps open until each has evidence.
- Keep one writer per file and coordinate shared routes and dependencies with Forge.
- Pause Tizen packaging until the user requests a build. Desktop fixtures and host tests can run.
- **Marks:** `[ ]` open for implementation · `[~]` coding or comparison gap still open · `[x]` verified for the stated checkpoint · `[!]` device or live session check pending. Use the dated visual review to interpret older evidence notes.
- All edits stay behind `#ifdef NV_TPK_NUVIO_HOME`; Legacy behavior and bytes unchanged.
- Use the current package TV checklist above for device verification.

## Group 1 — Finish Home and prove one viewing session (current)

### Step 01 — App startup and shared navigation
- [x] 01.1 sidebar item order, labels and Discover placement match official — `tests/menu_nuvio.c` asserts the Moderna rail order Início -> Busca -> Biblioteca -> Ajustes with Explorar/Guia/Agenda/Perfil hidden and no wrap-around; English labels verified in `src/idioma_tab.h` (Início->Home, Busca->Search, Biblioteca->Library, Ajustes->Settings). Rail order reviewed against the official capture in r6. Reference tree absent locally, so the Discover placement evidence is the r6 capture review, not a fresh read.
- [x] 01.2 profile entry and collapsed/expanded rail states match — verified "already correct" against the official capture `build/home-comparison/official-nuvio.png` (four icons, no avatar/profile entry anywhere in the official rail or top bar); Moderna rail already hides Perfil and shows the same four entries. Rivet added a four-entry count assert and a 350ms width-ramp assert (144 -> 392 -> 144), "nuvio rail 144/392 width ramp: ok". menu_nuvio + home suites EXIT=0, SDK syntax off/on OK. Updated 2026-11-30: the user's TV photo `references/official-tv-photos/08-sidebar-home-search-library-settings.jpg` now supplies the missing expanded-sidebar reference (avatar + name header, four entries, double ring on the focused item); CLONE-01 drew those details under the flag. On-screen appearance still needs the native capture/TV check.
- [x] 01.3 text entry and focus order in the rail match — the rail has no text entry in ours (no input path in src/menu.c) and the official capture shows none either (four icons only); focus order is asserted in tests/menu_nuvio.c (Down walks Início -> Busca -> Biblioteca -> Ajustes without wrapping, Up reverses, Right/Back restore content focus). Verified in source; no change needed.
- [x] 01.4 Back from a title returns to the same Home poster (host suites pass)
- [ ] 01.5 cold launch and resume from the TV menu — needs TV
- [~] 01.6 startup transition timing/spinner — the official 96px arc now draws in the initial Home gate and the player (`plrui_anel_nuvio`, see the Loading animation follow-up). The frame math and a 121-frame host comparison match the official keyframes; the real startup timing, fade and TV motion still need a device capture.

### Step 02 — Modern Home `home`
- [x] 02.1 side rail width, position and focus ring — geometry verified against official tokens in src/menu.c (rail 144px, open 392px, item 96/296x104, radius 64, padding 24, gap 20; components-07.css:501-513); `tests/menu_nuvio.sh` PASS both modes. On-TV visual check still pending.
- [~] 02.2 featured banner crop — Forge integration fix applied 2026-11-29: `desenhaArteHero` now passes `pary=1` under the flag (Legacy 0), and GFX_HERO + GFX_HERO_CHEIO use `-= 0.5*(1-1/ra)` so the cover window moves to uv.y=0 (top row) instead of the bottom; both changes are `#ifdef NV_TPK_NUVIO_HOME`, Legacy shader text and call bytes unchanged. Host syntax checks pass with flag off/on (`-DNV_TESTE_HOME` needed for home.c). Not visually verified — GL capture segfaults under Xvfb; needs the on-TV hero check.
- [x] 02.3 hero gradient and left scrim stops — GFX_HERO/GFX_HERO_CHEIO in src/gfx.c already encode the official CSS tokens measured from `.home-modern-hero-media` pseudo-elements: left band 45% (fullscreen 65%) with stops 0/22/46/76%, vertical ramp from 82% (fullscreen 64%). Piecewise-linear clamps pass through the intermediate stops. Verified in source; gradient depth on screen still needs the TV/capture check.
- [x] 02.4 hero title is 52px text, never the logo — Rivet dropped the logo URL under the flag (`urlLogo=NULL` when `nuvioBanner`, src/home.c ~4700) so the `TXT_G52B` branch always draws the name; Forge anchored the band to the measured official y=303..370 with a pure `nuvioBannerTituloY()` (clamped by minTop and the meta line) and made the band constants load-bearing. `bash tests/home.sh` EXIT=0, source/detail/menu suites EXIT=0 (with `LD_LIBRARY_PATH` unset — the Mistral runtime's stale libstdc++ broke the link), SDK syntax off/on OK, `git diff --check` clean. Exact on-screen band still needs the TV check.
- [x] 02.5 hero copy rhythm: title -> meta -> synopsis -> row heading — Rivet pinned `yMeta`/`ySin` to the measured official bands (meta 409..426, synopsis 457..480) with pure helpers `nuvioBannerMetaY()`/`nuvioBannerSinY()`, synopsis clamped ≥8px above the row top (518); the Moderna row anchor already gave heading 518 / posters 582. `env -u LD_LIBRARY_PATH bash tests/home.sh` EXIT=0, "home 1.4.9 banner copy rhythm: ok" printed, SDK syntax off/on OK, `git diff --check` clean. Rendered y needs the TV check.
- [x] 02.6 no `1/10` carousel pill on the 1.4.9 banner — hero draws page dots (`desenhaPontosHero`) in its place; row counters are gated off for Moderna poster rows via `!nuvioModernPosterRow(r)`. Verified in source, r7.
- [x] 02.7 poster size 220x335, 24px gaps, focus ring (r7)
- [x] 02.8 row-heading style and white poster-row labels (r7)
- [x] 02.9 second row is `Sample catalog 2` posters, not `Friends watching` — social row skipped/fallback gated under the flag; Forge fixed the flagged assertions that still used Legacy indices (row 1 vs 2, and 15 vs 16 focus moves). `bash tests/home.sh` EXIT=0 both modes; fixture assertion "home preview second row is Sample catalog 2: ok".
- [x] 02.10 horizontal scroll, backdrop/trailer changes and row pagination — verified "already correct": one Right moves exactly one card, the hero intent follows focus (`fileiraItemIndice` -> heroPendente after the rest delay), and the row scroll offset only moves at the row edge (`alvoScrollFil` 0 mid-row, positive at the last column). Rivet added a 12-card Modern row assert in tests/home_layout.c ("home 1.4.9 row: one card per Right, hero intent follows focus, edge-only scroll: ok"). Crossfade timing and on-screen motion remain TV-only checks.
- [~] 02.11 Continue Watching, Next Up, empty Home and loading states — verified structurally, test-only: Continue Watching renders the FILEIRA_CONTINUE landscape row, Next Up is the "A seguir" card state inside it, empty catalog invents no row, loading reuses the Legacy no-art card. The current review has official loaded and loading frames. Next Up and empty Home remain open; row types asserted in tests/home_layout.c ("home 1.4.9 Continue Watching is a Continue row: ok", "home 1.4.9 empty catalog invents no row: ok"). Suites EXIT=0, syntax off/on OK.
- [~] 02.12 poster hold menu and return focus after an action — the flagged local catalog menu has Details, Add/Remove from library, and Mark watched/unwatched. In the desktop app fixture, holding OK opened it, each tested action updated the sample title or opened Details, and focus returned to the same poster. The local follow-up removes the first-save prompt and passes the isolated action test. Open: the separate Continue Watching action set, live tracking outcomes, and TV remote behavior.
- [!] 02.13 scrolling benchmark on the TV — needs device

### Step 03 — Movie details `detail`
- [x] 03.1 hero art and Resume/Play action row (r7)
- [x] 03.2 no `Director:` line — gated by `NV_NUVIO_DET_DIR_LINHA 0`, 64px slot removed from draw flow and vertical budget, `nuvioSinopseY` helper; `bash tests/detail_nuvio.sh` EXIT=0, syntax off/on OK.
- [~] 03.3 tabular footer digits — JetBrains tabular face: `1m` 29px -> 32px (1.10x). Official ~44px not reachable with any bundled 24px family (best Roboto/Montserrat 34px). The follow-up in the Details worktree moved the existing 32px duration style into an accessor. The code review confirmed that the renderer already used that style before the change. A fresh capture with the same footer content is needed to measure width and baseline. The follow-up remains in its worktree. Measure-pair correction 2026-12-10: same footer row measured at 1080p on both sides — official (legacy `build/source-comparison/r7/movie-details-resume.png`) chip y1002-1046, all footer text in one 18px band y1016-1033 (24px class, chip/country/duration alike), `1m` ink x244-271 (28px, advance ~32px); native before the fix (`detalhe_glass_shot` flag-on) digits y1013-1035 (23px) and `m` ink 25px vs 18px official, so the 32px duration style overshot and the earlier ~44px figure measured advance plus following gap. Fix: `nuvioRodapeEstilo()` returns TXT_V2_24 with the JetBrains tabular family retained; after the fix native digits measure y1017-1033 (17px) with the chip row y1002-1046 identical to official (`build/parity-review/2026-12-10/detail3/comparison-footer-band.png`). `tests/detail_nuvio.sh` 03.3 line: proportional=29 tabular=32 ratio=1.10 (suite still stops at the pre-existing section-21 entity assert, reproduced on the clean tree in earlier slices).
- [x] 03.4 certification chip 46px, radius 8, 1px border (r7)
- [~] 03.5 rating action, comments and cast with live data — verified test-only: the official frames (build/detail-comparison/r4, reference) show only the hero action row (Resume/Play, Play from Beginning, +, watched eye) — no rating control, comments, or cast on the sparse fixture, and ours already hides those sections when empty (`secaoN(SEC_ELENCO/SEC_COMENTARIOS)==0`), with no rating/"..." action in the 1.4.9 action map. A populated cast row renders under the flag ("03.5 cast row appears with data, hides without: ok"). Open: official behavior with populated rating/comments is below the captured fold — unverified; TV check pending.
- [~] 03.6 More Like This / related titles — verified structurally, test-only: the related row is below the fold in every official frame in build/, so no official comparison of layout/labels is possible; ours hides `SEC_RELACIONADOS` when `extras_n_relacionados()==0` and shows it as one focus stop with data ("03.6 More Like This row appears with data, hides without: ok"). Section presence shared with the reviewed Legacy path; suites EXIT=0, syntax off/on OK.
- [~] 03.7 trailer entry and return to the same poster — verified structurally, test-only: `tocarTrailerCheio` (src/detail.c:2720) opens fullscreen and `trailer_evento` (src/detail.c:2933 → src/trailer.c:601) consumes Back without touching `nivel/foco/scrollY`; Home repopulates `itemFoco` from the focused poster on draw (src/home.c:8386-8397) and this path never writes it back. Test sets nivel 1 / SEC_NOTAS / scrollY 321, opens a fake fullscreen trailer, asserts state and the HomeItem snapshot unchanged before and after Back ("03.7 trailer entry/exit preserves detail scroll, focus and Home poster: ok"). Open: Home-side focus return is code-cited, not exercised (detail-only harness); no official trailer frame in build/, no on-TV check.
- [!] 03.8 on-TV Play/Resume and save/rate — needs device

### Step 04 — Source chooser `stream`
- [x] 04.1 panel frame, title, Reload/Close, no counts (r6)
- [x] 04.2 card content: headline, meta, file name, SIZE pill, Playing tag (r6)
- [x] 04.3 focus ring 2px and wider provider pills (r7)
- [x] 04.4 all four tabs render, including `MediaFusion` — tab code was already correct (flag starts the row at "All", no counts, 1.07x pill widths); Forge closed the verification gap: `tests/source_nuvio.c` now asserts `nProvedores == 4` with the fixture (All / AIOStreams / Torrentio / MediaFusion), the labels in addon order, and walks every tab with Right/Left. `env -u LD_LIBRARY_PATH bash tests/source_nuvio.sh` EXIT=0, `git diff --check` clean.
- [x] 04.5 scrim darkness behind the sheet — flag alpha 0.72f, Legacy 0.30/0.42, pure helper with assertions. Forge moved the helper out of `NV_SHOT_HOOKS` (it was breaking detail/menu links); `bash tests/source_nuvio.sh` EXIT=0 both modes, detail/menu EXIT=0, `git diff --check` EXIT=0. Visual darkness still needs the on-TV check.
- [~] 04.6 no-results and failed-source recovery states — implemented and tested: an empty provider tab keeps its pill (atualizarProvedores re-adds the chosen provider when its answer has zero sources) and shows the sheet empty state; empty messages reuse existing i18n keys, none invented; a failed source stays visible and only loses automatic playback (asserted). `bash tests/source_nuvio.sh` EXIT=0 both modes, SDK syntax off/on OK, `git diff --check` clean. Open: exact official empty-state wording/layout could not be verified — the 1.4.9 reference now supplies the empty-state text. The follow-up adds those two lines and keeps request-failure and filter messages separate. Compare actual empty and retry states on TV.
  - Strict review: the flagged source sheet now shows a focusable Retry action after an actual failed request with no rows. A healthy empty tab keeps its own message. Forge independently rebuilt the flagged desktop source test, verified the failure message and Retry through remote events, and integrated the exact tested files locally. Tizen-mode source syntax passed with the flag on and off. The rendered error panel and a live request/retry on Samsung TV remain open.
- [x] 04.7 Back restores selection and filters — Rivet found the 0/0 case only passed by a hard reset; added flag-only snapshot statics `nuvioAberturaFiltro`/`nuvioAberturaFoco` (src/streams.c ~545, ~4562): reopen restores the opening tab and row index (row-by-index contract when the list is re-fetched), Legacy open/Back untouched. `bash tests/source_nuvio.sh` EXIT=0 both modes with "Back restores opening tab and row: ok", SDK syntax off/on OK, `git diff --check` clean. Only the 0/0 opening case is asserted; on-TV behavior unverified.
- [ ] 04.8 autoplay and Continue Watching resume prompt — needs TV
- [x] 04.9 real sign-in route and four real streams probed locally (r6)

### Step 05 — Video player `player`
- [x] 05.1 opening, buffering and retry states — flag-only 1.4.9 overlay in `src/player.c`: four-band 0.28/0.58/0.92 scrim, 640x230 identity cap, official 96px rounded-arc buffer ring (`plrui_anel_nuvio`, replacing the 12 dots), 0.94 full-screen error veil with one 220x56 Go Back (Go Back -> sources). `tests/player_nuvio.sh` EXIT=0 both modes, `tests/plrui_anel_nuvio.sh` ok (phase vs the official keyframes), 121-frame render compared at 0.44/255 mean difference, SDK syntax off/on OK, `git diff --check` clean. Official visual proof now exists: `build/official-capture/r11/official-player-error-1.4.9.png`. The first comparison found the Go Back button pinned at 72% of screen height; Rivet fixed it under the flag by computing the centred stack (`nuvioErroButtonY`) in `src/player.c`, and Forge re-ran the suite both modes / host syntax / diff check (all EXIT=0) and recaptured the [fixed side-by-side](build/official-capture/r11/player-error-comparison-r11-fixed.png). Remaining player states have no official frame yet.
- [~] 05.2 pause and remote seek — Rivet aligned the control gradients to the official 150px 0.70->0 top and 200px 0->0.80 bottom under the flag; the Legacy three-gradient branch is untouched. Forge reviewed the diff, re-ran `tests/player_nuvio.sh` EXIT=0 both modes (on: "pause/seek metrics"), `gcc -fsyntax-only -DNV_TPK -include src/tpk.h` off/on EXIT=0, `git diff --check` EXIT=0; `nuvio-tpk-sdk` is not installed on this host (exit 127), so the SDK-specific syntax pass is Rivet's report, not re-verified here. Open gaps, deliberately not invented: the 8px track is now drawn during seek. The paused information still uses the native `pausao` sheet. The official delayed pause frame needs a distinct renderer and an actual playback check. Pause-overlay-active hiding is approximated by the existing `pausao_visivel() -> visivel=0` path. No GL capture or on-TV check.
- [x] 05.3 control overlay and its timeout — real mismatch fixed: official `resetControlsAutoHide()` hides after 4200ms (`playerScreenMethods-30-schedule-buffering-spinner-refresh.js:280-286`), native used 4000ms. Flag-only `nuvioEscondeMs()=4200` in `src/player.c` used by the hide condition; Legacy accessor returns `PLR_ESCONDE_MS` verbatim. Paused/dialog/seek suppression already matches the JS, so no change there. Forge reviewed the diff, re-ran `tests/player_nuvio.sh` EXIT=0 both modes (on: "4200ms control timeout"), host `gcc -fsyntax-only -DNV_TPK -include src/tpk.h` off/on EXIT=0, `git diff --check` EXIT=0; SDK tool not installed here (exit 127), Rivet reported it passing. Open gap: `NV_NUVIO_CTRL_FADE_MS=200` (`components-30.css:419`) is asserted but not wired into the spring-based control animation — that needs broader OSD animation work; no fade curve or on-TV check. Static screenshots cannot show a timeout.
- [~] 05.4 Audio, subtitle and speed panels — integrated a standalone [Speed picker](build/parity-review/2026-12-03-strict/05-speed-picker-comparison.png). It opens on the current rate, keeps focus separate from the applied rate, applies on OK, and restores the Speed action on Back. The host test exercises opening, focus limits, re-opening, selecting and Samsung Back scancode handling. Font width, checkmark and bottom clipping differ in the comparison. The native Speed action stays on the transport bar. TV playback, passthrough, audio/subtitle presentation and missing sample-rate metadata remain open.
- [~] 05.5 in-player source and episode panels — flag-only episode sheet in
  `src/episodios.c` now follows the official `components-45.css:398-473` /
  `components-46.css:1-120` metrics: 520px panel, 24px padding, 40px Close
  pill and season tabs, 130x90 still, 110px rows, 14px gaps, 2px focus ring,
  current-episode check and no-tabs single-season behavior. Focus order and
  Back/OK transitions are asserted in `tests/player_panels_nuvio.c` and the
  script passes in both flag modes. The integrated E/C keyboard routes switch
  between Episodes and Sources, preserve a nested source dialog, and leave
  Sources open if the title has no episodes. C uses the existing source action
  to carry the active episode and source preferences. Forge reran the SDL app
  routing test in both modes, including the existing on-screen OK buttons for
  a normal TV remote, and verified host Tizen-mode syntax. The native route
  still uses separate sheets. A populated comparison of the official in-panel
  Streams view, remote Back and Samsung-device behavior remains open.
- [ ] 05.6 exit and resume the same title — needs TV

### Step 06 — Series details and episode player states
- [x] 06.1 season tabs and episode navigation — Rivet found a real mismatch: shared Glass constants were 60px/26px/20px, official 1.4.9 (`refs/NuvioTVSmart/css/components-53.css`) is 80px tabs, 19/40 padding, radius 40, 32px text, 24px gap. Flag-only accessors `nuvioTempH()/Gap()/Fonte()` in `src/detail.c`; Legacy accessors unchanged. `tests/detail_nuvio.sh` EXIT=0 both modes, SDK syntax off/on OK, `git diff --check` clean. Screenshots r10 below. `tests/detail_eps.sh` could not run (`rg` missing on this host).
- [x] 06.2 watched/unwatched presentation and episode menus — Rivet found a real mismatch: the native text chip "Assistido" (28px icon, no idle state) vs official 48px badge at 24px top/right, filled accent + 32px check when watched, 2px dashed idle ring when not, no text (`components-42.css:447-505`, `components-53.css:298-312`). Flag-only `nuvioEpStatusRect/nuvioEpStatusDesenhar` in `src/detail.c`; Legacy `desenhaAssistidoEpisodio` untouched, 06.1 edits preserved. Episode menu left on the reviewed legacy path — no official frame exists, so no text/placement invented. Forge reviewed the diff, re-ran `tests/detail_nuvio.sh` EXIT=0 both modes (on: "06.2 episode watched/unwatched status badge: ok"), `gcc -fsyntax-only -DNV_TPK -include src/tpk.h` off/on EXIT=0, `git diff --check` EXIT=0; recaptured r10 proofs. SDK syntax tool is not installed here (exit 127); Rivet reported it passing. Gaps: `tests/detail_eps.sh` still cannot run (`rg` missing), no on-TV check; visual proof is native-only.
- [x] 06.3 resume target, spoiler blur, shuffle option — verification, no src change; 06.1/06.2 edits preserved. Official `metaDetailsScreenMethods-05-resolve-initial-selected-season.js:206-223` picks resumeVideoId -> resumeSeason/Episode -> nextEpisodeToWatch; `metaDetailsScreenMethods-10-get-episode-card-presentation.js:31` blurs unwatched when the setting is on. Native `src/detail.c:1740-1750` uses the Continue Watching season/episode then falls back to `primeiroEpRegular()` (skips specials); `src/detail.c:5990-5998` blurs when `ajustes_desfocar_nao_assistidos() && vistoep_estado != 1` (unknown blurred too) — matches. Rivet added only asserts in `tests/detail_nuvio.c`. Forge re-ran `tests/detail_nuvio.sh` EXIT=0 both modes (on: "06.3 resume target and spoiler blur conditions: ok"), host gcc syntax off/on EXIT=0, `git diff --check` EXIT=0; SDK tool not installed here, Rivet reported it passing. Gaps: resume fallback is `primeiroEpRegular` rather than official `nextEpisodeToWatch` (documented native decision, no official frame to override it); the official shuffle settings dialog (enabled/scope/resume, shuffle again, change selection) is not implemented — native single shuffle button kept, no labels invented; `tests/detail_eps.sh` still blocked by missing `rg`; no visual/on-TV check.
- [~] 06.4 Credits and Next Episode — cast cards use the official dimensions. The compact [Next Episode desktop capture](build/parity-review/2026-12-03-strict/06-native-next-episode.png) shows the lower-right card, episode number and title, countdown and Play button. The native flow still needs comparison against playback in the official app, including controls visible, source search, unaired episodes, subtitle placement and live Samsung TV behavior.

## Group 2 — First run and profile data (current)

- [x] 07 Account and sign-in `account`, `authQrSignIn`, `authSignIn` — Wave 1 integrated to main 2026-12-09 (parity/local base); host suites pass on main, TV/live checks still pending.
- [~] 07.1 unified QR/email sign-in shell and TV remote focus — the signed-out
  QR layout and its English arrow navigation were checked against the 1080p
  1.4.9 fixture. Refresh QR is the initial focus. Back closes the server menu
  or email form first and exits from the native signed-out gate. The Terms link
  asks the system to open the official page. Open: custom server, guest and
  connected-account routes, other locales, and the TV remote and Terms checks.
- [~] 07.2 QR/email status, expiry, retry and validation — the QR card shows
  the manual short-code route, the server-derived countdown and the pending
  or expired message. The display keeps the QR after expiry. Refresh queues
  behind any active poll and generates a new code. The active and expired
  layouts were checked side by side on desktop. Open: real phone approval,
  manual code entry, display wrapping in longer translations and expiry/refresh
  on Samsung hardware.
- [x] 08 Connect to custom server `serverConnection` — implemented 2026-12-09 without CodeBuddy (contaextra.c/.h + login server menu): discovery parse/validation with every official error, async fetch, review with security warnings, trust switch persisted per device (nuvem_definir_servidor) ending the session, official-server restore; `tests/contaextra_nuvio.sh` + `tests/login_nuvio.sh` PASS both modes. Live self-hosted discovery and TV checks pending; app-restart-on-switch is a session restart here, not a process restart.
- [x] 09 Sync code `syncCode` — implemented 2026-12-09 (syncode store in contaextra.c + screen): current code display, Set (keyboard, trimmed)/Clear/Back; entry is the login server menu (the official router registers the route with no navigator found). `tests/contaextra_nuvio.sh` PASS both modes. TV check pending.
- **10 Profile chooser and editor** `profileSelection` — see the component marks below.
  - [~] 10.1 profile chooser geometry and focus treatment — the follow-up adds the in-tree wordmark, Add Profile action, primary star badge, compact card spacing and a stable focus stop for Add Profile. Native resolves standard catalog avatars using the public avatar path or absolute URL, and retries after a failed catalog request. Open: compare the chooser with the same live account and verify actual member-only avatars and saved background selections.
  - [!] 10.2 PIN keypad order and D-pad mapping — official
    `components-04.css:98-125` fills the 3-column keypad as `1-9, delete, 0`
    and places the final `0` in the middle column. The clone flag now uses the
    official `delete, 0, empty` bottom row and remaps Down/Left/Right so focus
    never lands on the empty cell; Legacy keeps its existing phone order.
    `tests/clone01_nuvio.sh` passes both modes, host syntax is clean off/on,
    Legacy preprocessed output is unchanged, and `git diff --check` passes.
    Remaining for this checkpoint: verify the keypad order and bottom-row focus on TV.
  - [!] 10.3 PIN keypad metrics — official `components-04.css:98-125` uses
    100x70 keys, 14px gaps, a 12px radius, and a 36px label. The clone flag
    now uses those dimensions (with the native `TXT_HEADLINE` face), while
    Legacy keeps its 96x96 pill keys. The pad is 328x322 and ends at y=862.
    Both-mode clone tests, host syntax, diff check, and Legacy preprocessing
    comparison pass. Remaining for this checkpoint: compare the keypad size, labels, gap and radius on TV.
  - [!] 10.4 PIN unlock copy and status states — official
    `profileSelectionScreen.js:85-115` and `profileSelectionScreenMethods-03-render-pin-overlay.js`
    use the profile-specific unlock heading, remote/keyboard support line,
    verifying text, invalid-PIN text, and backend verification failure text.
    The clone flag now uses those strings while Legacy keeps its Portuguese
    copy. Both clone modes, host syntax, diff check, and Legacy preprocessing
    comparison pass. Remaining for this checkpoint: verify the displayed unlock, verifying and error copy in a live PIN session.
  - [!] 10.5 PIN hints and error-state color — official
    `components-04.css:40-94,145-170` supplies the forgot/back copy and the
    red error treatment. The clone flag now draws the official forgot/back
    hints below the keypad and turns the entered dots red for PIN/backend
    errors; Legacy keeps its previous dots and copy. Both clone modes, syntax
    off/on, `git diff --check`, and Legacy preprocessing comparison pass.
    Remaining for this checkpoint: verify hints and error color on TV. Box animation is tracked in 10.7.
  - [!] 10.6 PIN active cursor — official `components-04.css:58-78` uses a
    4x80px active cursor, hidden while verifying or in an error state. The
    clone flag now draws that cursor at the next digit position and tests its
    visibility and X placement; Legacy output remains unchanged. Both clone
    modes, syntax off/on, diff check and Legacy preprocessing comparison pass.
    The box row landed in 10.7. Verify the cursor blink and verifying/error visibility on TV.
  - [!] 10.7 PIN box row and focus animation — official
    `components-04.css:1-94,176-203` uses a centered four-box row (236x236px,
    28px gap, 2px idle / 4px active or error border), filled dots, a blinking
    cursor and a 260ms error shake. The clone flag now reflows the complete
    PIN stack so the row, support copy, 100x70 keypad and forgot/back hints all
    fit at 1080p; the cursor blinks on the same 520ms cadence and error boxes
    use the official red treatment. `tests/clone01_nuvio.sh` passes both modes,
    host syntax is clean off/on, `git diff --check` passes, and Legacy
    preprocessing remains unchanged. The native error shake now moves the actual box row for 260 ms using the reference displacement points. Verify the feel of the motion and reduced animation on TV.
  - [!] 10.8 profile editor PIN management routes — official
    `profileSelectionScreenMethods-05-sync-editor-preview.js:120-171,273-340`
    and `profileSelectionScreenMethods-06-submit-completed-pin.js:20-116`
    call `set_profile_pin` with an optional current PIN and `clear_profile_pin`
    with the current PIN, accepting exactly four digits and changing the lock
    state only after a successful 2xx response. The clone flag now exposes
    those two guarded RPC paths in `src/perfis.c/.h`, validates four digits,
    and updates the in-memory lock state only after success; the harness covers
    both operations and rejects short PINs. Legacy preprocessing stays
    unchanged and the existing profile harness passes in both modes. The editor overlay and confirmation/retry paths landed in 10.9 and 10.12–10.14. Pending authenticated device check.
  - [~] 10.9 profile editor shell and focus order — official
    `components-04.css:366-387` and `components-05.css:7-39,47-73,192-269,300-327,329-398`
    define the preview column, field, divider, picker pane, empty catalog card,
    and disabled Save style. `profileSelectionScreenMethods-02-render-editor-overlay.js:70-111,130-210`,
    `profileSelectionScreenMethods-04-get-preferred-editor-avatar-button.js:21-172`,
    `profileSelectionScreen.js:321-340`, and
    `profileSelectionScreenMethods-05-sync-editor-preview.js:213-239` define the
    editor shell, focus order, empty-catalog category, and hold-to-options entry.
    Under `NV_TPK_NUVIO_HOME`, `src/perfilsel.c` now has guarded shell geometry,
    a separate 30px name input and Cancel label, the official 96px/86px
    border-box heights, empty avatar state, and D-pad focus mapping. Create and name changes now save through the authenticated profile sync RPC. Other editor fields still need live catalogs and persistence. `tests/clone01_nuvio.c` asserts
    geometry, the field/button metrics, selected-content focus, category-first
    movement, and avatar/background grid movement. `tests/clone01_nuvio.sh`
    and `tests/perfilsel.sh` pass; host syntax off/on, `git diff --check`, and
    byte-identical Legacy preprocessing pass. Commit `129963b` is pushed to the
    personal repository. The Options entry and Create are implemented. Open: live avatar/background catalogs and entitlement, copy settings, and real TV visual and remote proof.
  - [~] 10.10 Profile Options hold entry and Edit route — official
    `profileSelectionScreen.js:84` sets a 650ms hold delay;
    `profileSelectionScreenMethods-05-sync-editor-preview.js:99-190,213-271`
    opens Profile Options and restores focus on dismiss;
    `profileSelectionScreenMethods-07-activate-focused-node.js:106-120`
    routes Edit to the editor. Under `NV_TPK_NUVIO_HOME`, the native pointer
    hold opens a guarded dialog, Edit opens the 10.9 shell, and Back restores
    the held profile. The dialog geometry and fallback focus are asserted in
    `tests/clone01_nuvio.c`; clone tests both modes, `tests/perfilsel.sh`, host
    syntax off/on, `git diff --check`, and byte-identical Legacy preprocessing
    pass. Commit `e24c145` is pushed to the personal repository. Open: the
    pointer hold uses the shared 700ms threshold rather than 650ms; dialog title
    weight is 700 instead of official 500; 1.1 focused-button scale and
    150ms/75ms transitions are approximated or absent. PIN, delete, and
    copy-settings actions and TV visual proof remain. Keyboard long-Enter is
    implemented and separately recorded in 10.11; its remote check is still
    TV-blocked.
  - [!] 10.11 Profile Options long-Enter handling on the TV remote — official
    `profileSelectionScreen.js:84` sets the 650ms threshold;
    `profileSelectionScreenMethods-07-activate-focused-node.js:253-258` starts
    one pending hold for the focused profile, and
    `profileSelectionScreenMethods-05-sync-editor-preview.js:213-261` opens
    Options, decides short versus long release, and consumes the hold.
    `refs/NuvioTVSmart/js/ui/components/nuvioDialog.js:78-85,328-352` initializes
    `suppressEnterUntilKeyUp` and blocks Enter until its keyup. Under
    `NV_TPK_NUVIO_HOME`, the native keyboard path uses 650ms, preserves the
    clock across same-slot firmware `repeat=0` events, opens Options while held,
    and consumes Enter until keyup on every dialog-open path; quick release
    still selects the focused profile. `tests/clone01_nuvio.sh` passes both flag
    modes, `tests/perfilsel.sh` passes, gcc syntax checks for
    `src/perfilsel.c` and `tests/clone01_nuvio.c` pass off/on,
    `git diff --check` is clean, and Legacy preprocessing is byte-identical.
    Commit `e0a7ab1` is pushed to the personal repository. TV-blocked: the full
    hold-to-dialog path has no host profile fixture, and hardware repeat/650ms
    feel requires the TV remote.
  - [!] 10.12 Set PIN from Profile Options — official
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-05-sync-editor-preview.js:113-131,273-306`
    shows the Set PIN action for an unlocked profile and opens the PIN overlay;
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-06-submit-completed-pin.js:20-49,117-143`
    defines four-digit entry, confirmation, persistence, and failure handling.
    Under `NV_TPK_NUVIO_HOME`, the native Options dialog shows Set PIN for an
    unlocked profile and runs create/confirm, mismatch retry, asynchronous
    save, failure recovery, Back handling, and the saved toast through the
    existing `perfis_definir_pin` API. D-pad focus remains live during save;
    Enter/Delete/entry stay blocked. Save results obey the API's boolean
    contract. The Enter-until-keyup latch and Escape/Back versus Backspace/
    Delete behavior match the official routes. `src/perfilsel.c` and
    `tests/clone01_nuvio.c` are the only changed source files. Checks pass:
    `env -u LD_LIBRARY_PATH bash tests/clone01_nuvio.sh` (flag off/on),
    `bash tests/perfilsel.sh`, gcc syntax for both files off/on,
    `git diff --check`, and byte-identical Legacy preprocessing (with TPK,
    harness, and plain variants). The host harness has no profile fixture, so
    it covers state transitions and injected API outcomes but cannot drive the
    real Options-to-overlay route or a live save round trip. The source-rendered
    official fixture uses a fake `Yatin` profile at 1905x1080; it is evidence
    for reference UI only, not a native or TV capture. See
    `build/official-capture/r10.12/official-options-set-pin.png`,
    `build/official-capture/r10.12/official-pin-create.png`,
    `build/official-capture/r10.12/official-pin-confirm.png`, and
    `build/official-capture/r10.12/official-pin-saved-toast.png`; fixture
    source is in the same folder.
    TV-blocked: the real profile-backed route/save, native visual match, and
    remote feel remain unchecked.
  - [!] 10.13 Change PIN from Profile Options — official
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-05-sync-editor-preview.js:113-131,273-306`
    shows Change PIN for a protected profile and opens `verify-change`;
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-06-submit-completed-pin.js:20-49,71-95,107-115,117-143`
    verifies the current PIN, carries it into the new-PIN overlay, then saves
    the confirmed new PIN. The guarded Change route is in
    `src/perfilsel.c` with assertions in `tests/clone01_nuvio.c`; current-PIN
    verification, the passed `p_current_pin`, failure retry state, and
    Back/D-pad behavior while verification is in flight are covered at the
    host event/result boundary. Commit `f3c451d` is pushed. Clone suite both
    flag modes, `tests/perfilsel.sh`, gcc syntax off/on, `git diff --check`,
    and byte-identical Legacy preprocessing pass. Reference captures use the
    official `ProfileSelectionScreen` module with a fake Yatin profile at
    1905x1080; they document reference UI only, not native/TV output. See
    `build/official-capture/r10.13/official-options-change-pin.png`,
    `build/official-capture/r10.13/official-verify-change.png`,
    `build/official-capture/r10.13/official-incorrect-current-pin.png`, and
    the fixture source in that folder. Host tests cannot drive the live
    Options-to-overlay route or authenticated verification/save RPC, and no
    TV visual or remote check was possible; keep these explicitly blocked.
    No TPK build or Actions run was started.
  - [!] 10.14 Remove PIN from Profile Options — official
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-05-sync-editor-preview.js:133-143,273-306`
    adds Remove PIN only for a protected profile and opens `verify-remove`;
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-06-submit-completed-pin.js:51-68,167-189`
    checks the current PIN, clears the lock only after success, shows the
    removal toast, and handles failure/input while a request is active.
    The protected-profile Remove PIN row now opens the official single-entry
    `verify-remove` flow and calls the existing `perfis_remover_pin` helper;
    successful removal clears the lock and shows the saved toast, while a
    refusal keeps the overlay open with the official current-PIN error. The
    in-flight support copy is `Verifying…` for this single-entry operation
    and remains `Saving…` for Set PIN. All Nuvio-specific changes are guarded
    by `NV_TPK_NUVIO_HOME`; only `src/perfilsel.c` and
    `tests/clone01_nuvio.c` changed. Commit `b87b75c` is pushed.
    `env -u LD_LIBRARY_PATH bash tests/clone01_nuvio.sh` passes both flag
    modes; `bash tests/perfilsel.sh`, gcc syntax off/on for both files,
    `git diff --check`, and byte-identical Legacy preprocessing pass. The host
    harness has no profile fixture, so it cannot verify the live Options-row
    route or actual `perfis.c` lock flip/RPC end-to-end. Official-source UI
    captures with a fake Yatin profile are reference evidence only, not native
    or TV proof: `build/official-capture/r10.14/official-options-remove-pin.png`,
    `build/official-capture/r10.14/official-verify-remove.png`, and
    `build/official-capture/r10.14/official-incorrect-current-remove.png`.
    TV-blocked: live profile-backed flow, native visual match, and remote feel.
    No TPK build or Actions run was started.
- [!] 11 Choose experience and initial layout `experienceModeSelection`
  `refs/NuvioTVSmart/js/ui/screens/onboarding/experienceModeSelectionScreen.js:29-115`
  defines Essential/Advanced, Advanced-to-layout, Modern/Grid/Classic choices,
  profile-scoped setting writes, and route transitions;
  `refs/NuvioTVSmart/css/components-55.css:110-190` defines the screen, cards,
  focus state and two-/three-column grids;
  `refs/NuvioTVSmart/js/core/profile/experienceModeRouting.js:5-23` defines
  first-run route selection. Split into these small checkpoints:
  - [~] 11.1 Experience/layout selection shell and focus navigation — the new
    standalone `src/experiencia.c`/`.h` module renders the two mode cards and
    three layout cards, advances Advanced to the layout step, and records the
    selected final choice. Left/Right movement, both edge clamps, Enter paths,
    official fallback copy, and CSS-derived card geometry are asserted in
    `tests/experiencia_nuvio.c`; both test modes pass. Commit `00c1dcf` is pushed.
    `tests/clone01_nuvio.sh`, `tests/perfilsel.sh`, gcc syntax off/on for both
    new C files, whitespace checks, and the empty flag-off preprocessing check
    pass. The host harness does not execute drawing; no native screenshot or TV
    visual/remote check was made. Typography uses nearest existing text styles
    (76px title vs 68px, 28px subtitle vs 27.2px, 33px card title vs 30.6px,
    22px detail vs 22.7px), and the themed web wordmark uses the native current
    horizontal logo. No official fixture capture was made for this substep.
    App routing and persistence remain for 11.2; 11.1 is TV-blocked for visual
    and remote proof.
  - [!] 11.2 Mode/layout persistence and first-run routing — profile-scoped
    persistence, account-blob apply/merge, and first-run routing are implemented
    in `src/app.c`, `src/app.h`, `src/experiencia.c`, `src/experiencia.h`, and
    `src/ajustes.c`; `tests/app_experience_nuvio.c` and
    `tests/app_experience_nuvio.sh` cover both modes. `experience_settings`
    applies and exports `mode`/`addon_setup_skipped`; `layout_settings` applies
    and exports `selected_layout`/`has_chosen_layout`, including default
    `MODERN`/false and creation from an empty `{}` pull base. The official
    `getCachedInstalledAddons()` filters `getInstalledAddonUrls()` through the
    enabled-state predicate (`refs/NuvioTVSmart/js/data/repository/addonRepository.js:606-616`),
    so the cached-set term in `experienceModeRouting.js:14-17` adds no route
    case beyond the enabled-installed-addon check implemented by
    `addons_ativo()`. The native Essential route currently opens `TELA_ADDONS`
    as a stand-in for `essentialAddonSetup`; the dedicated flow remains step 13.
    New `layout_settings` features contain the two initial-layout keys managed
    here; existing neighboring server keys are preserved. Forge reviewed the
    diff, fixed the empty-root merge case, and pushed commit `acf33b2`.
    `env -u LD_LIBRARY_PATH bash tests/app_experience_nuvio.sh` passes Legacy
    smoke and flagged profile/route/blob cases; `tests/clone01_nuvio.sh` passes
    both modes; `tests/perfilsel.sh` passes; gcc syntax off/on passes for every
    changed C file; `git diff --check` is clean; Legacy preprocessing is
    byte-identical for `src/app.c`, `src/app.h`, `src/ajustes.c`, and
    `src/experiencia.c`. TV-blocked: first-run app integration, GL rendering,
    and remote behavior have not been exercised on a television. No TPK or
    Actions work was started.
  Current assignment: 16.1. Required checks: the new classic-home harness in
  both flag modes, the existing home harnesses, `tests/clone01_nuvio.sh`,
  `tests/perfilsel.sh`, gcc syntax off/on for every changed C file,
  `git diff --check`, and byte-identical Legacy preprocessing for every
  touched tracked file.
- [x] 12 Add-ons manager `plugin` — Wave 1 integrated to main 2026-12-09 (parity/local base); host suites pass on main, TV/live checks still pending.
  `refs/NuvioTVSmart/js/ui/screens/plugin/pluginScreen.js:16-54,155-228,252-390,394-510`
  defines the phone-manager panel, QR overlay, refresh action, focus, and Back;
  `refs/NuvioTVSmart/css/components-27.css:357-416` and
  `refs/NuvioTVSmart/css/components-28.css:71,264-370` define the centered
  panel, action rows, and QR dialog. Split into these small checkpoints:
  - [!] 12.1 Add-ons route shell, QR manage-from-phone overlay, and refresh —
    implemented in `src/addonsui.c`, `src/addonsui.h`, and
    `src/ajustes_ux_ilha.inc` with new `tests/addons_manager_nuvio.c`/`.sh`;
    every official-only change is guarded by `NV_TPK_NUVIO_HOME` and Legacy
    preprocessing stays byte-identical for the three tracked files. With the
    flag, `TELA_ADDONS` is the official `plugin` route: centered 960px hero
    (title 48/64, lede 28/40 wrapped at 760, meta 22/32, status 18/26 per
    `components-27.css:357-416`), 144px action rows (880px, radius 36, grid
    56|1fr|40 gap 32 pad 0 40, focus #303030 + inset 2px ring + scale 1.01),
    the QR overlay (rgba(0,0,0,.85), 440px QR from own cached texture, url
    28/40, focused Close pill 80px), official English copy with the
    Essential/Advanced variants, the exact `buildSyncStatusText` table
    (pluginScreen.js:76-91) over live sync state, the mount-scheduled initial
    refresh (430 ms after mount when signed in, forward-difference one-shot
    with a 2 s stale window as the cleanup equivalent), the explicit refresh
    with the official refreshInstalledAddons+clearCache reconcile mapped to
    desc_tirar_fileiras_de_addons_ausentes+desc_repetir on the manualPedido
    1->0 edge on success AND failure, and official keys (pluginScreen.js:460-509):
    overlay Back consumed, rows move with edge clamp, single column, Enter
    opens the QR on row 0 / runs refresh on row 1, Back exits via Router.back
    semantics. During review Rivet repaired the mount-tick timer and the
    reconcile arm/edge; Forge hardened the centered-wrap helper against a
    latent line-buffer overflow (unreachable with the fixed copy) and pushed
    commit `49a7b4e` (fork main, Yatin-Code/nuvio-native-tizen). Checks:
    `tests/addons_manager_nuvio.sh` passes both modes (legacy Glass untouched
    including the clock edge; official mount, both copy variants, the five
    status cases, keys, overlay, timer window, reconcile edge, remount),
    `tests/clone01_nuvio.sh` passes both modes, `tests/perfilsel.sh` passes,
    gcc syntax clean off/on for `src/addonsui.c` and off/-DNV_TPK/-DNV_TPK
    +`NV_TPK_NUVIO_HOME` for `src/ajustes.c`, `git diff --check` clean.
    Recorded gaps: Advanced shows 2 of the official 5 rows (Reorder home
    catalogs/Add-on order/Collections are steps 14/15/23 and the official
    refresh row is row 4 in Advanced); the official keeps the focused row
    across route re-entries (pluginScreen.js:40-41 singleton state) while the
    native remounts at row 0; icons are substituted (qr_code_2/phone_android/
    hourglass_top/sync/close -> aj_puzzle/aj_smartphone/aj_loader/
    aj_rotate-cw/aj_x); the error status reflects the whole native sync cycle
    rather than the LibrarySyncService pull-only state; refresh without a
    session is a no-op where the official still attempts a pull; the 350 ms
    route-enter fade and QR dialog enter animation are not drawn; the official
    sidebar inside .addons-shell is not drawn (native chrome stays the app
    menu); pointer targets are not registered (TV remote first). Rendering and
    remote behavior are harness-verified only (TV-blocked). Official-route
    visual reference: `build/official-capture/r12.1/` (desktop render fixture
    serving the official refs css/js; not a TV capture). No TPK or Actions
    work was started.
  Current assignment: 16.1. Required checks: the new classic-home harness in
  both flag modes, the existing home harnesses, `tests/clone01_nuvio.sh`,
  `tests/perfilsel.sh`, gcc syntax off/on for every changed C file,
  `git diff --check`, and byte-identical Legacy preprocessing for every
  touched tracked file.
- [~] 13 Essential first-run add-on setup `essentialAddonSetup` — implemented
  as new `src/essencial.c`/`.h` (whole module under `NV_TPK_NUVIO_HOME`) with
  `TELA_ESSENCIAL_SETUP` in `src/app.h`; `src/app.c` routes `EXP_ROTA_ADDONS`
  to it at every completion point (boot `js/app.js:449`, post-profile-choice,
  post-login, and post-Essential-choice), mounts it, takes over
  evento/desenhar, and runs finish: skip persists `addonSetupSkipped` per
  profile via `experiencia_conta_aplicar` + `sync_proteger_ajustes_locais`
  and routes Home (official forceReload via the hidden-mounted home), the
  add-ons card opens the 12.1 plugin screen (official
  Router.navigate("plugin",{essentialSetup:true})); the four overlay guards
  (spotPode, relogioFocoPermitido, deeplink, app_central_pode) cover the new
  screen. The follow-up restores Essential setup when backing out of Add-ons opened from it. Official English fallback copy, Left/Right focus clamped at the
  two cards, Enter freezes the choice; the shell reuses the 11.1
  experience-mode measures (components-55.css:110-190). Rivet also repaired
  the pre-existing 12.1 flag-on link breakage in
  `tests/app_experience_nuvio.sh` (src/addonsui.c now compiles per mode,
  proven pre-existing at clean HEAD); Forge reviewed the diff with no
  corrections and pushed commit `93ba6dd`. Checks: `tests/essencial_nuvio.sh`
  and `tests/app_experience_nuvio.sh` pass both modes,
  `tests/clone01_nuvio.sh` passes both modes, `tests/perfilsel.sh` passes,
  gcc syntax clean off/on for `src/app.c`/`src/essencial.c` and the two test
  files, `git diff --check` clean, Legacy preprocessing byte-identical for
  `src/app.c`/`src/app.h`, and the new module preprocesses empty without the
  flag. Recorded gaps: check plugin Back and the restored setup focus in the packaged app. TELA_ADDONS does not consume the remaining essentialSetup screen options; rendering/font
  metrics/remote behavior are harness-verified only (TV-blocked); no
  route-fade animations. No TPK or Actions work was started.
- [~] 14 Reorder Home catalogs `catalogOrder` — implemented as new
  `src/catalogos.c`/`.h` (whole module under `NV_TPK_NUVIO_HOME`) with
  `TELA_CATALOGOS` in `src/app.h`; `src/app.c` opens it from the plugin
  screen's new "Reorder home catalogs" row, takes over
  evento/atualizar/desenhar, routes Back back to `TELA_ADDONS`, and covers
  the screen in the four overlay guards (spotPode, relogioFocoPermitido,
  deeplink, app_central_pode). Official English fallback copy
  (catalogOrderScreen.js:287-298), the model collected from the native
  fileiras table (collection rows "N folders" per homeCatalogs.js:220,
  catalogs "Name - Type", app rows excluded), singleton focus
  (focusRow/focusCol survive unmount, normalizeFocus clamps), the reorder
  session with Enter confirm and exact Back cancel (restore walks fil_mover
  back to the origin index), the 3000 ms pinned-to-top toast, Enable/Disable
  via fil_alternar/fil_remover (Enable re-enables in place), and persistence
  through fil_mover with sync_proteger_ajustes_locais + desc_remontar_fileiras
  (fileirasReagir). Advanced mode adds the third plugin row (official
  data-row 1, icon tune -> aj_sliders-horizontal, tail chevron_right,
  official title/subtitle per pluginScreen.js:285-299); Essential stays 2
  rows; Add-on order/Collections rows remain for steps 15/23 (no dead rows).
  The 12.1 focus gap folded in: `TELA_ADDONS` keeps the focused row across
  route re-entries (ofLinha clamped to the row count at mount,
  pluginScreen.js:40-41/:133-137); tests updated (reopen lands on the kept
  row; a row that vanished clamps to 0). The Essential mount refuses
  catalogOrder and remounts the plugin route (catalogOrderScreen.js:41-44).
  Checks: `tests/catalogos_nuvio.sh` passes both modes (copy, model, guard,
  singleton focus, session confirm/cancel, Enable/Disable in place),
  `tests/addons_manager_nuvio.sh`, `tests/app_experience_nuvio.sh`,
  `tests/clone01_nuvio.sh` pass both modes, `tests/perfilsel.sh` passes,
  gcc syntax clean off/on for the changed C files, `git diff --check` clean,
  Legacy preprocessing byte-identical for the five touched tracked files
  (verified same-path for the test file; the first-pass diff was only the
  assert `__FILE__` artifact), and the new module preprocesses empty without
  the flag. Recorded gaps: the native reorder runs among ENABLED rows only
  (fil_mover skips hidden rows; hidden rows lose the reorder control, the
  same mechanism as official pinned rows); HomeCatalogStore setOrder has no
  native account writer by design (pushing would overwrite the owner's other
  devices) — changes stay local; collection.pinToTop has no native field, so
  lock/toast are implemented but dormant (trancada() always 0); customTitles
  has no native store (h2 uses fil_titulo); no media-server catalogs; Back
  uses the flat hand-off (TELA_CATALOGOS -> TELA_ADDONS reopen), not the
  official nav stack; rendering and remote behavior are harness-verified
  only (TV-blocked). No TPK or Actions work was started.
- [~] 15 Add-on source order `addonOrder` — implemented as new
  `src/ordemaddons.c`/`.h` (whole module under `NV_TPK_NUVIO_HOME`) with
  `TELA_ORDEMADDONS` in `src/app.h`; `src/app.c` opens it from the plugin
  screen's new "Add-on order" row, takes over evento/atualizar/desenhar,
  routes Back back to `TELA_ADDONS`, and covers the screen in the four
  overlay guards. Official English fallback copy (addonOrderScreen.js:113-118,
  :132), the model from the native add-on list (enabled add-ons only, the
  getInstalledAddons default), the TvReorderList session (Enter starts,
  Enter saves, Up/Down move with the focus following, Left/Right nothing in
  session, Enter repeat guard), singleton focus, and the exact Back cancel
  (inverse adjacent swaps back to the origin position). Persistence maps to
  the native add-on order store: `fontefalha_addon_mover` per step (the same
  store the Ajustes "Ordem dos add-ons" sheet edits via faMover) with
  `sync_proteger_ajustes_locais`, so the order survives remounts and feeds
  the source policy and stream tie-break. The plugin shell now renders 4
  Advanced rows (manage, reorder, add-on order, refresh; Collections remains
  step 23) and 2 Essential rows. Checks: `tests/ordemaddons_nuvio.sh` passes
  both modes (copy, model, disabled excluded, focus clamp, session
  confirm/persist, exact cancel, focus/order across remount, Essential
  opens, empty list), `tests/addons_manager_nuvio.sh`,
  `tests/catalogos_nuvio.sh`, `tests/app_experience_nuvio.sh`,
  `tests/clone01_nuvio.sh` pass both modes, `tests/perfilsel.sh` passes,
  gcc syntax clean off/on for the changed C files, `git diff --check` clean,
  Legacy preprocessing byte-identical for the five touched tracked files
  (same-path check for the test file; the raw diff was only the assert
  `__FILE__` artifact), and the new module preprocesses empty without the
  flag. Recorded gaps: the add-on list order used for query fan-out is
  account-driven with no native local writer (the screen edits the local
  fontefalha order, which is the native priority store); addonRepository
  canEdit has no native equivalent (each profile has its own list and
  config, the screen is always editable); the card version line ("v1.2.3")
  has no native field, so the card shows the name only (the official omits
  the line when version is empty); isSavingOrder is N/A because the native
  save is synchronous per step; Back uses the flat hand-off
  (TELA_ORDEMADDONS -> TELA_ADDONS reopen), not the official nav stack;
  rendering and remote behavior are harness-verified only (TV-blocked). No
  TPK or Actions work was started.
- **16 Classic and Grid Home** `home`
  - [~] 16.1 Classic layout — the persisted Classic choice and the shared official Continue Watching card and hero copy pass the host checks in both modes. The [matched Classic capture](build/parity-review/2026-12-10/classic-continue/classic-final-side.png) still differs in banner height, crop and catalog typography. Verify navigation, persistence and held remote input on TV.
  - [~] 16.2 Grid layout — the adaptive grid, visible-row focus and Continue Watching are implemented. In the [matched Grid capture](build/parity-review/2026-12-10/classic-continue/grid-after-side.png), the progress fill aligns with the browser. Artwork, type, borders and spacing still differ. Verify on-TV navigation and timing.

## Group 3 — Browsing, saved titles and collections (in progress)

- [~] 17 Search `search` — Forge compared the [first native empty state](build/parity-review/2026-12-03-strict/17-native-empty-search.png) with the [official frame](build/parity-review/2026-12-02/official/17-search.png). The [reviewed native preview](build/parity-review/2026-12-03-strict/17-native-search-compass.png) now uses the compass artwork from the official app's bundled icon. The desktop route exercised Search to Discover and Back to the original Home poster. Fine typography, the exact magnifying-glass treatment, populated results, typing and keyboard behavior still need review. Linux capture update 2026-12-10: `tests/busca_shot.sh` ported to the Linux offscreen pattern (`colecoesui_shot.sh`/`retry_shot.sh`: pkg-config SDL, `-lGLESv2`, `SDL_VIDEODRIVER=offscreen`, ES context under `NV_LINUX_DESKTOP` because desktop 2.1 segfaults llvmpipe, BMP->PNG via ffmpeg, shot exit status preserved past conversion) and the Cyrillic scene gained the flag-on grade-opening RETURN; both modes now run to EXIT=0 on this host with all 24 scenes. Flag-on empty state vs official `17-search.png` (`build/parity-review/2026-12-10/search-linux/comparison-busca-vazio.png`): field x182 y22 1676x110 vs official x180 y20 1679x114 (114 includes the focused shadow ring; CSS height is 110, already matched), magnifier bbox identical (native x902-1001 y237-337 vs official x901-1000 y237-335) with +23% ink (heavier native glyph stroke), title width 404 vs 392, subtitle width 267 vs 281 — geometry matches the CSS tokens, residuals are substitute-font stroke/metrics. Populated-results official frame still missing.
- [~] 18 Discover `discover` — the desktop preview reached Discover from Search, then Back restored Search and the original Home poster. An initial fixture timed out at shutdown. The longer rerun through Details and sample playback and the targeted route test both exited successfully. Comparing the [first preview](build/parity-review/2026-12-03-strict/18-native-discover-before-fix.png) and the [official reference](build/parity-review/2026-12-02/official/18-discover-loading.png) exposed a blue background, distorted focus ring, overlapping header and sidebar occlusion. Forge confirmed all four were corrected in the [reviewed preview](build/parity-review/2026-12-03-strict/18-native-discover-empty-reviewed.png), which used a catalog fixture without add-ons. Populated, error and loading layouts, provider-specific genre lists and the Samsung TV remote still need checks. Linux update 2026-12-10: `tests/explorar_shot.sh` ported to the Linux offscreen pattern (both modes EXIT=0; climates scenes 1-6 populated from the synthetic catalog) and gained Discover-mode scenes 7-8 flag-on (EXIT=0): 7 = loading with a mute-host seed (spinner + "Carregando…" centered under the filters, `desc_vertudo_carregando()` asserted; `build/parity-review/2026-12-10/explorar-linux4/exp-7-discover-carregando.png`), 8 = settled empty/error with an invalid-host seed (filters show Tipo/Catálogo/Gênero = Filme/Movies/Padrão, body "Nada por aqui", n=0 asserted). Side-by-side vs the official loading frame: `comparisons/discover-loading-vs-official.png` (official frame has items already loaded with placeholder posters; native loading markup matches the official spinner+label structure). Residuals: a populated-items Discover capture still needs a local catalog server/fixture (the offline seed cannot fill the vertudo buffer); the picker chevron is the letter "v" (no down-chevron asset in the bundle); PT loading copy unverified against the `discover_loading` string key. The [matched Genre picker](build/parity-review/2026-12-10/discover-genres/discover-side.png) uses the catalog’s declared options and confirms a real filtered fixture response.
- [~] 19 Catalog see-all `catalogSeeAll` — the 1080p grid preserves the catalog title and supports the optional add-on subtitle, even for a catalog assigned to a folder. Vertical navigation remembers the destination row’s last column and starts an unseen row at its first card. The revised [loading comparison](build/parity-review/2026-12-03-strict/19-see-all-loading-comparison.png) and [populated frame with poster labels](build/parity-review/2026-12-03-strict/19-native-see-all-labels.png) cover the copy, card title and year, and focus outline. Host tests verify paging and closing the overlay with Back. Returning focus to the originating Home card, comparing populated grids with the same data and verifying live paging on Samsung TV remain open.
- [~] 20 Actor/person details `castDetail` — the desktop route shows profile metadata, an expandable biography, valid dates with age, an initial when a portrait is missing, and a filterable portrait or landscape filmography. The [appearance comparison](build/parity-review/2026-12-03-strict/20-actor-date-comparison.png) uses different content and base colors. Filmography typography, date copy for other languages, loading, retry, matched live content and Samsung TV behavior remain open. Typography update 2026-12-10 (flag-gated, step 20): filmography card title now TXT_V3_LN 32/Medium at width cardW-8 (was TXT_DET_META2 23R full width; official components-51.css:547-557 is 32/48 500 with 16px top / 4px side padding); filmography section title now TXT_G40B 40/Bold (new parity-only style; official :433-438 is 40/56 600, light-on-dark -> Bold per the text.c 600 rule); error title now TXT_LOGIN_CARD 40/Medium (official :646-652 is 40/56 500; was TXT_HEADLINE 38/Medium). `tests/detail_nuvio.sh` asserts the three tokens (new "20 person typography tokens" line ok flag-on; the suite still stops at the pre-existing section-21 entity assert, reproduced on the clean tree). Error-state visual gate: `tests/retry_shot.sh` flag-on 1920x1080 capture vs the official retry fixture (`build/parity-review/2026-12-10/person/comparison-pessoa-erro.png`, native left / official right) — title/message/pill tops align (430/431, 499/499, 576/576) and pill height matches (88/88, fill #e0e0e0 = official default --secondary-variant); residuals: glyph widths run narrow with the native substitute font (title 407x37 vs official 457x40), and the Retry label is unscaled 28/Medium (63x27, ink 420) vs official focused text scaled 1.1 at 600 (90x28, ink 899) — no native text-scale draw yet. Bio hint update 2026-12-10 (flag-gated, step 20): the expanded biography now draws the official hint (castDetailScreenMethods-01:352, key `hero_synopsis_dismiss_hint`; components-51.css:419-425 is 24/32, margin-top 16 under the flex bio-wrap, --text-tertiary #808080) — `NV_NUVIO_PESSOA_BIO_DICA` = TXT_V2_24 (24/400) at the hero bottom (16px bottom padding, :300), clip shortened by the 16+32 hint strip, Back already closed the expanded state first. New i18n key "Volte para fechar." in all idioma_*.h (official strings.xml wording; sr has no official value and falls back empty). Checks: syntax off/on EXIT=0, `git diff --check` EXIT=0, `tests/detail_nuvio.sh` new token line ok flag-on (suite still stops at the pre-existing section-21 entity assert; flag-off passes), `tests/pessoa_corrida.sh` PASS both modes, `tests/idioma_decimal.sh` PASS (`ajustes_idioma_disco.sh` is macOS-only and fails on this Linux host at `-framework`, pre-existing). Visual: `tests/retry_shot.sh` gains the `pessoa-bio-expandida` scene (fixture key file + stubbed long biography; pessoa.c is compiled with the network stub, so no real TMDB call) — native 1920x1080 capture `build/parity-review/2026-12-10/person-bio/pessoa-bio-expandida.png` measured: hint ink x466-663, glyphs y1038-1055 inside the 1032-1064 line box, darkest core pixels exactly (128,128,128), 1016-1032 gap and 1064-1080 bottom-pad bands clean. No official expanded-biography frame exists yet, so there is no official side-by-side for this state. Count-badge update 2026-12-10 (flag-gated, step 20): the filmography count now draws in the official token (components-51.css:441-451 is 24/32 500, --text-tertiary, on #2d2d2d with 4px/16px padding and 8px radius; the native box geometry already matched) — new parity-only style TXT_G24M (24/Medium) via `NV_NUVIO_PESSOA_CONTAGEM`, ink corrected from (190,195,205) to tertiary (128,128,128). `tests/detail_nuvio.sh` token line ok flag-on (same pre-existing section-21 stop); syntax off/on EXIT=0. The retry-shot bio scene now also saves the collapsed frame (`pessoa-filmo.png`): badge measured x349-394, exact fill y593-630 (nominal 592-632 h40, rounded corners), digit core (128,128,128) at x366-375. Letter-spacing 1px has no native text-draw equivalent yet (recorded gap). Born/age copy update 2026-12-10 (flag-gated): the fact line now uses the official `cast_detail_born`/`cast_detail_age` wording in every language (PT-BR "Nascimento:"/"%d anos", EN "Born:"/"age %d"; sr falls back empty, no official value) via new i18n keys `Nascimento` and `%d anos`; the date itself already went through `idioma_data_curta` (Intl d-MMM-y equivalent). Still open: official side-by-sides for the populated filmography and expanded-bio states, badge letter-spacing, matched live content and Samsung TV behavior.
- [x] 21 TMDB entity browse `tmdbEntityBrowse` — Wave 1 integrated to main 2026-12-09 (parity/local base); host suites pass on main, TV/live checks still pending.
- [~] 22 Library `library` — Saved has the two filter rows and genre, year and watched controls. Up/Down selects an option, OK applies it and Back cancels. The flag-on Servers tab lists Jellyfin, Emby and Plex libraries from their active provider inventory, including empty libraries even when the Home catalog has no rows. Local test-server navigation checked the configured server names, a 48-to-60 title page transition, an empty library and switching to Emby. Provider integration and Library filter suites pass in both feature modes. In the same-fixture 1080p pairs in `build/library-22/`, 98.803% of empty-screen pixels and 98.552% of populated-screen pixels matched RGB exactly (24,817 and 30,019 differences). The browser reference used its fallback font. The flag-on title and tab text now use the reference sizes and tab weight. Cloud playback and its tab, per-library selection, remaining text and edge differences, and live Samsung TV checks remain open.
- [~] 23 Collections `collections` — New, reorder (save and cancel), edit, and delete confirmation are integrated. A 1080p comparison using the same five collections and initial New focus matched 97.0495% of RGB pixels before aligning the headline and the rendered English folder subtitle. The changes raised the exact match to 97.1611% ([same-data comparison](build/collections-23/collections-comparison.png)). The native and official button outlines began at x1512 and x1511 respectively. The production data and TV remote checks remain open.
- [~] 24 Collection folder `folderDetail` — the Collections route uses the saved Tabbed Grid, Rows or Follow Layout mode. When the editor has no saved local view preference, Modern Home continues to open Follow Layout. An explicit local mode takes precedence. Independent source loads and D-pad focus run through the existing native folder entry point. The [Follow Layout](build/parity-review/2026-12-10/folder-modes/final-follow-side.png) and [Rows](build/parity-review/2026-12-10/folder-modes/final-rows-side.png) measurements are recorded above. The official All tab, in-row pagination, hold behavior, live catalogs and Samsung TV checks remain open.
- [~] 25 Collection and folder editor `collectionEditor` — local collection and folder drafts cover editing, validation, reorder, unsaved changes, artwork fields and source pickers. The matched 1080p Collection editor reference is in `build/collections-23/editor-comparison.png`. The folder editor first row was 56px below the matched reference; the layout now starts at y152 and uses an 85px GIF toggle. The [same-data folder editor frame](build/collections-23/folder-editor-comparison.png) improved from 72.0906% to 95.9739% exact RGB. The main editor comparison is 89.6780% exact RGB. Live TMDB/Trakt search and metadata, the official All tab, emoji rendering, collection account writes, and Samsung remote verification remain open.

## Group 4 — Preferences, integrations and release screens (Settings started)

- [~] 26 Settings `settings` (all 14 sections) — the local integration includes the Settings header, conditional navigation, Back to the app sidebar, a theme carousel, and persistent Font and Language edits. The Layout editor now reads and changes the active profile's Modern, Grid or Classic choice. Selecting Grid from a profile previously set to Classic changed the effective Home renderer and survived a reload with Essential mode and add-on setup status preserved. Forge compared the [native Appearance](build/parity-review/2026-12-03-strict/26-native-settings-appearance-final.png) and [scrolled Font and Language](build/parity-review/2026-12-03-strict/26-native-settings-font-language.png) with the [official Appearance](build/parity-review/2026-12-02/official/26-settings-appearance.png). The right pane now clips scrolled content to its bounds. AMOLED Mode and Pure Black Surfaces landed with Wave 1 integrated to main 2026-12-09 (`ajustes.c` `AJ_AMOLED_MODE`/`AJ_AMOLED_SURFACES`, accent rail ring and theme check ink with them); editable Custom color, appearance typography and the other section bodies remain open. The Watch Party screen is implemented in native `festa.c` (row 30); its live two-session check remains. Samsung TV behavior is unverified.
- [~] 27 Media Servers panel within Settings — add/manage flow, confirmed removal, per-server Enabled toggle and connected-row geometry are integrated and host-tested in both modes; Use addon metadata, Import watch progress, Libraries selector, multiple servers per provider, live-server and Samsung TV checks remain open.
- [~] 28 Tracking and Trakt `trakt` — the Settings action opens the full-screen Tracking page. Trakt and Simkl use the native account actions with confirmation. The Library and Watch Progress selectors use the native preferences. MDBList sign-in, the expanded provider details, Ratings and More Like This controls and Samsung TV behavior remain open.
- [x] 29 Plugins `plugins` — implemented 2026-12-09 without CodeBuddy (pluginsrota.c/.h over plugins.c): official screen (runtime card, add-repo, global + group-by-repository toggles persisted in plugins.c, repository cards with enable-all/refresh/remove-confirm, provider rows with toggle and diagnostics, status overlay TTL, focus starting on Add), Settings Content & Discovery Plugins row, Addons row icons/tails + PT copy. `tests/pluginsrota_nuvio.sh`, `tests/addons_manager_nuvio.sh`, `tests/settings_shell_nuvio.sh` PASS both modes. Remaining recorded gaps: per-provider Test (no per-scraper backend), group-by applied in Streams grouping, plugin runtime execution on TV.
- [~] 30 Watch Party `watchParty` — partial 2026-12-09 without CodeBuddy (festa.c/.h): code model (6 chars, unambiguous alphabet), RPCs (enabled/preview/join/create/heartbeat/leave/end/host-only/remove) with identity params and snapshot/preview decode, join screen (keypad, slots, auto-preview, blocked sign-in/unavailable states), joined moment, overview (members, host-only, leave/end/remove confirms, heartbeat refresh), Watch action hands the media id to app_abrir_titulo; Settings rail entry enabled. `tests/festa_nuvio.sh` PASS both modes. Update 2026-12-09 passes 4–5 (commits `39e2106`, `c773a79`; `festa.c` realtime section, `player.c` publish/apply): Phoenix realtime channel over the existing websocket (join with user token, presence track/state/diff, broadcast state/status/control/media/member events, heartbeat + reconnect), presence statuses in the overview (offline/watching/loading/buffering/choosing/elsewhere/behind mm:ss), playback accept gates + correction ported, player publishes local pause/seek/buffer/speed changes and applies remote pause/seek, applied rate nudge (remote × 0.95/1.05 snapped to the 0.25-step list), coordinator wait-for-members (500 ms tick, official election/grace/15 s), shared-stream broadcast (host toggle, shareable-URL gate, stream sheet injection deduped per list). Still open: create-from-player entry, stream headers not carried over the broadcast, live two-session and TV checks (wire path proven by stubbed-frame unit tests and captures only).
- [~] 31 Ambient Mode display — Settings section implemented 2026-12-09 (ambientcfg.c official store: enabled default on, timeout [1,2,5,10,15,30] default 5, up to 3 catalogs; clone02 Ambient rows + timeout/catalog dialogs; idle choices 15/30 min added under the flag in esmaecer.c; slide timer 13.25s under the flag; catalog selection feeds descanso_ambiente_selecionar_origens). `tests/ambientcfg_nuvio.sh` + `tests/descanso_ambiente.sh` PASS. Slide copy fixed to the official form 2026-12-09 pass 2 (commit `6d5bf70`, `descanso.c` genres line): centered logo-or-title + genres only, no catalog label, meta line, synopsis or OK hint. Motion presets ported 2026-12-09 pass 6 (`descanso.c` pure `descanso_ambient_*`, values from `ambientMode.js:11-19`/`components-61.css:73-80` via the tizen6-home salvage review): official 7-motion table, 12950 ms linear transform, cubic-bezier ease, draw-without-repeat selection; applied flag-only in `desenharVitrine` (art box expanded by scale/translate, `GFX_SNAP`, coverage asserted for all 7 motions in `tests/descanso_ambiente_estado.c`), Legacy draw unchanged (static art, owner request 05/10). Flag-on capture proof: same-slide mid/end frames differ only in the uncovered art (mean abs 10.13 center, 1.0 under the copy veil). Still open: preload policy (A10), idle/wake on TV.
- [~] 32 Supporters & Contributors `supportersContributors` — reachable from About; tab labels and error titles now official PT-BR via i18n (2026-12-09). Still open: membership states/QR flip, loading/empty/list/card/dialog states, live data sources (no native API client), Retry and Samsung TV behavior.
- [x] 33 Licenses & Attributions `licensesAttributions` — completed 2026-12-09: official PT-BR section groups and bodies via i18n, Playback section added (hls.js/dash.js/JSZip/libbitsub), row heights measured from wrapped text with the 3-line clamp removed; native Tizen notices kept after the official sections as a recorded deviation (R7). `tests/settings_release_screens_nuvio.sh` PASS both modes. Samsung TV link handling and final typography check pending.
- [x] 34 Debug console and About update flow — completed 2026-12-09: About copy official PT-BR via i18n, version short-format (x.y.0 drops .0), update-check state machine (checking -> latest with a compiled release page, or the official failure state without one). `tests/settings_release_screens_nuvio.sh` PASS both modes. Live update API/prompt, boot timing, Tizen subtitle capture and on-TV behavior remain open.

### What still needs a device or a configured service

| Area | Evidence required to close it |
| --- | --- |
| Cold launch, resume, remote repeat and playback (01–06, 16–22) | Run the same title and settings on a Tizen 6 Samsung TV. Desktop captures do not exercise the TV remote, hardware decoder, subtitle renderer, or resume after backgrounding. |
| Sign-in, profiles and sync (07–15, 22–25) | Run the package with a disposable signed-in profile so expired codes, rejected edits, and successful sync can be tested without changing saved account data. |
| Media Servers, tracking and Watch Party (27–30) | Use a test Jellyfin or Emby instance, a connected test tracking account and two authorized Watch Party sessions. Watch Party still needs a native service. Plug-in runtime availability depends on the target TV package. |
| Ambient, community and About (31–34) | Check idle/wake on a TV, configure the membership and community endpoints for populated and retry states, and supply a native release channel for the update link. |

TMDB Entity Browse, collection editing and several Settings bodies still have local implementation work. New screenshots need the same data, focus and animation state as the official comparison before they can establish exact visual matching. Only the user's GitHub Actions build is eligible for the package verification, and packaging is paused.

## Dialogs, overlays and states (signed off with the owning step)

- [ ] Shared TV UI: focus, spinner, offline/retry, empty/error, toasts, confirmations — pass 1 measured 2026-12-09 (see review/shared-checks-2026-12-09/REPORT.md): spinner geometry match (radius band 26–36px, 96px box); player error title/details type fixed to official 42px/16px tokens (band 15px→30px vs official 31px, commit c29ee6a on parity/local, clone .tpk run 48274832828 success + 48285589366 with fixes); focus ring suite-verified. Still open: flag-on captures for empty state and confirmations, generic toast official frame, per-screen retry frames.
- [ ] Home/browsing: poster long-press, list actions, See All, filters, trailer states — pass 2 note 2026-12-09: flag-on home-layout captures exist (native/home-flagon/); hold menus, Discover filters/picker and See All still need flag-on shots (ctxlista/vertudo ports); remote list-picker unimplemented in flag menu. See review/shared-checks-2026-12-09/REPORT.md pass 2.
- [ ] Details: series vs movie actions, hold menu, watched/save/list, ratings, comments — pass 2 note 2026-12-09: detalhe_glass_shot ported Linux ES2 flag-on (filme/serie topo, notas, comentarios, episodios, temporadas captured); movie hero verified vs 03-movie-play.png incl. resume pill+line. Pass 8 note 2026-12-09: series hero flag draw landed — `nuvioHero()`/`nuvioSeries()` in `src/detail.c` route series through the same `desenhaHeroNuvio` shell as movies (official `renderHeroSection` is shared, `metaDetailsScreenMethods-07:217-267`), with the series-only differences ported: play label from `getSeriesHeroPlayLabel` (:111-128) via pure `nuvioRotuloSerie()` (Resume S#E# on resume progress, Next S#E# on next unwatched, else Play; PT keeps the Legacy T#E# form), no watched circle (`showWatchedButton=false`, :108; series action map is primary/[Play from Beginning]/library/[trailer]/[...]), and the resume line now carries `Episode S#E# - <title>` (`renderResumeIndicator` :279-304). `tests/detail_nuvio.sh` asserts labels + action map flag-on (flag-off PASS; the pre-existing section-21 entity assert fails on clean `a675e61` too, unrelated); flag-on capture `native/detail-flagon-pass8/serie-topo.png` shows Resume S1E3 + Play from Beginning + library/trailer/... circles and the SxEy resume line, movie capture unchanged. Legacy series hero untouched (all new paths inside `NV_TPK_NUVIO_HOME`). Still open: hero ratings-row position (official external-ratings row above synopsis, `renderHeroSection` :261; native rows sit in the meta line below it), credit line (Creator/Writer for series, slot currently 0), shuffle-episode hero button (no native setting), all hold menus, star rating (no tracking provider backend).
- [ ] Sources: loading/missing, filters, badges, auto-pick countdown, resume/restart — pass 2 note 2026-12-09: flag-on captures for lista/botoes/abas/vazio/erro/buscando; tab labels no longer truncated (full names, scroll window); loading skeleton cards implemented (components-51.css bars); empty + failed-request panels verified. Still open: auto-pick countdown overlay, sheet resume pill, chip loading spinner, skeleton row on partial load. Commit d6cf8e3.
- [ ] Player: loading, seek, subtitle style/timing, chapters, intro, parental guide — pass 2 note 2026-12-09: captures for seek/subtitle tracks+delay slider/style grid+preview/skip intro/parental guide; skip-intro pill fixed to official metrics (dark 88px r24, bottom 60/300, 4px countdown bar, commit b3a5f80). Chapters panel implemented 2026-12-09 pass 7 (flag-only): current chapter list via new `capmkv_lista_atual()` accessor (MKV chapters + demuxer-delivered chapters through `capmkv_aplicar`), pure helpers mirroring `playerScreenMethods-76` (normalize sort/dedupe/2-or-nothing, current index, `m:ss`/`h:mm:ss` time, next/prev chapter jump with the 3 s rule), right-side panel at the official width (`min(54.17vw,1040px)`, items per components-35: number/play marker, title with progress bar on the current chapter, right-aligned time), Chapters button after Audio shown only with 2+ chapters outside live, focus opens on the current chapter, OK seeks and closes, Back closes and restores button focus; `tests/player_nuvio.sh` PASS both modes (normalize/index/time/jump + open/focus/Back/seek), flag-on capture `native/player-flagon/capitulos-solido.png` verified (current row marker + progress, focused ring, fallback "Capítulo N"). Still open in this row: chapter marks on the seek bar and current-chapter title above the bar, media-key chapter skip wiring, parental presentation (island card vs official overlay row 36px), seek preview is native Seekr vs official text pill.
- [ ] Account/setup: QR and email errors, server/profile confirmations, sync status — pass 2 note 2026-12-09: profile picker + PIN captures flag-on (perfilsel harness ported; PIN delete glyph fixed to backspace icon, commit 9308a71); reduced-motion snap asserts scoped to legacy in harness. Still open: QR/email/server/sync visual shots (draws+logic exist), sync overview card missing. Pass 3 note 2026-12-09 (commit 8fed9ae): new tests/login_shot flag-on harness captured QR loading/active/expired/error, email error, server list/input-error/review/official and sync-code screen (native/login-flagon/); QR active/expired measured vs official-active/expired (mean abs 5.7/5.6, diff is QR content+timer; side-by-sides in diff/). Fixes: server review dialog height (second warning clipped behind buttons), expired QR countdown now 00:00, EN line for manual-code copy. Sync overview implemented as settings row AJ_SYNC_OVERVIEW fed by sync_visao() last-cycle counts (addons/plugins/biblioteca/progresso/assistidos, captured in ajustes-syncvisao/); still open in this row: per-profile overview rows for non-active profiles (native cycle is per active profile), clone-settings focus harness limit. Box stays unchecked.
- [ ] Watch Party and Ambient: code rejected, lobby, disconnect, wake, screensaver — pass 2 note 2026-12-09: ambient slide fixed to official copy (centered logo-or-title + genres only, components-61.css, commit 6d5bf70) and captured; wake key-up logic PASS. Still open: Watch Party visual shots (join/lobby/code-rejected draws exist, no harness), disconnect/reconnect state unimplemented. Pass 3 note 2026-12-09 (commit 8fed9ae): festa captures via login_shot harness (join+preview, code-rejected, overview, disconnected in native/login-flagon/); disconnect state implemented — failed heartbeat in session shows official 'Reconnecting…' label with pulsing dot + offline suffix on other members, cleared on next good heartbeat (tests/festa_nuvio asserts both transitions); join button label fixed ('Entrar na sessão' → Join). Still open: realtime presence/playback sync between TVs (no channel in native), member presence statuses beyond offline. Box stays unchecked. Pass 4 note 2026-12-09 (commit 39e2106): realtime implemented — Phoenix channel over the existing dws websocket (join with user token, presence track/state/diff, broadcast state/status/control/media/member events, heartbeat+reconnect), presence statuses in the overview (offline/watching/buffering/loading/choosing/elsewhere/behind mm:ss, captured festa-presencas.png), playback accept gates + PartySync correction ported, player publishes local pause/seek/buffer changes (watch_party_update persist) and applies remote pause/seek. Pass 5 note 2026-12-09 (commit c773a79): the three deferred ports landed — applied rate nudge (player velocidade at remote×0.95/1.05, seek/in-sync restore remote rate), coordinator wait-for-members (500 ms tick, official election/grace/15s/ignored set, unit-tested pause+resume), shared-stream broadcast (host toggle in overview captured festa-host.png, shareable-URL gate, members store host link, stream sheet injects "Compartilhada por <host>" deduped per list; stream headers not carried). Live two-TV check still pending (no credentials/second client on this host) — unit tests use stubbed websocket frames. Pass 6 note 2026-12-09 (Ambient half): official motion presets landed — pure `descanso_ambient_*` in `src/descanso.c` (7-motion table, 12950 ms linear transform, ease, no-repeat draw), wired into the flag-on slide (advance on entry and on slide change, expanded art box, `GFX_SNAP`); Legacy stays static. Suites `descanso_ambiente` PASS (flag-on; flag-off/on syntax of `descanso.c` OK), mid/end capture diff isolates the moving art (center 10.13 vs copy band 1.0). Still open in this row: live two-TV check, ambient preload policy and TV idle/wake. Box stays unchecked.

## Live-data build checkpoint — 2026-12-01

- Checklist: 83 rows — 29 verified `[x]`, 22 partial `[~]`, 2 TV-blocked `[!]`,
  30 not started `[ ]`. That is 35% fully verified; 54 rows still need work or
  sign-off. Rough estimate for the full remaining clone: 4–8 focused engineering
  weeks for one developer, plus the user's on-TV remote checklist. Screen sizes
  vary, so this is an order-of-magnitude estimate.
- This host's protected `local.properties` has the three core backend fields;
  `tools/env.sh --require-core` passes. The backend's `/.well-known/nuvio`
  discovery response matches the configured backend URL and publishable key.
- The private repo has a separate live-data Actions workflow at
  `.github/workflows/build-live-clone-tpk.yml`. It receives only the public
  backend URL/key and TV-login base through repository Actions secrets; it does
  not embed the account password or a session token. The runner creates a
  mode-0600 `local.properties`, removes it after the build, and uploads only
  the `.tpk`.
- Actions run 46493196912: https://github.com/Yatin-Code/nuvio-native-tizen/actions/runs/46493196912
  It was cancelled after the ARM build step stayed in progress beyond the
  workflow's 240-minute timeout; no artifact was uploaded.
- Replacement Actions run 46519411071 was cancelled during the ARM build with
  no artifact. A second replacement run 46522384500 was also cancelled after
  the user paused TPK work; neither produced an artifact.
- Live check 2026-12-01: required secret names and clone-input checks passed.
  Forge kept the caches, reviewed and pushed 05.5 as commit `45a51ea`, then
  reviewed 07.1 and pushed commit `a14dd21`. The user explicitly paused TPK
  builds; no new run will be dispatched until every parity row is complete.
- Official Nuvio 1.4.9 Tizen WGT downloaded to
  `build/official-capture/r13/NuvioTV-Tizen-1.4.9.wgt`; ZIP integrity and
  GitHub release SHA-256 verified (`d6217fd109d6636148bc50e3b4d7d1e8400030b16543c93e2a009647c2220aea`).
- This server has no Tizen runtime, `sdb`, or `/dev/kvm`; it cannot launch the
  TPK or WGT for a genuine side-by-side run. Existing r12 native captures are
  sample-state captures, not proof for the new live-configured TPK. Actual
  runtime parity and remote navigation remain unverified here.
- Offline visual comparison: `build/clone-capture/r13/sidebar/official-tv-photo-08-vs-native-r12.png`
  places the user's TV photo 08 beside the r12 native capture. The four sidebar
  labels/order and general layout are on track. Visible gaps: the native profile
  is `?` instead of the avatar/name; its sidebar is nearly black and square
  instead of the official blue-gray rounded panel; the official shows Home as
  active with Search focused, while the native frame shows Home filled with
  Library outlined. Poster/hero content differs because the native frame uses
  sample data. This is a directional comparison only: the TV photo is angled,
  the captures are not pixel-normalized, and r12 predates the live TPK build.
  It does not prove the package now compiling or runtime parity.
- Latest Actions check on 2026-12-01: runs `46522384500`, `46519411071` and
  `46493196912` are cancelled with no artifact. TPK dispatch and monitoring are
  paused by the user; the hourly parity routine continues checkpoint assignment
  and will wait until all rows are complete before the final build.

## Screenshot evidence index (paths are relative to this project)

Every visual claim below points at a file on disk. `build/` is git-ignored, so these
are kept locally, not in commits.

### Official 1.4.9 reference

| File | Shows |
| --- | --- |
| `build/home-comparison/official-nuvio.png` | Official Home, 1920x1080: 144px rail, four icons, hero, poster rows |
| `build/detail-comparison/reference/official-1.4.9-play.png` | Official movie detail, Play state, top of page |
| `build/detail-comparison/reference/official-1.4.9-resume.png` | Official movie detail, Resume state, top of page |
| `build/detail-comparison/r4/official-play.png` | Official detail action row, Play |
| `build/detail-comparison/r4/official-resume.png` | Official detail action row, Resume |
| `build/source-comparison/r6/final/official-source-picker-1.4.9.png` | Official source sheet, four provider pills |
| `build/source-comparison/r7/official-source-picker-1.4.9.png` | Official source sheet, r7 comparison copy |

### Official TV photos supplied by the user (2026-11-30)

Nine photos of the official 1.4.9 app on the user's TV. Copied from the transfer
folder into `references/official-tv-photos/`; these are the highest-authority
references in the project — a real TV, real remote focus. Photos are angled and
low-dynamic-range, so use them for layout, copy, focus and navigation, not for
pixel colour sampling.

| File | Shows | Used for |
| --- | --- | --- |
| `references/official-tv-photos/01-profile-yatin-teal.jpg` | Who's watching, teal background; Yatin PRIMARY focused, mummy, Add Profile, "Hold to manage profile" | Step 09 profile chooser, focus ring, hold hint |
| `references/official-tv-photos/02-profile-mummy-pink.jpg` | Same screen, pink theme, mummy focused, Yatin with small care badge | Step 09 theme-dependent background, focus movement |
| `references/official-tv-photos/03-home-continue-watching.jpg` | Home hero "The Body" S1E1, 30M LEFT; Continue Watching card, Trending - Series row, small home button top-left | Steps 01/02 hero + Continue Watching + row rhythm |
| `references/official-tv-photos/04-detail-resume-one-piece.jpg` | Detail: Resume S23E25 / Play from Beginning / + / play buttons; "Resume available · 17% · Episode S23E25 · 20m left"; ratings, synopsis, TV-14 / RETURNING SERIES / 24m / JP / JA pills | Steps 03 action row, meta, pills |
| `references/official-tv-photos/05-series-season-tabs-episodes.jpg` | One Piece season tabs S1-S7, episode cards with EPISODE 1/2/3 chips, titles, synopsis, runtime, IMDb, date; focused card lifted | Steps 06.1-06.3 tabs/episode cards/focus |
| `references/official-tv-photos/06-detail-cast-network-production.jpg` | Detail lower: "Creator and Cast | Ratings | More Like This | Trailer" tabs, circular cast row with role names, Network and Production logo cards | Steps 03.5/06.4 cast row and tabs |
| `references/official-tv-photos/07-person-samara-weaving.jpg` | Person page: portrait, name, Acting / date / birthplace pills, bio, Popular row, Latest row | Person/credits detail screens |
| `references/official-tv-photos/08-sidebar-home-search-library-settings.jpg` | Expanded sidebar: Yatin header, Home / Search / Library / Settings, Search focused with double ring; page visible behind | Remote navigation, sidebar focus and overlay |
| `references/official-tv-photos/09-settings-watch-party.jpg` | Settings: Account / Profiles / Watch party / Appearance / Ambient Mode / Layout / Content & Disco...; "Watch party" focused; "Join a watch party" card, 6-character code hint | Steps 12+ settings, watch party, remote navigation |

### Native captures by round

| Round | Files | Covers |
| --- | --- | --- |
| r3 | `build/home-comparison/r3/final/{modern-home,sidebar-focus,nuvio-home-comparison-r3}.png`; `build/detail-comparison/r3/{modern-home,movie-details,sidebar-focus}.png` | First Home + detail layout |
| r4 | `build/detail-comparison/r4/{Nuvio-Home-r4,Nuvio-Movie-Details-comparison}.png`; reviewed set in `build/detail-comparison/r4/local/reviewed/{modern-home,movie-details-play,movie-details-resume,sidebar-focus}.png` | Detail action row, hero |
| r5 | `build/source-comparison/r5/{modern-home,movie-details-play,movie-details-resume,sidebar-focus,native-source-picker}.png` | First source sheet |
| r6 | `build/source-comparison/r6/final/{native-source-picker-r6,source-comparison-r6}.png`; `build/source-comparison/r6/{modern-home,movie-details-play,movie-details-resume,sidebar-focus}.png` | Source sheet frame/title/cards |
| r7 | `build/source-comparison/r7/{modern-home,movie-details-play,movie-details-resume,sidebar-focus,sample-final-native}.png`; composites `build/source-comparison/r7/final/{home,detail,source}-comparison-r7.png` | 04.4/04.5 evidence, 02.9 social row, 03.2 Director line |
| r8 | none | GL capture crashed; code-only round |
| r9 | `build/source-comparison/r9/{modern-home,movie-details-play,movie-details-resume,sidebar-focus,sample-final-native}.png`; composites `build/source-comparison/r9/final/{home,detail,source}-comparison-r9.png` | Current: hero crop, 52px title, copy rhythm, no Director, lighter scrim |
| r10 | `build/player-comparison/r10/cinema-inicio-vidro.png` (opening scrim + identity), `build/player-comparison/r10/buffering-claro-vidro.png` (96px buffer ring), `build/player-comparison/r10/erro-vidro.png` (full-screen error + one Go Back), `build/player-comparison/r10/serie-temp.png` (80px season tabs), `build/player-comparison/r10/serie-ep.png` (episode row, idle rings), `build/player-comparison/r10/serie-ep-visto.png` (watched 48px check badges on episodes 1-2), `build/player-comparison/r10/filme-elenco.png` (06.4 cast cards). Other frames in the same folder: `cinema-{demorando,addon-ligado,crossfade,serie,buffer,sem-logo}-vidro.png`, `detalhada-vidro.png`. Harness: `build/player-comparison/r10/{player-shot.c,build-player-shot.sh,detail-shot.c,build-detail-shot.sh}` (compiled with `NV_TPK_NUVIO_HOME`; Xvfb + llvmpipe) | 05.1 player states, 06.1 season tabs / episodes |
| zooms | `build/refinement-r7/off-*.png`, `build/refinement-r7/nat-*.png` | Close-ups used for the r7 refinements |

Official 1.4.9 player/series screens CAN be rendered locally: the app's own CSS/JS
is in `refs/NuvioTVSmart/`, and a browser fixture drives it with fake state (the
same trick that produced the official source-sheet PNG). A first reference is now
captured: `build/official-capture/r11/official-player-error-1.4.9.png` (rendered by
the app's own `renderStartupErrorOverlay()`), with side-by-side
`build/official-capture/r11/player-error-comparison-r11.png`. Fixture and local
server: `build/official-capture/r11/{player-error.html,player-error.js,serve.py}`.
Remaining player/series states still have no official image; they are checked
against CSS metrics plus native r10 captures until more fixtures are built.

The first official comparison found a real layout difference (native Go Back
was pinned at 72% of screen height); Rivet fixed it under the flag — see 05.1.
The updated side-by-side is `build/official-capture/r11/player-error-comparison-r11-fixed.png`.

### Checkpoint-to-proof map

- 02.2/02.3/02.4/02.5/02.6/02.7/02.8/02.9 — `build/source-comparison/r9/final/home-comparison-r9.png` (current), `build/source-comparison/r7/final/home-comparison-r7.png` (previous), `build/home-comparison/official-nuvio.png` (official).
- 03.1/03.2/03.4 — `build/source-comparison/r9/final/detail-comparison-r9.png`, `build/detail-comparison/r4/local/reviewed/movie-details-resume.png`, `build/detail-comparison/reference/official-1.4.9-resume.png`.
- 04.1/04.2/04.3/04.4/04.5 — `build/source-comparison/r9/final/source-comparison-r9.png`, `build/source-comparison/r6/final/native-source-picker-r6.png`, `build/source-comparison/r6/final/official-source-picker-1.4.9.png`.
- 05.1 — official `build/official-capture/r11/official-player-error-1.4.9.png`
  vs updated native `build/player-comparison/r10/erro-vidro.png`, current
  composite `build/official-capture/r11/player-error-comparison-r11-fixed.png`
  (before the fix: `.../player-error-comparison-r11.png`). Native-only:
  `build/player-comparison/r10/cinema-inicio-vidro.png` (opening),
  `build/player-comparison/r10/buffering-claro-vidro.png` (96px ring).
  Official metric source: `refs/NuvioTVSmart/css/components-30.css`.
- 06.2 — `build/player-comparison/r10/serie-ep-visto.png` (filled 48px check
  badges on watched episodes 1-2), `build/player-comparison/r10/serie-ep.png`
  (unwatched dashed rings).
- 06.4 — `build/player-comparison/r10/filme-elenco.png` (300px cast cards, 200px avatars). Next Episode panel still has no capture.
- 06.1 — `build/player-comparison/r10/serie-temp.png` (Season 1/2 tabs, 80px),
  `build/player-comparison/r10/serie-ep.png` (episode cards, copy in thumb).
  Official metric source: `refs/NuvioTVSmart/css/components-53.css`.
- 05.2-05.6/06.2-06.4 — not started; no captures.

## Evidence from r7 final captures (Forge re-read 2026-11-29)

- `source-comparison-r7.png`: official tab row has 4 pills (All / AIOStreams / Torrentio / **MediaFusion**); native has 3 — 04.4 is real, not just a fixture note.
- Same capture: official page behind the sheet is visibly brighter (figure readable) than native (near black) — native scrim is now **too dark**, so 04.5 must lighten, not darken.
- `home-comparison-r7.png`: native second row is `Friends watching` social cards; official is `Sample catalog 2` posters — 02.9 confirmed.
- `detail-comparison-r7.png`: native has `Director: Sample Director` and an extra meta line; official has neither — 03.2 confirmed.

## Current queue (one checkpoint per task, one writer per file)

1. **Done 2026-11-29:** 02.9 assertions fixed; 02.2 crop flag/sign fixed; 04.5
   link failure fixed. All four host suites EXIT=0, `git diff --check` EXIT=0.
2. **Done 2026-11-30 — 03.7:** verified test-only (suite both modes EXIT=0);
   Details checkpoints 03.1-03.7 are now closed except the device-only 03.8.
3. **r9 captures taken 2026-11-30:** `build/source-comparison/r9/` with
   `final/{home,detail,source}-comparison-r9.png`. GL capture worked (r8's crash
   was transient). Visual checks: Home matches official (full hero figure, 52px
   title, copy rhythm, no social row); Detail no longer shows the Director line
   and the r9 scrim is visibly lighter than r7 (04.5 confirmed); the source
   capture fixture only defines 3 providers (All/AIOStreams/Torrentio), so the
   MediaFusion pill appears only in the 4-provider unit fixture — capture
   limitation, not a regression.
4. **Credential finding:** there is no `local.properties` on this machine and no
   sibling `NuvioWeb-0.3.38-beta`, so `tools/env.sh` emits empty backend values.
   r8's `lib/libnuvio.so` contains no live Supabase URL either (checked strings) —
   the earlier "live URL inside the .so" note was wrong. A TV sign-in cannot work
   in these test packages until the properties file is supplied at build time.
5. **Built — r9:** `build/source-comparison/r9/final/Nuvio-Home-Test-2.0.8-Tizen6-r9.tpk`
   (BUILD_EXIT=0, 39M, zip integrity OK, tizen-manifest API 6 / version 2.0.8,
   `Nenhuma fonte direta` present and `Director:` absent in `libnuvio.so`, so the
   04.6 and 03.2 code is in the package). Build log beside it. Not installed on a TV.
6. Group 2-4 (steps 07-34) remain queued except for the reviewed 07.1/07.2
   sign-in work and the step 10-13 checkpoints. The current source-only assignment
   is 16.1 (Classic Home layout; Grid follows as 16.2); no TPK Actions run is allowed before
   every parity row is verified or explicitly TV-blocked.
   Quality over speed:
   no step is marked done on inspection alone.
   Note: Rivet's Codebuddy backend intermittently returns "blocked" — retry once, then
   Forge implements the checkpoint directly rather than stalling.
7. **Done 2026-11-30 — 05.1 (opening, buffering, retry):** Rivet implemented the
   flag-only 1.4.9 overlay in `src/player.c`; Forge reviewed the diff and re-ran
   `tests/player_nuvio.sh` (both modes EXIT=0) plus the SDK syntax checks. Official
   evidence now local: `refs/NuvioTVSmart/js/ui/screens/player/playerScreenMethods-15-apply-manifest-track-selection.js`
   (loading/error markup), `playerScreenMethods-18-start-player-controller-playback.js`
   (error overlay + Go Back -> stream screen), `css/components-30.css` (metrics:
   0.28/0.58/0.92 gradient, 42px title, 24-30px subtitle, 96px ring, 0.94 error veil,
   220x56 Go Back).
8. **Done 2026-11-30 — 06.1 (season tabs, episode navigation):** Rivet found and
   fixed a real mismatch (60/26/20 -> 80/24/32) with flag-only accessors in
   `src/detail.c`; `tests/detail_nuvio.sh` EXIT=0 both modes, SDK syntax OK.
   `tests/detail_eps.sh` could not run (no `rg` on this host). Native r10 captures
   confirm the new tabs and episode row render. Official `css/components-53.css`
   at 1920 gives 80px season tabs (19px 40px padding, radius 40, 32px text) and
   640x414 episode cards with the copy overlay inside the thumb.
9. **Done 2026-11-30 — r10 captures:** `build/player-comparison/r10/` holds the
   player opening/buffer/error frames and the series season/episode frames listed
   in the screenshot index above. Harnesses were compiled with the 1.4.9 flag and
   run under Xvfb (Mesa llvmpipe); the 24-bit `glReadPixels` path produced blank
   PNGs and was switched to RGBA/32-bit. No official player/series screenshot
   exists, so these are native proofs against the CSS metrics only.
10. **Done 2026-11-30 — 05.2 and 06.2:** both assigned to Rivet in parallel
    (player.c vs detail.c, one writer each), both reviewed re-running the named
    suites and host syntax checks. 05.2 is partial: gradients aligned, the 8px
    seek track and bottom-right Paused card remain unwired with no official
    frame to copy. 06.2 is done: the watched/unwatched badge was a real mismatch
    and is fixed under the flag; r10 proofs recaptured, including
    `serie-ep-visto.png`. Next pair, assigned 2026-11-30: 05.3 (control overlay
    timeout, player.c) and 06.3 (resume target / spoiler blur / shuffle,
    detail.c) — both done and reviewed. Next pair assigned 2026-11-30:
    05.4 (audio/subtitle/speed panels, player.c) and 06.4 (credits / Next
    Episode, detail.c) — both done and reviewed; 06.4's Next Episode panel
    remains out of scope (lives in player.c/posplay.c). Open: 05.6 (needs TV).
11. **Approved 2026-11-30 — native clone scope (see scope section below):** user
    supplied nine official TV photos, saved in `references/official-tv-photos/`
    and indexed above; scope approved via "Start the clone work". CLONE-01
    (profile chooser + sidebar / remote navigation: perfilsel.c, menu.c, app.c)
    assigned to Rivet, expectsReply true; Forge reviews, captures native beside
    photos 01/02/08 and records paths here. Next tranches: remaining official
    screens and queued steps 07-34, then a fresh `.tpk` + TV checklist.
12. **Reviewed 2026-12-01 — 05.5 (in-player episode panel):** Rivet added
    `NV_TPK_NUVIO_HOME` geometry and focus-zone branches in `src/episodios.c`
    plus `tests/player_panels_nuvio.c` / `.sh`. Forge re-ran
    `tests/player_nuvio.sh` and the panel harness in both modes (EXIT=0), host
    syntax off/on (EXIT=0), and `git diff --check` (EXIT=0). Legacy source is
    unchanged outside the guarded branch. Remaining gaps are the official
    Streams subview, keyboard-only E/C shortcuts, and visual/TV proof.
13. **Reviewed 2026-12-01 — 07.1 (unified account sign-in shell):** Rivet added
    the flag-only QR/email layout and focus model in `src/login.c` and the
    load-bearing `tests/login_nuvio.c` / `.sh` harness. Forge ran the harness
    in both modes (EXIT=0), host syntax off/on (EXIT=0), and `git diff --check`
    (EXIT=0). Real `sessao_login_comecar` and `sessao_login_email` paths remain
    in use. Server settings/profile routes, Terms browser action and TV proof
    remain open.
14. **Reviewed 2026-12-01 — 07.2 (QR/email status and recovery):** Rivet added
    the flag-only status card, countdown formatting, expiry/retry state, stale
    QR hiding after expiry, retry focus shifting and email required/backend-error
    focus assertions. Forge ran `tests/login_nuvio.sh` in both modes (EXIT=0),
    `tests/menu_nuvio.sh` (EXIT=0), host syntax off/on (EXIT=0), and
    `git diff --check` (EXIT=0). The native countdown mirrors the 600-second
    session window because `sessao.c` does not expose the server `expiresAt`.
15. **Reviewed 2026-12-01 — 10.1 (profile chooser geometry and focus):** Rivet
    aligned the guarded PRIMARY badge to the official 16px `.profile-badge`
    margin and kept its Y position coupled to the focused-avatar lift in
    `src/perfilsel.c`; Legacy output remains unchanged. Evidence is
    `refs/NuvioTVSmart/css/components-03.css:7-17,40-67,176-208,251-257`,
    `refs/NuvioTVSmart/js/core/profile/profileSelectionScreenMethods-01-mount.js:272-303`,
    and TV photos 01/02. `tests/clone01_nuvio.sh` passes both modes, host gcc
    syntax for `src/perfilsel.c` passes off/on, and `git diff --check` passes.
    No native capture or TV remote check is available; profile editor/PIN work
    remains open.
16. **Assigned 2026-12-01 — 10.2 (profile editor/PIN):** Rivet reviewed
    the official editor and PIN overlay routes against `src/perfilsel.c` and
    the profile helpers. The checkpoint stayed behind `NV_TPK_NUVIO_HOME`,
    preserved Legacy output, and left build/ untouched.
17. **Reviewed 2026-12-01 — 10.2 (PIN keypad order and D-pad):** Rivet
    aligned the guarded bottom row and focus transitions to the official DOM
    order (`1-9`, delete, `0`) and `.profile-pin-key:last-child` middle-column
    placement. Forge re-ran `tests/clone01_nuvio.sh` in both modes, host gcc
    syntax off/on, `git diff --check`, and a preprocessed Legacy comparison;
    all passed. The commit is pushed to the personal repository. The native
    editor/avatar picker, confirmation flows, and official key dimensions are
    still open.
18. **Reviewed 2026-12-01 — 10.3 (PIN overlay metrics):** Rivet aligned the
    guarded keypad to the official 100x70 keys, 14px gap, 12px radius and
    36px label metrics. Forge re-ran both clone modes, host gcc syntax off/on,
    `git diff --check`, and a Legacy preprocessed comparison; all passed. The
    commit is pushed to the personal repository. PIN state copy and editor
    flows remain open.
19. **Reviewed 2026-12-01 — 10.4 (PIN copy and status states):** Rivet’s two
    task attempts stopped before execution, so Forge implemented the narrow
    guarded copy/state portion directly. The clone now uses the official
    profile-specific unlock heading, support, verifying, invalid-PIN and
    verification-failure strings; Legacy output is unchanged. Forge ran both
    clone modes, host syntax off/on, `git diff --check`, and Legacy preprocessing
    comparison; all passed. Commit pushed to the personal repository. Official
    PIN boxes, cursor/error visuals, forgot/back hints and editor flows remain.
20. **Reviewed 2026-12-01 — 10.5 (PIN hints and error state):** Rivet’s task
    stopped before execution, so Forge implemented the smallest guarded slice
    directly: official forgot/back hints and red error dots for PIN/backend
    failures. Legacy preprocessing is unchanged. Clone modes, syntax checks,
    diff check and the full clone harness pass; commit pushed to the personal
    repository. The 236px PIN boxes and active cursor remain open.
21. **Reviewed 2026-12-01 — 10.6 (PIN active cursor):** Rivet’s task stopped
    before execution, so Forge implemented the guarded 4x80px cursor geometry
    and visibility rules directly. The cursor is hidden for four digits,
    verification and errors; Legacy preprocessing is unchanged. Both clone
    modes, syntax checks, diff check and the full clone harness pass. Commit
    pushed to the personal repository. The 236px box row remains open.
22. **Reviewed 2026-12-01 — 10.7 (PIN box row and focus animation):** Rivet’s
    task stopped before execution, so Forge implemented the guarded official
    four-box row directly in `src/perfilsel.c`: 236px boxes with 28px gaps,
    2px idle / 4px active-or-error borders, filled dots, a 520ms cursor blink,
    centered 1080p stack, and the official keypad/hint spacing. Legacy remains
    byte-identical under preprocessing. `tests/clone01_nuvio.sh` passes both
    modes, host syntax off/on, `git diff --check`, and the Legacy comparison;
    commit `a9736bf` is pushed to the personal repository. No TV visual or
    remote check was possible; editor and PIN management flows remain open.
23. **Reviewed 2026-12-01 — 10.8 (profile PIN management RPCs):** Rivet’s
    task stopped before execution, so Forge implemented the narrow guarded
    backend slice directly. `perfis_definir_pin` calls `set_profile_pin` with
    optional `p_current_pin`; `perfis_remover_pin` calls `clear_profile_pin`;
    both reject non-four-digit input and update `temPin` only after a 2xx
    response. `tests/perfilsel.sh` now runs Legacy and clone processes, and
    both modes pass; host syntax off/on, `git diff --check`, and the Legacy
    preprocessed comparison pass. Commit `645770e` is pushed. The editor UI,
    confirmation/retry state, and TV proof remain open.
24. **Reviewed 2026-12-01 — 10.9 (editor overlay shell and focus order):**
    Rivet's guarded implementation was reviewed and corrected for independent
    field and Cancel text metrics. `tests/clone01_nuvio.sh` passes with the flag
    off/on; `tests/perfilsel.sh`, host syntax off/on, `git diff --check`, and
    byte-identical Legacy preprocessing pass. Commit `129963b` is pushed to
    the personal repository. The shell remains unreachable until the official
    Profile Options dialog is implemented; live catalogs, persistence, and
    TV proof remain open. No TPK or Actions work was started.
25. **Reviewed 2026-12-01 — 10.10 (Profile Options hold entry and Edit route):**
    Rivet's guarded pointer-hold dialog, Edit route, and Back focus restoration
    were reviewed. The shared pointer clock is 700ms versus the official 650ms;
    the TV remote key-hold path, title weight, focus scale, and transitions also
    remain gaps. Clone tests pass both modes; `tests/perfilsel.sh`, host syntax
    off/on, `git diff --check`, and byte-identical Legacy preprocessing pass.
    Commit `e24c145` is pushed. No TPK or Actions work was started.
26. **Reviewed 2026-12-01 — 10.11 (Profile Options long-Enter on TV remote):**
    The flag-only keyboard path uses the official 650ms threshold, preserves
    same-slot timing across firmware repeat=0 events, preserves quick Enter
    selection, and matches the Options dialog's Enter-until-keyup suppression
    on every open path. Clone tests pass both modes; `tests/perfilsel.sh`, gcc
    syntax off/on for both changed files, `git diff --check`, and byte-identical
    Legacy preprocessing pass. Commit `e0a7ab1` is pushed to the personal
    repository. The full hold-to-dialog path has no host profile fixture and
    the TV remote timing/repeat behavior remains device-only; marked `[!]`.
    No TPK or Actions work was started.
27. **Done 2026-12-01 — 10.12 (Set PIN from Profile Options):** Forge reviewed
    Rivet's guarded changes in `src/perfilsel.c` and `tests/clone01_nuvio.c`;
    both-mode clone/profile suites, syntax checks, diff check, and three Legacy
    preprocessing variants passed. The verified source is in commit `8ea5671`.
    Browser fixture captures are indexed above; they show official source UI
    with fake profile data, not native/TV output. The real profile-backed route,
    live save round trip, and TV input/visual proof remain explicitly blocked.
    No TPK build or Actions run was started.
28. **Reviewed 2026-12-01 — 10.13 (Change PIN from Profile Options):** Forge
    independently reviewed and verified the guarded Change route in
    `src/perfilsel.c` and `tests/clone01_nuvio.c`; both-mode clone/profile
    suites, gcc syntax off/on, `git diff --check`, and byte-identical Legacy
    preprocessing pass. Commit `f3c451d` is pushed. The official source-UI
    fixture and three captures are indexed above; live profile/RPC routing
    and TV visual/remote proof remain blocked. No TPK or Actions work was
    started.
29. **Reviewed 2026-12-01 — 10.14 (Remove PIN from Profile Options):** Forge
    reviewed the guarded Remove route in `src/perfilsel.c` and
    `tests/clone01_nuvio.c`; clone tests in both modes, `tests/perfilsel.sh`,
    gcc syntax off/on, `git diff --check`, and Legacy preprocessing pass.
    Commit `b87b75c` is pushed. Three official-source fixture captures are
    indexed above; the live profile/RPC path and TV visual/remote proof remain
    blocked. No TPK or Actions work was started.
30. **Reviewed 2026-12-01 — 11.1 (Experience/layout selection shell and focus):**
    Forge reviewed the four new guarded module/test files; the experience
    harness passes both modes, as do `clone01_nuvio.sh`, `perfilsel.sh`, syntax
    off/on, whitespace checks, and the Legacy flag-off preprocessing check.
    Commit `00c1dcf` is pushed. The host harness does not exercise drawing; the
    native visual/remote check is TV-blocked, and no official fixture capture
    was made. The first full step 11 handoff failed before execution with a
    provider 502; the scoped retry completed.
31. **Reviewed 2026-12-01 — 11.2 (Mode/layout persistence and first-run routing):**
    Forge independently reviewed Rivet's flag-guarded changes in `src/app.c`,
    `src/app.h`, `src/experiencia.c`, `src/experiencia.h`, and `src/ajustes.c`,
    plus `tests/app_experience_nuvio.c`/`.sh`. Review found that a successful
    empty pull seeds `{}` and the first draft could not create a `features`
    root; Rivet corrected it to create both supported feature payloads without
    inventing a version key. `tests/app_experience_nuvio.sh` passes both flag
    modes including `{}` and missing-features cases; `tests/clone01_nuvio.sh`,
    `tests/perfilsel.sh`, gcc syntax off/on for every changed C file,
    `git diff --check`, and Legacy preprocessing comparisons pass. Commit
    `acf33b2` is pushed to `yatin/main`. Official `getCachedInstalledAddons()`
    filters the installed URL list by enabled status, so it adds no route case
    beyond the direct enabled-addon check. TV-blocked: integrated first-run
    routing, GL rendering, and remote behavior were not tested on a television.
    `TELA_ADDONS` is the temporary Essential setup destination until step 13;
    new native `layout_settings` exports contain the two keys owned by this
    checkpoint while existing sibling keys are preserved. No TPK or Actions
    work was started.
32. **Assigned 2026-12-01 — 12.1 (Add-ons route shell, QR manager, refresh):**
    Rivet is assigned the official `plugin` root route and its manage-from-phone
    QR overlay, refresh action, and remote focus/Back behavior in
    `src/addonsui.c`, `src/addonsui.h`, and `src/ajustes_ux_ilha.inc`, with new
    `tests/addons_manager_nuvio.c`/`.sh`. Official refs are
    `refs/NuvioTVSmart/js/ui/screens/plugin/pluginScreen.js:16-54,155-228,252-390,394-510`
    and `refs/NuvioTVSmart/css/components-27.css:357-416`,
    `components-28.css:71,264-370`. Reuse existing `src/qr.c`/`.h` and manual
    add-on sync; catalog/add-on order destinations belong to later plan steps.
    Keep changes behind `NV_TPK_NUVIO_HOME`, preserve Legacy preprocessing,
    and do not build locally or run/monitor Actions.
33. **Assigned 2026-12-01 — 13 (Essential first-run add-on setup):** Rivet is
    assigned the official `essentialAddonSetup` onboarding screen: new
    `src/essencial.c`/`.h` following the experiencia file pattern,
    integration in `src/app.c`/`src/app.h`, and new
    `tests/essencial_nuvio.c`/`.sh`. Official refs are
    `refs/NuvioTVSmart/js/ui/screens/onboarding/essentialAddonSetupScreen.js:1-76`
    (whole file: two experience-mode cards, "Manage from phone" and "Continue
    for now", with official English copy, Left/Right focus and Enter
    activation) and
    `refs/NuvioTVSmart/js/data/local/experienceModeRouting.js:5-23` (the entry
    route already implemented as EXP_ROTA_ADDONS). finish() parity: persist
    `addonSetupSkipped` for the active profile through the existing
    experience persistence and push it with the established dirty-settings
    path; skip routes Home with the official forceReload semantics; addons
    routes the official plugin screen (TELA_ADDONS) with the official
    Router.navigate/Router.back stack semantics per routerState.js. The
    Essential no-add-on route now opens this screen instead of the
    TELA_ADDONS stand-in (all three 11.2 completion points); update
    `tests/app_experience_nuvio.c` route expectations accordingly. Keep
    every change behind `NV_TPK_NUVIO_HOME`, preserve Legacy preprocessing
    byte-identically, keep one writer per file, leave the draft uncommitted
    for Forge review, and do not build locally or run/monitor Actions.
34. **Assigned 2026-12-01 — 14 (Reorder Home catalogs, plus the plugin-row
    and focus-persistence fixes):** Rivet is assigned the official
    `catalogOrder` screen: new `src/catalogos.c`/`.h`, integration in
    `src/app.c`/`src/app.h`, and new `tests/catalogos_nuvio.c`/`.sh`.
    Official refs are
    `refs/NuvioTVSmart/js/ui/screens/plugin/catalogOrderScreen.js:1-424`
    (mount :41+, the two-column focus grid, reorder keys and the
    pinned-to-top lock with its toast, onKeyDown :346-398, cleanup :399+;
    persistence via HomeCatalogStore `js/data/local/homeCatalogStore.js`,
    with CollectionsStore/addonRepository inputs) and
    `refs/NuvioTVSmart/css/components-28.css:369-460` (catalog-order-*), plus
    the plugin-screen row that opens it (pluginScreen.js rows 0-4: row 1
    reorder_home_catalogs, icon tune, tail chevron_right, subtitle
    "Controls catalog and collection row order on Home"). Add the Reorder
    home catalogs row to the official TELA_ADDONS shell in Advanced (rows
    become mode-dependent; the Add-on order and Collections rows remain for
    steps 15/23), and fold the recorded 12.1 focus gap: the official keeps
    the focused row across route re-entries (pluginScreen.js:40-41) with
    normalizeFocus clamping — update the remount assertions in
    `tests/addons_manager_nuvio.c` accordingly. Map the reorder persistence
    through the native catalog/desc stores exactly as HomeCatalogStore
    behaves; do not invent server contracts. Keep every change behind
    `NV_TPK_NUVIO_HOME`, preserve Legacy preprocessing byte-identically,
    keep one writer per file, leave the draft uncommitted for Forge review,
    and do not build locally or run/monitor Actions.
35. **Assigned 2026-12-01 — 15 (Add-on source order, plus the third plugin
    row):** Rivet is assigned the official `addonOrder` screen: new
    `src/ordemaddons.c`/`.h`, integration in `src/app.c`/`src/app.h`, the
    open_addon_order row in `src/addonsui.c`/`.h` (Advanced rows become 4:
    manage, reorder, add-on order, refresh), and new
    `tests/ordemaddons_nuvio.c`/`.sh` plus `tests/addons_manager_nuvio`
    updates. Official refs are
    `refs/NuvioTVSmart/js/ui/screens/plugin/addonOrderScreen.js:1-312`
    (the whole file: TvReorderList semantics — Enter starts a session,
    Enter again saves — Up/Down move the moving row with the focus following
    it, Left/Right nothing in session, Enter repeat guard, focusIndex
    singleton surviving unmount, consumeBackRequest cancels the session,
    addonRepository.getInstalledAddons model with name/version, locked
    non-moving rows hide their reorder control, "No add-ons installed."
    empty copy) reusing the same catalog-order-shell CSS, and
    `refs/NuvioTVSmart/js/ui/screens/plugin/addonOrderBackAndSave.test.mjs`
    for the Back/save semantics, plus pluginScreen.js:218-226/:303-316 for
    the row (icon swap_vert -> a registered substitute, tail chevron_right).
    Map the order persistence through the native add-on list store exactly
    as addonRepository behaves; do not invent server contracts — record
    gaps instead of approximating. Keep every change behind
    `NV_TPK_NUVIO_HOME`, preserve Legacy preprocessing byte-identically,
    keep one writer per file, leave the draft uncommitted for Forge review,
    and do not build locally or run/monitor Actions.
36. **Assigned 2026-12-02 — 16.1 (Classic Home layout):** checkpoint 15 was
    implemented by Forge directly after Rivet's turn returned only a plan
    fragment with no work in the tree (the plan's recorded fallback: retry
    once, then implement). 15 landed as commit `726efd8` (fork main) with the
    full both-mode battery, syntax, diff, and Legacy checks green.
    Rivet is assigned 16.1: the official Classic Home layout under
    `NV_TPK_NUVIO_HOME`. The layout choice already exists
    (`experiencia_layout_oficial()`, EXP_ESCOLHA_MODERNO/GRADE/CLASSICO) and
    the modern home already matches the official (r9 captures); this
    checkpoint adds the classic variant. Official refs are
    `refs/NuvioTVSmart/js/ui/screens/home/homeScreenMethods-23-render.js`
    (the layoutMode branch :52-144 and the home-layout-classic class
    :98-102), `homeScreenHelpers-13-continue-watching-stream-params.js`
    (row rendering per mode: the classic "from <addon>" subtitle :293, the
    item limits :294-302, the track class :323),
    `homeConstants.js:5` (layout sequence), and the classic rules in
    `refs/NuvioTVSmart/css/components-14.css:53,354-359`,
    `components-15.css:187-204`, `components-16.css` and
    `components-17.css` (plus the shared row/card rules in components-46/49/
    56/60/64). Work in `src/home.c`/`home.h` (and `homeestado.c` if the
    state split needs it), guarded so Legacy preprocessing stays
    byte-identical; new `tests/home_classico_nuvio.c`/`.sh` (host-only,
    NUVIO_DADOS isolation) plus updates to the existing home harnesses if
    the model changes. Do not touch PARITY-PLAN.md or the plugin/route
    files. Record gaps instead of approximating; keep every change behind
    the flag; leave the draft uncommitted for Forge review; no local build,
    no Actions. Grid Home follows as 16.2.
37. **Reviewed 2026-12-04 — parallel strict round (six delivered worktrees):**
    All six delivered diffs verified by Forge on the host. Per worktree:
    - `strict-rivet-settings` (26 Settings): `tests/settings_shell_nuvio.sh`
      EXIT=0 in cache mode (flag-on objects from the worktree; the harness's
      fallback path cannot link because it compiles library objects flag-off
      while the test object is flag-on — fix the harness or always use
      `NUVIO_SETTINGS_OBJECT_DIR`). 13 official nav sections, Essential-mode
      filtering, Back-to-sidebar, AJ_TEMA theme swatch rail, Layout wired to
      the existing editor. Evidence `evidence/26-settings-appearance.png`
      reviewed: no overlap/truncation. All 17 new icon names exist under
      `deploy/app/art/icones/`. Still partial: AMOLED/Pure Black controls,
      full 12-theme rail, font/language actions (recorded by Rivet).
    - `strict-forge-library` (22 Library): `tests/biblioteca_filtro.sh` EXIT=0
      flag-off AND flag-on (`NV_NUVIO=1`). Type/Sort/Genre/Year/Watched
      pickers, 5-cell focus map.
    - `strict-forge-see-all` (Catalog See All): `tests/vertudo_pag.sh` EXIT=0
      (flag-on unit). Full-viewport grid, official column count and focus
      retention. `VT_COLS_MAX` 5→8 is safe in Legacy: the desktop Legacy path
      still clamps at 5 explicitly.
    - `strict-forge-browse` (Search/Discover): `tests/explorar_discover.sh`
      EXIT=0 — "legacy and parity Back/focus paths passed".
    - `strict-rivet-player` (05.5 + pause): `tests/player_episodes_streams_nuvio.sh`
      EXIT=0 (05.5 E/C panel routing) and `tests/player_pausa_shot.sh` EXIT=0
      with fresh captures.
    - `strict-forge-home` (Grid Home + sidebar): `tests/home.sh` EXIT=0
      (layout: fallback, colecoes, ordem, ranks, foco, rolagem) and
      `tests/menu_nuvio.sh` EXIT=0 (sidebar order, 144/392px rail).
    `git diff --check` clean in all six. Deviation recorded: Legacy
    preprocessing of `src/biblioteca.c` and `src/vertudo.c` is NOT
    byte-identical to HEAD (unconditional includes/statics that are
    behavior-neutral flag-off; flag-off suites pass). Accepted this round;
    new work must keep the byte-identity rule.
    Not delivered (worktrees clean at seed): `strict-forge-person` (20/21
    Person + TMDB Entity Browse), `strict-luna-collections` (23–25
    Collections/Folder/Editor), `strict-luna-player` (05.2 delayed overlay —
    partially covered by `strict-rivet-player`'s pause work instead).
    Integration status is recorded in entry 38.

38. **Integration review — Home, browsing, Library, Player, and Settings:**
    The local `nuvio-yatin-sync` working tree already contains Grid Home and
    sidebar, Search and Discover, Catalog See All, Library filters, Source
    Retry, delayed pause rendering, and the player Episodes/Streams shortcuts.
    Host Tizen-mode syntax passed for all 12 changed C files with the parity
    flag off and on. The SDK-specific compile and Samsung TV checks are open.
    Home, sidebar, See All paging and spinner checks passed in the integration
    tree. Review found a Library regression in both modes: the three actions in an open list lost
    their focus highlight. The fix restores row-0 action focus and keeps the
    two-row filter mapping. The integration tree passed the Library harness in
    both modes on its TV and Android host targets, including the new assertion.
    The desktop completion event records exit 0 for Home, sidebar, Library
    in both modes, See All paging and the spinner. The original logs confirm
    both-mode passes for Search and Discover, Source Retry, Episodes and
    Streams, Add-ons, and Experience. The event recorded their pass markers
    rather than process exit codes. No failure appeared in these eleven checks.
    Rivet's delayed-pause spacing and clock alignment are integrated locally.
    The [1080p native frame](build/parity-review/2026-12-02/native/05-desktop-delayed-pause-matched-fixture.png)
    and [official fixture](build/parity-review/2026-12-02/official/05-delayed-pause-overlay-fixture.png)
    use the same backdrop, content, English locale, 100% scale and 20:30 clock.
    Content placement is closer. Native text and cast chips remain narrower.
    The [earlier frame](build/parity-review/2026-12-02/native/05-desktop-before-delayed-pause-matched-fixture.png)
    captures the pause before the five-second panel appears. The host capture
    harness passed its 4,999 ms / 5,000 ms, direction, Back and resume checks in
    both modes against the integration objects.     Player panel routing passed
    after relinking in both modes. Host Tizen-mode syntax passed and production
    flag-off preprocessing of `pausao.c` was identical. Only the renderer was
    imported. Rivet's final 05.2 pass aligned the content block and clock
    geometry to the official fixture; the Linux capture wrapper
    (`tests/player_pausa_shot.c/.sh`, both-mode runner with the fixed
    `NUVIO_SHOT_CLOCK`) is now integrated into `nuvio-yatin-sync` and passed
    in both modes there. The side-by-side
    (`/var/lib/openbot/OpenBot/Shared/Transfers/50b86347-af5c-4d97-9e24-a2daa2feeda3/final-side-by-side.png`)
    shows matching layout, order and clock; the normalized capture still
    differs in font-family widths and backdrop dimming. Live playback, package
    SDK compilation and Samsung remote timing remain open.
    The Settings shell and effective profile Layout fix are integrated locally.
    The two Settings fixtures and five dependent suites (Search and Discover,
    Source Retry, Player panels, Add-ons and Experience) ran against the same
    Settings snapshot and exited successfully with the feature flag off and on.
    The Settings and CLONE-02 shell entry points also exited cleanly after
    integration, sharing only objects built in the same feature mode.
    Host Tizen-mode syntax passed for both changed C sources, and flag-off
    preprocessing of `ajustes.c` matches the previous version. Rivet's two
    1080p frames are indexed in checkpoint 26. The
    AMOLED controls and solid Custom editor advance in separate worktrees; the
    Content & Discovery Addons entry is integrated (entry 39). The official app offers seven standard
    themes and solid Custom without membership. Five additional presets and
    gradients check membership access, which still needs a native equivalent.
    Actor Details remains in its worktree. Filtered title selection and Back
    previously passed, and the offline actor lookup and retry test passed
    again. The draft lacks the official portrait focus and expandable
    biography. The filter arrows wrap and a poster stays highlighted while a
    filter has focus. Check those paths against
    `castDetailScreenMethods-02-remember-focused-card.js` and capture the result
    at 1080p. TMDB entity browse is still open.
    Collections remains in its worktree. The isolated host test passed
    multi-folder selection, Back and long-list scrolling. The official
    management actions (New, Edit, Delete and Reorder) and the normal Settings
    entry are still open. The draft's key buffer is 64 bytes. A full 63-byte
    group ID also needs space for `collection_` and the terminator, so the
    truncated key can fail real folder lookup. The scroll viewport also needs
    clipping and a 1080p capture.
    Package builds remain paused.
39. **Reviewed 2026-12-04 — Settings Content & Discovery Add-ons entry integrated:**
    Rivet's slice in `work/strict-rivet-content-settings` (seed `6f14596`, an
    ancestor of `nuvio-yatin-sync` HEAD, so no rebase) was verified and ported
    into the integration tree: the official Addons row ("Addons" / "Manage
    add-ons, catalog order, and collections") in the Content & Discovery
    panel, `pediuAddons` routing through the existing
    `ajustes_voltar_de_lista(0)` path with focus restored to the Addons row on
    return, and the 1080p-style content card. `src/app.c` is unchanged; the
    existing `ajustes_pediu_addons()` route remains the production adapter.
    The value line in the Appearance Font/Language rows keeps the integrated
    `rotuloOpcao(op)`; Rivet's worktree copy uses `textoValor(op)` and that
    hunk was left unmerged as out of scope. Rivet's new harness
    (`tests/settings_addons_entry_nuvio.c/.sh`, both-mode runner) is now in
    the integration tree and passed in both flag modes there, together with
    `tests/settings_shell_nuvio.sh` in both modes. Host Tizen-mode syntax
    passed for `ajustes.c` off and on; `git diff --check` is clean. Media
    Servers, conditional Plugins and Samsung TV behavior remain open.
    Package builds remain paused.
40. **Reviewed 2026-12-04 — Content & Discovery desktop comparison:**
    A fresh 1920×1080 native render confirms the Addons row is visible in
    Settings. The [side-by-side comparison](build/parity-review/2026-12-03-strict/26-content-discovery-comparison.png)
    shows the official Content & Discovery reference on the left and native
    on the right, with the Settings rail focused. The subtitle matches.
    The row title renders as “Add-ons” because the English translation table
    translates the C key “Addons.” The official render says “Addons.”
    The Media servers row and rail scroll framing also differ.
    The Appearance right-pane clipping fix is integrated. In the
    [before and after comparison](build/parity-review/2026-12-03-strict/26-settings-appearance-clipping.png),
    both native views have the App Font row focused. After the fix,
    scrolled theme swatches no longer show above the pane, and App Font
    remains visibly focused. Both original renders are 1920×1080.
    The Settings shell and Addons route suites passed against matching host
    objects with the feature flag off and on. Host Tizen-mode syntax passed
    in both modes. Flag-off preprocessing is identical before and after the
    clipping patch. SDK and Samsung TV behavior remain unverified.
    The solid Custom theme draft stays isolated: its swatch renderer indexes
    from zero while its key handler indexes from one. OK can therefore
    activate a different swatch than the one highlighted. The final swatch
    can have no visible focus. Test coverage must include the rendered
    selection as well as the save and reload path.
    Before integrating any Collections changes, `tests/colecoes.sh` passed
    on the existing tree. The stock `tests/synccolecoes.sh` runner cannot link
    because its fake Add-ons implementation lacks `addons_catalogo_chave`.
    An isolated retry with a temporary fixture implementation also failed
    its first folder snapshot assertion. The sync fixture is still open.
    The Collections draft now accepts full 63-byte group IDs, consumes a
    key event if its folder indexes went stale in a background refresh,
    restores the highlighted collection on Back, clips both lists, and
    routes Back past the sidebar interception. The focused host suite
    passed. The [1080p comparison](build/parity-review/2026-12-03-strict/23-collections-compare.png)
    shows the official screen on the left and the native long list with
    sample data on the right. The native header stays clear while scrolled.
    New, reorder, edit and delete actions are missing, and the background
    and text differ. The Add-ons regression suite stopped on a focus
    assertion in this draft. The worker corrected the test input, but
    approval for its rerun command was denied. The rerun and integration
    remain open.
    The separate Actor Details draft now provides clamped filter navigation,
    portrait focus, expandable biography with Back returning to the
    portrait, and birth metadata under the opt-in flag. The independently
    relinked desktop fixtures passed both feature modes, including the
    parent Back and title selection paths. Host Tizen-mode syntax passed
    in both modes. The normal detail runner initially failed to link with
    a shared flag-off person object. The draft runner now compiles
    `pessoa.c` per mode, and a full rerun is still open.
    The [1080p comparison](build/parity-review/2026-12-03-strict/20-actor-details-compare.png)
    shows the official populated screen on the left and the native sample
    fixture on the right. The native placeholder cards now render, but the
    draft uses portrait cards where official 1.4.9 uses landscape cards.
    The native backdrop, styling and live-data comparison remain open.
    The draft stays out of the integration branch.
    AMOLED and Pure Black Surfaces passed focused local playback-independent
    Settings checks in their separate Appearance worktree. Pure Black
    Surfaces reaches Settings panels only in that draft. Official
    `themeManager.js` applies it to shared surface colors, and the settings
    also sync to the profile in the official app. These broader paths need
    review before integrating the controls.
41. **Reviewed 2026-12-04 — Collections sync fixture and desktop baseline:**
    The stock Collections sync test lacked the `addons_catalogo_chave`
    fake. The previous temporary workaround also left the inherited network
    wrappers bound to the catalog-order fixture, so the Collections test
    never received its own sample account response. Both changes were
    verified first in an isolated copy of the test and then integrated in
    `tests/synccolecoes.c`. The normal runner passed all five scenarios
    (network, early outage cache, Collections-only outage cache, profile
    isolation, no cache). The fixture used temporary profile data and made
    no real network calls. `tests/colecoes.sh` passed. The separate large
    data test `tests/colecoes_teto.sh` still uses a macOS linker switch, and a
    Linux retry exposed outdated linkage to the native Home test doubles.
    A fresh desktop build of the integration sources passed the Settings
    shell, Appearance/Layout, Add-ons manager and Experience regression
    tests with the feature flag off and on.
    The official Actor Details renderer selects filmography card shape
    from `modernLandscapePostersEnabled`
    (`castDetailScreenMethods-01-get-route-state-key.js:373–403`).
    The wide official capture in entry 40 therefore calls for a matched
    landscape-preference comparison. Portrait is also an official state.
42. **Reviewed 2026-12-04 — Collections browsing and folder handoff:**
    Integrated the Advanced Add-ons Collections row, read-only collection
    list and multi-folder picker. Back returns from the folder picker to
    its collection and from Collections to the matching Add-ons row.
    The 1.4.9 route is in `js/ui/screens/plugin/pluginScreen.js:221–222`
    and the card/list layout starts at `css/components-63.css:1–94`.
    Reopening keeps the focused row in view. While the snapshot revision
    stays the same, the view reuses the group list and counts folders
    for visible rows only. A stale picker discards the key and rebuilds.
    Forge reran the focused Collections suite and the Add-ons and Settings
    suites against the combined tree. The latter two passed in both modes.
    Host Tizen-mode syntax passed for `app.c`, `addonsui.c` and
    `colecoesui.c` in both modes. Flag-off preprocessing for the existing
    modules is byte-identical to the pre-integration sources.
    The [reopened 1920×1080 native list](build/parity-review/2026-12-03-strict/23-collections-reopened.png)
    displays the focused final sample row. The
    [comparison](build/parity-review/2026-12-03-strict/23-collections-reopened-comparison.png)
    still shows different text styling and background. Create, reorder,
    edit and delete require a native collection write path, and the
    separate official folder-detail layout and Samsung TV behavior remain
    open. Package builds remain paused.
43. **Integrated 2026-12-04 — Actor Details layout and remote navigation.**
    The opt-in route draws the portrait, birthday, birthplace and biography
    above the filmography. The active profile selects portrait or landscape
    cards. The count and filter pills size to the copy, and the filmography
    track leaves room for the official 4 px card ring and 1.02 scale.
    Source evidence is `css/components-51.css:273–568` and
    `js/ui/screens/cast/castDetailScreenMethods-01-get-route-state-key.js:311–421`.
    `detail.c` and `pessoa.c` produce byte-identical flag-off preprocessor
    output relative to the integration baseline. The normal Details suite,
    host data tests and Tizen-mode syntax checks passed in both modes.
    The Details suite exercises filters, title selection and Back from the
    biography and the actor screen. The 1920×1080 native
    [portrait](build/parity-review/2026-12-03-strict/20-actor-native-portrait.png)
    and [landscape](build/parity-review/2026-12-03-strict/20-actor-native-landscape.png)
    captures use sample artwork. The landscape comparison still shows
    differences in the background, vertical placement, type size and date
    formatting. Verify live actor artwork, loading, retry and Samsung TV
    remote behavior before marking this checkpoint complete.
44. **Reviewed 2026-12-04 — Ambient Mode desktop renderer.**
    OpenCode HY4 added the native slideshow drawing path in
    `work/strict-rivet-onboarding`. The review removed the card renderer's
    brightness reduction from the backdrop and used the existing linear
    fade for the 45%-to-bottom shade in `css/components-61.css:23–45`.
    Flag-off preprocess output matches the previous `descanso.c` byte for
    byte and host Tizen-mode syntax passes with the flag on and off.
    The [1920×1080 native draft](build/parity-review/2026-12-03-strict/31-native-ambient-draft.png)
    was rendered using the official fixture's backdrop, title and genres.
    The comparison still shows different type and backdrop framing, and
    the captured motion phases differ. The app's idle, wake and Settings
    paths and the all-images-missing fallback remain open.

45. **Integrated 2026-12-04 — Supporters and Licenses.**
    Rivet used GPT-6 Luna for the initial port. The merged screens use the
    existing About section and preserve its focused row on return. Their
    desktop layout follows `css/components-19.css:233–275`,
    `css/components-20.css:38–94,264–297` and
    `css/components-55.css:110–225`. The upstream and data-service link
    targets follow `js/ui/screens/settings/licensesAttributionsScreen.js:5–21`.
    The support card opens the native support links. Membership data and
    community endpoints still need integration before Retry can be enabled.
    About branding, updates and Debug are tracked under 34.
    The host route checks passed with the feature off and on, including
    Back, first and last license focus, and URL dispatch through a test
    replacement for the platform API. Settings shell tests passed in both
    modes. Flag-off Settings preprocessing matches the baseline byte for
    byte. Tizen-mode host syntax also passed in both modes.
    The [desktop comparison](build/parity-review/2026-12-03-strict/32-33-release-comparison.png)
    shows the official connected membership state beside the native
    unavailable state, and the differences in typography and row spacing.
    Full 1920×1080 renders are available for
    [About](build/parity-review/2026-12-03-strict/32-33-native-about.png),
    [Supporters](build/parity-review/2026-12-03-strict/32-33-native-supporters.png),
    [Licenses](build/parity-review/2026-12-03-strict/32-33-native-licenses.png)
    and [the final notice](build/parity-review/2026-12-03-strict/32-33-native-licenses-end.png).
    On a Samsung TV, open About, enter each screen, change tab or scroll to
    the final row, then press Back and check that the originating row is
    focused. Open an attribution link and check that returning from the
    browser restores the notice. Package builds remain paused.

46. **Integrated 2026-12-04 — About rows and read-only Console debug.**
    The layout follows `settingsScreenMethods-12-render-trakt-stats-strip.js:118–178`
    and `components-25.css:198–345`. About displays the actual build version
    and follows the reference order for Updates, Privacy, Supporters,
    Licenses and Console debug. The native parity build defaults to manual
    installation. `NV_NUVIO_RELEASE_PAGE` may point a build to an HTTPS
    release page for that same native app. The checks used a sample URL and
    intercepted the launch. No route contacts the Legacy package updater.
    The console uses the native log's existing URL-path masking and
    warning/error detection. It follows the newest entries until the user
    scrolls back, and returns focus to the About row on Back. A synthetic
    fixture covers omission of ordinary log rows, URL masking, Back key
    release, and activation of the onscreen Back button. The native log
    lacks the web event timestamps, boot timing and Tizen subtitle capture.
    Host route and Tizen-mode syntax checks passed with the parity flag on
    and off. Flag-off preprocessor output matched the baseline for both C
    files. The console comparison shows a different background and header
    layout, and the About sidebar, focus state and copy still differ.
    [About comparison](build/parity-review/2026-12-03-strict/34-about-comparison.png),
    [last About row](build/parity-review/2026-12-03-strict/34-native-about-bottom.png),
    [empty console](build/parity-review/2026-12-03-strict/34-native-console-empty.png),
    [sample warning and error](build/parity-review/2026-12-03-strict/34-native-console-events.png).

47. **Integrated 2026-12-04 — Tracking accounts and source selection.**
    Rivet used GPT-6 Luna for the draft. Forge moved the account and source
    cards into the full-screen route in `trakt/traktScreen.js:141–161` and
    `css/components-18.css:392–459`. Back closes the current dialog first
    and returns from Tracking to its action row in Settings. Both provider
    actions use the native authorization handlers. The confirmation starts
    on Cancel and checks the connection state again before acting.
    Host tests used a fake account and verified Cancel, a stale confirmation,
    the two Trakt action dispatches, and saving and reloading Watch Progress
    using a temporary profile. Tizen-mode host syntax passed with parity on
    and off. Flag-off Settings produced identical preprocessor output.
    The [Tracking comparison](build/parity-review/2026-12-03-strict/28-tracking-comparison.png)
    shows official MDBList focus next to the native signed-out Trakt focus.
    Row height, typography and provider icons still differ. The full
    [accounts](build/parity-review/2026-12-03-strict/28-native-tracking.png)
    and [source rows](build/parity-review/2026-12-03-strict/28-native-tracking-sources.png)
    captures are 1920×1080. The native MDBList control uses a configured key
    for ratings. The official MDBList account flow and tracking sources
    need native service support. Verify Trakt and Simkl with test accounts
    on a Samsung TV and check Back from a pending or failed device code.

48. **Reviewed 2026-12-04 — Catalog See All copy, subtitle and posters.**
    Refined the combined native renderer using
    `catalog/catalogSeeAllScreenMethods-02-handle-grid-dpad.js:236–298`
    and `css/components-52.css:1–143`. See All now derives its optional
    subtitle from the installed add-on and reserves header space for it.
    English empty and loading text follows the official copy. The poster
    uses a continuous focus outline and shows the watched badge when
    applicable. The catalog grid omits native progress strips and rank
    numerals. The existing OK-to-retry error state remains available.
    The fixture used a synthetic add-on and checked the subtitle, fallback
    title, clearing the previous add-on on reopen and Back to close.
    The paging suite and host Tizen-mode syntax passed with both flag
    settings. The flag-off source preprocesses identically to the prior
    combined tree. The native frame uses the official default `#0d0d0d`
    background, while the official capture is black. Font metrics and
    spinner phase still differ between these frames. A matched live
    catalog and TV run remain open.

49. **Reviewed 2026-12-04 — Actor Details header appearance.**
    Actor Details now uses the accent gradient from
    `css/components-51.css:273–292` and the name, fact and biography
    sizes and vertical rhythm from lines 347–396. The expanded biography
    uses the height of its visible text area to limit scrolling. Host
    Tizen-mode syntax passed in both modes, and flag-off preprocessing
    matches the prior combined source byte for byte. The
    [1080p desktop capture](build/parity-review/2026-12-03-strict/20-native-actor-appearance.png)
    uses a sample biography and local artwork. In the visual comparison
    the portrait, title and metadata start close to the reference.
    The official frame uses a black base and different assets. Dates,
    the missing-portrait state, filmography fonts and the TV check remain open.

50. **Integrated 2026-12-04 — Compact Next Episode overlay.**
    OpenCode HY4 drafted the lower-right card. Forge integrated it into
    the existing episode path with a shared thumbnail blur pass and
    kept the existing countdown and end-credit behavior. The reference
    was `css/components-33.css:243–370` and
    `playerScreenMethods-31-seek-playback-seconds.js:274–317`.
    The host playback tests passed in both modes, including choosing the
    next episode by OK, countdown, and the end-credit actions. Host
    Tizen-mode syntax passed both modes, and flag-off preprocessing
    matched. The [native sample](build/parity-review/2026-12-03-strict/06-native-next-episode.png)
    shows the card at 1080p over a plain fixture background. The overlay
    still uses the native countdown copy. Official source selection,
    unaired states, focus movement with controls visible and subtitle
    clearance on a real TV remain open.

51. **Integrated 2026-12-04 — Playback speed values.**
    Rivet's speed-list patch adds 0.25× and 0.5× under the parity flag,
    matching `playerScreenHelpers-02-language-code-aliases.js:421`.
    The player continues to start each title at 1×. The C tests passed
    both modes for step order, edge clamps, labels and measured speed.
    Host Tizen-mode syntax passed for the speed module, track controls
    and player, and flag-off speed source preprocessing matched. The
    Android check requires a local Kotlin and Android SDK cache, which
    is absent here. The native inline speed control still differs from
    the official picker. Verify playback and audio at 0.25× and 0.5×
    on Tizen hardware, along with the remaining audio/subtitle visuals.

52. **Reviewed 2026-12-04 — Playback speed tests and Actor Details fallback.**
    Rivet used GPT-6 Luna for the speed tests. The combined player test
    now links the speed table for its own flag setting and checks the
    default 1× index in both. The dedicated Speed picker is assigned
    separately. Actor Details accepts ISO and day-first dates, rejects
    invalid calendar dates, formats the birth date using the interface
    locale and calculates age through the death date or today. When no
    image URL is supplied, it shows the actor's initial using
    `castDetailScreenMethods-01-get-route-state-key.js:311–354` and
    `personCredits.js:167–212`. The desktop Details tests passed in
    both modes, including invalid-date cases. Flag-off preprocessed
    output matched the prior combined source. The
    [1080p fixture](build/parity-review/2026-12-03-strict/20-native-actor-date-fallback.png)
    verified the English date and age and the missing-portrait initial.
    Other language wording and the TV screen still need review.

53. **Integrated 2026-12-04 — Standalone playback speed picker.**
    Rivet used GPT-6 Luna for the action, dialog and event logic.
    Forge integrated it into the combined player, blocked pointer input
    under the dialog, handled the Samsung Back scancode and matched the
    selected row, scrolling and panel geometry to the official source.
    The [side-by-side comparison](build/parity-review/2026-12-03-strict/05-speed-picker-comparison.png)
    shows the official browser fixture on the left and the native 1080p
    test on the right. Both fixtures have 1× applied and 1.25× focused.
    The official fixture uses the English fallback strings. The native
    font, checkmark and clipping differ. The independently linked host
    player tests passed in both modes, host Tizen syntax passed both
    modes, and Legacy preprocessed output matched byte for byte.
    The original full-rebuild host runner was interrupted during
    compilation. Actual rate changes and audio are still unverified
    on Samsung hardware.

54. **Integrated 2026-12-04 — Actor Details loading and retry.**
    Rivet used GPT-6 Luna for the state machine, error screen and skeleton.
    Forge applied Rivet's eight-file patch to the integration branch and
    reran the checks through the normal entry points. While a person lookup
    is in flight the ficha now draws the reference skeleton; a failed lookup
    keeps the route and enters official error zone 3 with the "Something
    went wrong" / "Failed to load details for <name>" copy, a focused Retry
    pill, inert other keys and Back to the title page. OK re-issues the
    newest selection, so switching actors before retrying does not retry a
    stale id. The Legacy flag-off path keeps its original close and notice.
    `tests/detail_nuvio.sh` and `tests/pessoa_corrida.sh` passed in both
    modes, including the new loading-window, error-dispatch and
    retry-latest-selection asserts. Host Tizen syntax passed in both modes,
    `git diff --check` was clean, and Legacy preprocessed output for
    `detail.c`, `pessoa.c` and `pessoa.h` matched HEAD byte for byte.
    No GL capture or Samsung TV run was performed this pass, so the
    skeleton and error surfaces are verified at state-machine level only;
    live TMDB failure timing and device rendering remain open. Checkpoint
    20 stays partial.

55. **Integrated 2026-12-04 — Ambient Mode logic module (checkpoint 31).**
    Rivet used GPT-6 Luna and cited `ambientMode.js`, `ambientModeStore.js`,
    `ambientCatalogs.js` and `components-61.css` for every constant. Forge
    applied the `descanso.c/.h` patch, which adds the flag-guarded store
    (enabled, timeout, up to three catalogue keys), the 13,250 ms slide clock
    and 12,950 ms animation, the seven official motion values, the cubic
    bezier fades and type sizes, the 10,000 ms screen-saver hold, blocked
    routes, wake/dismiss, catalogue selection and row interleaving. The
    integration branch has no separate experience/essential `TELA_*` values,
    so two sentinel defines keep `BLOCKED_ROUTES` compiling without changing
    behaviour here. Host Tizen syntax passed in both modes, `git diff --check`
    was clean and Legacy preprocessed output matched HEAD byte for byte.
    The existing `descanso_wake.sh` and `descanso_shot.sh` runners are
    macOS-only (`-framework OpenGL`) and cannot run on this Linux host.
    This module is not yet wired into Settings, the app idle loop or a slide
    renderer, and there is no 1080p capture or TV run, so checkpoint 31
    remains partial.

## Historical on-TV checklist for r8/r9

Install / launch
- Install the `.tpk` in Apps2Samsung and cold-launch **Nuvio Home Test**. Confirm it opens
  at 100% scale (posters and text are not ~85% small) and does not crash on first run.

Sign-in / data
- **Not possible in r8/r9 as built:** no `local.properties` on the build machine, so
  the backend values are empty (verified: no Supabase URL in `libnuvio.so`). To test
  sign-in, put `local.properties` at the project root (or set `NUVIO_PROPERTIES`)
  and rebuild; the package then carries the URL/key.
- With a configured build: sign in with the account.
  Confirm 15 add-ons load.
- Open a title and confirm the source sheet shows real HdHub / 4KHDHub entries, not sample data.

Home
- Hero shows the full character (head not cut), title text top-left, page dots, no `1/10` pill.
- Poster row 1 is `Sample catalog 1`, row 2 is `Sample catalog 2` (no `Friends watching`).
- Posters 220x335 with 24px gaps and a focus ring; vertical scrolling is smooth; Back returns
  to the same poster.

Movie Details
- No `Director:` line; certification chip, plain duration/country labels.
- Play/Resume and Save/Watched work; Back returns to the same poster; trailer entry works.

Source sheet
- Four tabs: All / AIOStreams / Torrentio / MediaFusion, no counts.
- Cards show Stream title, meta line, file name, SIZE pill, Playing tag; no resolution headers.
- Scrim behind the sheet is dimmed but the page/hero is still readable (not near black).
- Focus ring is thin; Reload and Close buttons work.
- Select a real source and confirm playback starts; check buffering, pause, seek, audio/subtitle
  tracks, exit and resume.

Report
- Note any layout difference at 1080p with a screenshot, plus remote focus and scrolling timing.

## Scope: Native Nuvio clone — official UX and remote navigation
Version 1 — 2026-11-30 — Status: Approved 2026-11-30 (user started "Start the clone work")

Problem: The user's Tizen test package is a partial native-C reimplementation of
Nuvio 1.4.9; screens, copy, focus treatment and remote behaviour still differ from
the official app on the TV (source: user message 2026-11-30 and the nine TV photos
in `references/official-tv-photos/`). The cost is that the app cannot replace the
official one: a person who knows the official remote flows has to relearn it.

In (visible results):
- Profile chooser and profile management with the official copy, focus ring,
  per-profile theme and hold-to-manage hint (photos 01, 02; steps 09-10).
- Official sidebar and D-pad navigation: Home / Search / Library / Settings,
  focus movement, Back and long-press, with the page visible behind (photo 08).
- Settings shell with the official entries and the Watch party panel (photo 09).
- Home, Details, Series and Player screens matching the supplied TV photos in
  layout, copy and focus treatment (photos 03-07; closes the open 01-06 gaps).
- A fresh `.tpk` built from the opt-in 1.4.9 path, with a TV checklist of remote
  actions the user can run yes/no.

Out:
- User account passwords and session tokens stay out of the package. The live
  backend URL, publishable key and TV-login base are supplied to the CI build;
  account sign-in still happens through the app at runtime. Watch Party service
  behavior remains out until its panel and backend flow are implemented.
- Official artwork/catalog contents — why: no rights or source files; sample data
  stays until the user supplies them.
- Pixel colour matching from the photos — why: they are angled TV photographs;
  exact colour/spacing comes from official CSS and browser fixtures instead.
- Installing the package on the TV — why: only the user can do that.

Done when:
1. Each of the nine photos has a native capture in `build/` and a side-by-side
   composite; focus, copy and layout match the official photo — checked visually.
2. The TV checklist (sidebar, four focus stops, Back, hold-to-manage, season tabs,
   episode focus, player Back) passes item by item on the user's TV — yes/no list.
3. All existing host suites pass in both flag modes and a fresh `.tpk` builds with
   `NV_TPK_NUVIO_HOME` — command exit codes, plus archive integrity.

First deliverable: profile chooser + sidebar/remote navigation tranche, implemented
in native C under the flag, compared with photos 01/02/08 — proves the riskiest
assumption, that official focus and remote behaviour can be reproduced natively.
Date: to agree. Starts only when this scope is approved.

Risks:
- Backend-dependent screens cannot be verified — trigger: no credentials present —
  response: build the UI and state with sample data, mark online parts as user-blocked.
- Large surface invites conflicting edits — trigger: two tasks touching one file —
  response: one checkpoint per task, one writer per file, Rivet implements, Forge reviews.
- Angled photos leave spacing ambiguous — trigger: a measurement cannot be read —
  response: use official CSS and the browser fixture for exact values, photos for layout.
- Remote hold/Back cannot be asserted headlessly — trigger: host tests pass but TV
  behaves differently — response: keep the on-TV checklist owned by the user.

Decisions needed:
- Tranche order: profile/sidebar first, or close the remaining player panels first —
  decides: user — blocks: first deliverable.
- Run the live-configured package and sign in through the app's TV login flow —
  decides: user — blocks: account-specific data and TV validation only.

Owners: implementation → Rivet; review, integration and captures → Forge;
on-TV verification and scope decisions → user.

Assumptions: target stays the Tizen C `.tpk` build in this worktree; the opt-in
`NV_TPK_NUVIO_HOME` path is the only place official behaviour is added, so Legacy
builds are unchanged; the nine photos are official 1.4.9 running on the user's TV.
