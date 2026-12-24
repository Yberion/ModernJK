# Step 39: the single player's loads

Plan step 39 ([../PLAN.md](../PLAN.md)), started on 24 December 2026: a map of the single player takes 1 to 3 seconds to load, because the graphics driver compresses each texture while it is loaded (`r_ext_compress_textures` 1). The multiplayer stopped asking for it on 14 November 2026 ([step-14-fixed-tick.md](step-14-fixed-tick.md) section 16).

## 1. What the setting costs, the three games

Measured on 24 December 2026: clang's release build, an NVIDIA RTX 5070 Ti (driver 617.14), a window of 640 x 480, three maps loaded twice in one session (those of `load_times.py`), the setting alone changed. The highest values of a session, in MB (`docs/modernization/tools/memory/texture_memory.py`):

| game | `r_ext_compress_textures` | video memory | main memory in use (working set) | private memory |
|---|---|---|---|---|
| multiplayer | 1 | 218 | 219 | 563 |
| multiplayer | 0 (its default) | 555 | 224 | 947 |
| Jedi Academy | 1 (its default) | 356 | 263 | 631 |
| Jedi Academy | 0 | 993 | 288 | 1,369 |
| Jedi Outcast | 1 (its default) | 223 | 227 | 472 |
| Jedi Outcast | 0 | 677 | 239 | 1,013 |

- The textures go to the graphics card's own memory. The main memory in use grows by 5 to 25 MB only.
- The private memory, the figure of 1.4 GB in the plan, is what Windows promises the process, not what it occupies: it grows by about as much as the video memory does.
- The single player's maps hold more textures than the multiplayer's: without the compression, 1.8 times as much video memory in Jedi Academy, 1.2 times in Jedi Outcast.
- Not measured: a graphics chip without memory of its own, which would take these textures from the main memory; other drivers (AMD, Intel, Mesa).

The six loads of a session, in seconds, one session for each value (`load_times.py`'s session):

| game | `r_ext_compress_textures` 1 | 0 |
|---|---|---|
| multiplayer | 7.1 | 2.7 |
| Jedi Academy | 14.5 | 4.4 |
| Jedi Outcast | 12.8 | 4.9 |

The machine was not quiet: these times give the size of the gain, about three times, not a figure to a few percent. A first measure, the same day, gave the same: 17.0 and 4.7 s, 13.3 and 4.6 s. Not measured again on a quiet machine: nothing depends on it.

## 2. The decisions

1. **The single player's default** (24 December 2026): `r_ext_compress_textures` 0, as the multiplayer's, for 450 to 640 MB more of video memory; 1 brings the compression back, for a graphics card short of memory. It replaces the choice of 14 November 2026 to change the multiplayer's renderer only, taken before the single player was in the project's scope.
2. **What is left of the loads** (24 December 2026): left to step 25, whose renderer loads the textures its own way.

## 3. The change and its checks

- `src/code/rd-vanilla/tr_init.cpp`, the renderer of both single players: the setting's default, 1 before, 0 now. Built with clang, no warning, the 25 tests pass.
- With no setting given, both games say `compressed textures: disabled`; with 1, `enabled`, by `GL_EXT_texture_compression_s3tc`.
- A configuration file holds the setting only where it is not the default: nothing before (or 0 where a player had set it), 1 now where a player sets it. Nothing is to reset.
- The menus: the video pages of both games set `ui_r_ext_compress_textures`, which the page copies from the setting when it opens and gives back at Apply; the quality presets do not touch it. Read in the code and in the games' menus, not tried by hand.
- The image, the same frame with both settings (`fixedtime 8`, `com_debugSeed 7`, 1280 x 720; `yavin1`, `kor1`, `kejim_post`, `artus_detention`): 0.6 to 1.7 levels of 255 apart on average, at most 0.07 % of the values more than 16 apart. Three times larger, the rock and the metal are barely sharper without the compression; nothing is missing or wrong.
