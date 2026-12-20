# Proper libretro API support in the duoboy core

Date: 2026-12-20

The duoboy core implements the parts of the libretro API its own APK and `duo-run` need. Make it behave as a standard libretro core, so any libretro frontend (the rg-sp launcher, RetroArch) can run it without special handling.

## Known gaps

- **Saves:** the core writes `<save directory>/<ROM name>.sav` itself and `retro_get_memory_data` / `retro_get_memory_size` return nothing. Standard frontends read and write the save through `RETRO_MEMORY_SAVE_RAM` (as `.srm`); rg-sp's launcher does, so it cannot save for this core today (decision D7 in `docs/duoboy-decisions.md` on the `duoboy` branch).
- **Loading:** `need_fullpath` is true and a frontend that passes only the ROM's bytes is refused (D10).
- **Cheats:** `retro_cheat_set` and `retro_cheat_reset` are empty.
- **Memory maps:** `RETRO_ENVIRONMENT_SET_MEMORY_MAPS` is not called (achievements and memory tools in frontends rely on it).
- **Geometry:** the top frame changes size (240x160, 284x160, 240x112) with no `RETRO_ENVIRONMENT_SET_GEOMETRY` call. The two-screen handoff allows this for rg-sp; a standard frontend may not expect it (D13).
- **Dropped from mGBA's own libretro port:** rumble, sensors, camera.

## Notes

- Decide the save path with rg-sp before milestone 6: either the core also serves `RETRO_MEMORY_SAVE_RAM`, or the launcher accepts a core that saves for itself.
- The core still has no run-time options (spec 6.2); this issue is about the standard entry points, not core options.

## Original note

again fine as it is, lot an issue for proper lib retro API support

## Grill notes (2026-12-20)

### Decisions
- **Target scope:** Standard libretro frontend compatibility (rg-sp launcher and RetroArch):
  - **In scope:**
    1. `RETRO_MEMORY_SAVE_RAM` (`retro_get_memory_data` / `retro_get_memory_size`).
    2. `RETRO_ENVIRONMENT_SET_GEOMETRY` whenever the emitted frame dimensions change (240×160, 284×160, 240×112, or stacked), with accurate `max_width`/`max_height` in `retro_get_system_av_info`.
    3. In-memory ROM loading fallback (`need_fullpath = false`, accepting `info->data`/`info->size` when no path is given, while still mapping by path when available).
    4. `RETRO_ENVIRONMENT_SET_MEMORY_MAPS` (for RetroAchievements and memory tools).
  - **Out of scope:** Cheats (`retro_cheat_*`), hardware extras (rumble, sensors, camera), and runtime core options (still none per spec 6.2).
- **Save file ownership:** Move save file disk I/O out of the core into the frontends (standard libretro model). The core exposes `RETRO_MEMORY_SAVE_RAM` and stops writing `.sav` directly; update duoboy's Android frontend (`android/app/src/main/cpp/main.c`) and `duo-run` to load/save `<save_dir>/<ROM>.sav` via `retro_get_memory_data` so existing Retroid `.sav` files (including the user's LeafGreen save) remain 100% compatible without double-saving.

### Implementation pointers
- Follow mGBA's own libretro port for `RETRO_MEMORY_SAVE_RAM` (handling Flash/SRAM/EEPROM sizes cleanly, including Pokémon 128 KB Flash) and `RETRO_ENVIRONMENT_SET_MEMORY_MAPS`.
- Ensure Android APK flushes `.sav` on pause/exit and periodically when save RAM is dirty, matching current safety guarantees.
