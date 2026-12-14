# Enhanced Character Menu: project rules

SKSE plugin (C++23, CommonLibSSE-NG) that turns Skyrim's inventory into a Destiny-style
character screen: character dead centre, six equipment boxes per side (the owner's mockup). Built on top of
Show Player In Inventory (camera), FLICK (camera API, settings page) and Magelight UI (the
character screen itself is an HTML page). Menu Studio provides the background. See README.md
and ROADMAP.md.

## How we work

- Iterations: each one must work in-game before the next starts. ROADMAP.md holds the list.
- Nobody on the coding side can run Skyrim. Every build is tested by the project owner.
  So: log generously (what was found, which path was taken, why something was skipped),
  and expose debug state in the FLICK settings panel's Diagnostics section.
- Record measured results in docs/FINDINGS.md: tried X, saw Y, decided Z. Mark anything not
  confirmed in-game as unverified. Don't delete old entries; correct them with a new one.
- The DLL is built by GitHub Actions on Windows (`.github/workflows/build.yml`). A change
  isn't done until that build passes.
- CI keeps the build folder between runs, keyed on the CommonLib commit, and stamps CommonLib's
  sources with a fixed old time so Ninja keeps its cached objects. A build that only changes
  our sources should take a few minutes; the Build step's log line says how many objects were
  compiled. The first build after changing CommonLib, vcpkg or the CMake files is a full one.
  Caches made on `main` are shared with every branch; a branch's own caches are not.
- Docs-only changes (`*.md`, `docs/`) don't trigger a build.

## Code rules

- Engine state (`RE::` singletons, camera, Scaleform) only on the main thread: menu events,
  the InventoryMenu `AdvanceMovie` hook, `OnAsyncInput`, Magelight events (registered for the game
  thread), or a task posted with Magelight's `PostGameTask`.
- Magelight JS listeners run on its page thread: copy the argument and post with `PostGameTask`,
  never SKSE `AddTask` (Magelight's threading contract). FLICK `Draw()` runs on the render thread.
- Never queue an SKSE task from inside a task to get "the next frame": SKSE runs the queue until
  it's empty, so that loops forever in one frame and freezes the game. Per-frame main-thread work
  is `CharacterScreen::Update()`, called from the AdvanceMovie hook and from the page's "frame"
  message, whichever comes first in a frame.
- The page (`magelight/EnhancedCharacterMenu/views/screen/`) and the plugin talk through
  `ecm_state` / `ecm_card` (to the page) and `ecm_send` (from it). Keep `src/Page.h` and `app.js`
  in step. `demo.js` lets the page run in a browser; it isn't shipped.
- Never leave the game changed after the menu closes: restore anything hidden or moved.
- Pinned dependencies: CommonLib (`extern/CommonLibSSE`) and the FLICK API (`src/API`) are
  the same commits Show Player In Inventory builds against. Bump them deliberately.
- FLICK API is v10. Connect fails if the installed FLICK is older than the header.

## Layout

- `src/main.cpp`: plugin entry
- `src/Page.cpp`: the Magelight view, UI mode, state and commands
- `src/IconPack.cpp`: icon pack lookup and icon-list.csv
- `src/Magelight/`: Magelight UI API headers (MIT, vendored; replace whole files to update)
- `magelight/EnhancedCharacterMenu/`: the page and the icons folder, packaged as `Data/Magelight/...`
- `src/API/`: FLICK API headers (submodule, do not edit)
- `extern/CommonLibSSE/`: CommonLib (submodule, do not edit)
- `docs/FINDINGS.md`: findings log
