# Upgrade plan: latest TwilitRealm/dusklight into this fork

**Target:** `TwilitRealm/dusklight` `main` @ `4afe391531` ("Merge pull request #2671 … fix music sample wave replacements").

**Status:** second upstream sync merged into `upgrade-to-latest` as `756e206bfd` (22 upstream commits, no conflicts; C++23 + `std::byteswap`, aurora on the `dusklight-backport` branch). The first sync is `79d7a55f88`.

## 1. Goals and decision matrix

| Area | Decision | Rationale |
|---|---|---|
| Item checklist (Emotracker-style) | **Keep fork's** | Requirement: icons greyed out until collected, then colored when you receive/own the item |
| Settings menu layout | **Keep fork's** | Requirement: evenly spaced buttons/text and collapsible sections (upstream's fills the page) |
| Achievements | **Adopt upstream's** | Requirement: "their implementation of the achievements" |
| Randomizer | **Adopt upstream's** (`mods/randomizer` = `TwilitRealm/dusklight-randomizer`) | Requirement: "how they did the randomizer"; fork's `RandomizerManager` is a 160-line stub |
| Everything else (mods SDK, save manager, interp, UI toolkit, CI) | **Adopt upstream's** | "Update to the latest" |
| Fork quick saves (4 slots + named states in ImGui menu) | **Port into upstream structure** | User decision: keep the feature, adapt to upstream's new ImGui/save layout |
| ImGui menu bar (`// Scraped per user request`) | **Keep hidden** | Preserves the earlier explicit request; upstream code merges in, menu stays disabled |

## 2. Research: how upstream implements the features

### 2.1 Achievements (`src/dusk/achievements.{h,cpp}`, `src/dusk/ui/achievements.{cpp,hpp}`)

- **Data model** — `Achievement`: stable key, display name, description, category (Challenge / Collection / Minigame / Misc / Glitched), `counter` flag, `goal`, `progress`, `unlocked`. Definitions live in `AchievementSystem::makeEntries()` as metadata + a per-achievement check callback; callbacks may keep per-entry JSON `extra` state.
- **Tracking/unlocking** — `tick()` runs each check unless already unlocked. Counters unlock at `progress >= goal`; non-counters unlock when progress becomes positive. On unlock: progress normalized, toast "Achievement Unlocked!" (if the setting is enabled). Event *signals* are available during a tick and cleared after. Checks are disabled outside the vanilla/speedrun game modes.
- **Persistence** — `dusk::ConfigPath / "achievements.json"`, separate from game saves; stores `progress`, `unlocked`, `extra`. Loaded on first tick, saved on progress change/unlock; UI supports per-achievement reset and clear-all.
- **UI** — category tabs, overall unlocked %, per-category counts, locked/unlocked badges, progress bars for counters, confirmed clear actions.

Sources: [achievements.h](https://github.com/TwilitRealm/dusklight/blob/main/src/dusk/achievements.h), [achievements.cpp](https://raw.githubusercontent.com/TwilitRealm/dusklight/main/src/dusk/achievements.cpp), [ui/achievements.cpp](https://github.com/TwilitRealm/dusklight/blob/main/src/dusk/ui/achievements.cpp).

**Status after merge:** the worktree already matches upstream byte-for-byte (`git diff upstream/main` is empty for these four files) — nothing further to implement beyond building/verifying.

### 2.2 Randomizer (`mods/randomizer` → [`TwilitRealm/dusklight-randomizer`](https://github.com/TwilitRealm/dusklight-randomizer))

Upstream did **not** build the randomizer into the engine — it is a **native C++ mod** included as a git submodule (`mods/randomizer`, see [`.gitmodules`](https://github.com/TwilitRealm/dusklight/blob/main/.gitmodules)), manifest id `dev.twilitrealm.randomizer`, compiled with the `game` mod-SDK feature and bundled as `randomizer.dusk`.

- **Game mode** — registers a "Randomizer" game mode with its own save name, new/load-save callbacks, and a new-save seed-selection UI ([mod.cpp](https://raw.githubusercontent.com/TwilitRealm/dusklight-randomizer/main/src/mod.cpp)).
- **Seed & settings UI** — seed string (≤31 chars, randomizable), settings permalinks (copy/paste), saveable presets ([rando_config.cpp](https://raw.githubusercontent.com/TwilitRealm/dusklight-randomizer/main/src/ui/rando_config.cpp)).
- **Generator** — seeds RNG from config → builds worlds → resolves random/conflicting options → optional plando → entrance shuffle → flatten requirements → item pool fill → playthrough → hints → logs ([generator/randomizer.cpp](https://github.com/TwilitRealm/dusklight-randomizer/blob/main/generator/randomizer.cpp), `generator/data`, `generator/logic`).
- **Shuffles** — items/locations (Golden Bugs, Sky Characters, NPC gifts, shops, Hidden Skills, rupees, Poe Souls, dungeon keys, dungeon rewards) and entrances (start, dungeons, bosses, grottos, caves, interiors, overworld).
- **Runtime** — on seed activation: ItemService *check resolver* (named check → randomized item id, progressive-item aware) + *give observer* (grants set the matching temp/game flags), StageService actor edits, function hooks ([session.cpp](https://raw.githubusercontent.com/TwilitRealm/dusklight-randomizer/main/src/session.cpp), [hooks.cpp](https://raw.githubusercontent.com/TwilitRealm/dusklight-randomizer/main/hooks.cpp), [item.h](https://raw.githubusercontent.com/TwilitRealm/dusklight/main/sdk/include/mods/svc/item.h)).
- **Persistence** — `settings.yaml`/`preferences.yaml` in the mod's `HostService::data_dir`; per-save `seed_hash` blob via [SaveService](https://raw.githubusercontent.com/TwilitRealm/dusklight/main/sdk/include/mods/svc/save.h); generated seeds stored per-seed.
- **Tracker** — the randomizer ships its own C++ tracker (`src/ui/tracker.cpp`); upstream also has a separate "Item Tracker" companion mod. The fork's checklist remains ours and is complementary.

### 2.3 Settings UI

Upstream uses `Pane::add_section(text)` headings which are **not collapsible** (the SDK's `pane_add_group` is a two-pane nav affordance, not an accordion). The fork's `Pane::add_section(text, bool collapsible = false)` + evenly spaced layout is the piece to preserve.

## 3. How the fork's checklist works (to preserve and harden)

- `ItemChecklist` singleton ([src/dusk/item_checklist/ItemChecklist.cpp](../src/dusk/item_checklist/ItemChecklist.cpp)): item definitions from `res/item_checklist_items.json` (icon `res/item_tracker/*.png`, tabs/categories), **live state** read from the save via `dComIfGs_isItemFirstBit(liveItemId)` ("have the item"), plus manual overrides; `revision()` counter drives UI refresh.
- `ItemChecklistDocument` ([src/dusk/item_checklist/ItemChecklistDocument.cpp](../src/dusk/item_checklist/ItemChecklistDocument.cpp)): RmlUi document styled by `res/rcss/item_checklist.rcss`; per-frame revision check → `refreshItem()` swaps greyed icon for the colored one. Icons render via `background-image` with simple opacity greying (the GLES-safe approach from `0f70ade85b`/`d571053f38`).
- Opened from the menu bar "Checklist" tab ([src/dusk/ui/menu_bar.cpp](../src/dusk/ui/menu_bar.cpp)).
- **Known gap:** `on_item_slot_changed` / `on_item_first_bit_changed` ([src/dusk/item_checklist_hooks.h](../src/dusk/item_checklist_hooks.h)) have **no call sites** even in the fork's HEAD — coloring currently relies on polling only. Step 5 wires them into the item-receive path so icons color the moment an item is received.

## 4. Merge conflict resolution table (20 hunks / 11 files)

| File | Hunks | Resolution |
|---|---|---|
| `CMakeLists.txt` | 2 | Take **upstream** (libjpeg block superseded; `include(cmake/GameABIConfig.cmake)` replaces the inline `GAME_COMPILE_DEFS`/`GAME_INCLUDE_DIRS`). Drop `list(APPEND GAME_BASE_FILES src/randomizer.cpp)` (fork stub). Keep upstream's `add_subdirectory(mods/randomizer)`. |
| `files.cmake` | 5 | Rebuild against the **post-rename layout** (`include/dusk/*` → `src/dusk/*`), listing upstream's full set **plus** fork-only files kept alive: `src/dusk/item_checklist/*`, `src/dusk/ui/save_states_window.*`, quick-save port files. Remove deleted files (`update_check.*`, `endian.cpp`, `http/*`, …) and the fork stub (`randomizer/RandomizerManager.cpp`, `src/randomizer.cpp`). |
| `.github/workflows/build.yml` | 2 | Take **upstream** (`dusklight-` artifact naming, `upload/` staging, `build/install/sdk/`), adjusting only where this fork's Android gradle output path genuinely differs. |
| `README.md` | 1 | Union: upstream's official-website notice **plus** the fork's Features section (updated: randomizer now via the official mod; quick saves kept). |
| `src/dusk/discord_presence.cpp` | 1 | Take **upstream** (`borealis::discord::Presence`, `g_startTime`) — the `rpc::` backend no longer exists. |
| `src/dusk/imgui/ImGuiConsole.cpp` | 1 | Merge both: upstream's menu-bar rendering code **with** `bool showMenu = false;` so the bar stays hidden per the earlier request. |
| `src/dusk/imgui/ImGuiMenuTools.hpp` | 1 | Take **upstream's** header; add back only includes the fork's still-present members require. |
| `src/dusk/imgui/ImGuiStateShare.{cpp,hpp}` | 3 | Take **upstream** as base, then **port** the fork's quick saves (4 slots + named states + JSON persistence in `ConfigPath`) into the new structure (user decision). |
| `src/dusk/imgui/ImGuiStubLog.cpp` | 1 | Union of includes. |
| `src/dusk/ui/prelaunch.cpp` | 3 | Take **upstream** (`build_menu_buttons()`, `result.locations.front()` API, new includes). Upstream's builder already includes Play/Settings/**Mods**/Quit with intro animations. Fork's `dusk/ui/mods.hpp` + `update_check.hpp` includes are dropped (see step 2). |

## 5. Implementation steps

1. **Resolve the 20 conflict hunks** per the table above; `git add` each resolved file.
2. **Retire the fork's stub randomizer** in favor of upstream's: remove `src/randomizer.cpp`, `src/dusk/randomizer/`, `res/randomizer_locations.json`, the `settings.randomizer` struct + `RandomizerLogic`/`RandomizerGoal` enums ([src/dusk/settings.h](../src/dusk/settings.h)) and the Randomizer settings tab in [src/dusk/ui/settings.cpp](../src/dusk/ui/settings.cpp) (the official mod has its own full settings UI). Also delete the now-duplicate `src/dusk/ui/mods.{cpp,hpp}` (`ModsWindow` is defined twice: fork's `mods.hpp` vs upstream's `mods_window.hpp`).
3. **Preserve the settings layout**: every remaining section keeps `add_section(name, true)` collapsible behavior and the fork's even spacing; upstream's new settings content merges into that layout.
4. **Port quick saves** into upstream's ImGuiStateShare/save layout (4 quick-save slots, named states, clipboard import, JSON persistence).
5. **Wire checklist collection hooks**: call `dusk::item_checklist::on_item_slot_changed` / `on_item_first_bit_changed` from the item-receive path (`d_item` / item give flow — same seam the randomizer's ItemService give observer uses) so icons color **immediately when received**; `dComIfGs_isItemFirstBit` polling stays as the "have the item" fallback (covers mid-seed loads and the randomizer, whose give observer sets the same game flags).
6. **Submodules**: `git submodule update --init mods/randomizer mods/cosmetics`; verify `add_subdirectory(mods/randomizer)` builds `randomizer.dusk` and the mod appears in the pre-launch Mods screen as a "Randomizer" game mode.
7. **Verify** (section 6), then complete the merge commit.

## 6. Verification & acceptance criteria

Build/run checks (AGENTS.md pipeline; Android via `platforms/android/gradlew`):

> **Status (2026-10-18):** merge completed as `ef20ecab84`, and the **full debug APK now builds end-to-end** on this machine (`platforms/android/app/build/outputs/apk/debug/app-arm64-v8a-debug.apk`, verified to contain `libmain.so`, the bundled `randomizer`/`cosmetics` mods, and all 205 checklist tracker icons). Getting there required: a `C:\sdk-shim` MinGW import-lib shim on `LIB` for the Rust host tools (the machine's Windows SDK lost its user-mode libs since the June build), adding the fork's `save_state`/`save_states`/`save_import`/`platform_support` TUs back to `files.cmake`, two more semantic-merge fixes (`io::fs_path_to_string` → `borealis::io::` in `save_import.cpp`, `dusk::OrgName` → `dusk::AppInfo.orgName` in `platform_support.cpp`), moving `dusk/item_checklist_hooks.h` into `include/dusk/` while reverting its redundant hook calls in the public `d_com_inf_game.h` (the authoritative hooks live in `d_save.cpp`), and batch fixes for `NoDefaultCurrentDirectoryInExePath` + `ANDROID_NDK_VERSION=29.0.14206865` (matching upstream CI). Not verified here: `./gradlew check` and on-device runtime behavior of the checklist/settings/achievements/randomizer.

- [x] No conflict markers anywhere (`grep -rn '^<<<<<<<'` clean); `files.cmake` entries all exist on disk and no source file is orphaned.
- [ ] `./gradlew check` (lint → unit → integration) passes; `./gradlew assembleDebug` produces an APK.
- [ ] Desktop/CMake configure + build passes (`CMakePresets.json` default preset).
- [ ] **Checklist**: every icon renders greyed when not owned; colors instantly when the item is received; colors for items already owned on save load; manual toggles still work; renders correctly on GLES (no grey boxes — keep `background-image` + opacity approach).
- [ ] **Settings**: sections collapse/expand, layout stays evenly spaced on a phone-width window.
- [ ] **Achievements**: window opens with category tabs, progress and unlock toasts behave as upstream (`achievements.json` in the config dir).
- [ ] **Randomizer**: `randomizer.dusk` builds from the submodule, "Randomizer" game mode selectable, seed + settings UI opens, a generated seed shuffles items and the checklist still reflects received randomized items.

## 7. Risks / notes

- `files.cmake` is the highest-risk hunk: it must exactly mirror the renamed tree (`include/dusk/*` → `src/dusk/*`) or the build breaks silently on missing/dupe symbols.
- The fork's `rpc::` Discord code references a backend deleted by upstream; the merge must not keep any `rpc::` usage.
- The checklist's `dComIfGs_isItemFirstBit` mapping is per-item (`liveItemId` in `res/item_checklist_items.json`); progressive items (e.g. Bow/Wallet tiers) map to the tier that should light up — validate against the randomizer's progressive resolution after step 5.
- Untracked helper junk in the repo root (`tree_*.json`, `diagnose_*.bat`, `*.vbs`, …) is intentionally untouched.

## 8. CI notes: the iOS runner and the aurora patch

- **Why the iOS job runs on `macos-15-intel`.** Since November 2026 the GitHub arm64
  macOS pool has too few machines and cancels queued jobs after about 15 minutes.
  The Intel pool still runs, and the `x-ios-ci` preset cross-compiles the same arm64
  binary there, so the IPA is unchanged. The macOS job (not iOS) still uses `macos-15`.
- **Re-check the aurora patch after each upstream merge.** `ci/patch-aurora.py` edits
  `extern/aurora/lib/dolphin/card.cpp` by exact text, so a new aurora commit can break it.
  After `git submodule update`:
  1. Run `python3 ci/patch-aurora.py` from the repo root. It must print `applied` or
     `already applied` for both patches, and exit 0.
  2. If it prints `ERROR: anchor not found`, read the new code in
     `extern/aurora/lib/dolphin/card.cpp` and update the matching `old` string in the
     script. Run it again.
  3. Restore the submodule file: `git -C extern/aurora checkout -- lib/dolphin/card.cpp`.
  4. Confirm `.github/workflows/build.yml` still runs the "Patch aurora" step before
     "Configure CMake". CI fails on Windows and macOS without it.
