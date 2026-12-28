# Memory audit for multiple Drumsmith instances

> Source reviewed at game commit 54c50a0 and engine c4fa51db on 2026-12-26. Measurements used the existing Linux Release executable, which predates the game commit.

The two menu processes together accounted for **1.59 GiB** of proportional resident memory at the last sample. The best first engine change for the menu is to defer cloud data until a camera needs a procedural sky. That would avoid **48.4 MiB of CPU data per instance** and a much larger allocation during a cold start. No runtime changes were made for this audit.

## What was measured

The machine was a MacBookPro14,3 running NixOS with 15.5 GiB of RAM, no swap and a discrete AMD GPU with 2 GiB of VRAM. Both processes ran the Studio hideout at 1280 × 720 on private virtual displays with `--no-audio --no-render-thread`, an isolated user directory and no enforced hardware profile. The second run included a large-allocation trace. The test settings were engine defaults. The local development settings use Low quality and a 0.5 render scale.

| Menu process | RSS | PSS | Engine render target estimate |
| --- | ---: | ---: | ---: |
| Software Vulkan, generated cloud cache | 785 MiB | 755 MiB | 146.6 MiB |
| AMD OpenGL, loaded cloud cache | 903 MiB | 872 MiB | 146.6 MiB |

RSS counts resident pages in each process. PSS divides shared pages between processes and is more useful when adding instances. The last samples came from Linux `smaps_rollup` after heavy system memory pressure. The render target figures came from earlier engine budget warnings. GPU allocations can overlap process memory, especially with software rendering. **Do not add the render target column to PSS.**

The runs were stopped before the automated reports completed. These snapshots do not establish a peak, a leak rate, typical hardware Vulkan usage, or the cost of gameplay, Havana or macOS Metal. The differences between rows cannot be attributed to a single setting.

## Reducing pressure today

1. **Limit overlapping builds first.** At the first out-of-memory event, seven `cc1plus` processes accounted for 6.44 GiB RSS, the two games for 1.46 GiB and the audit's `addr2line` for 843 MiB. Later samples reached 6.93 GiB for the compilers and 1.88 GiB for the symbol lookup. With multiple games open, start with `MITCH_BUILD_JOBS=2 Engine/Tools/BuildProject.sh Game_EntryPoint game_linux_release` or pass `-j2` to make. The wrapper defaults to `nproc`. Avoid overlapping separate builds or large debug symbol lookups.
2. **Use smaller secondary windows.** Try `--width 1280 --height 720` or `--width 960 --height 540` for a background client. Scene render scale leaves the on-screen UI at output resolution.
3. **Disable UI multisampling on secondary clients.** The local development file already has `Graphics.Quality` set to `Low` and `Graphics.RenderScale` at its 0.5 minimum. `Graphics.UIAntialiasing` is still 4. Use a separate `--user-dir` per client with the following `Settings.json` in that directory. This isolates engine settings and caches. Drumsmith's root `Settings.json` and `Profile.json` are separate. For independent test profiles, also use `--profile` with a separate file per client. Automated runs without `--user-dir` skip saved player settings.

```json
{
    "Graphics": {
        "Quality": "Low",
        "RenderScale": 0.5,
        "UIAntialiasing": 0
    }
}
```

With 4× MSAA, `RmlUiCore::EnsureRenderTarget` requests multisampled RGBA8 and stencil/depth attachments plus a resolved color texture. Turning it off removes four color samples and three extra stencil/depth samples per pixel. With 4 or 8 bytes per stencil/depth sample, that is **24.6–35.2 MiB at 720p** or **65.5–93.6 MiB at 1797 × 1366**, the window size in the local engine config. These are graphics storage estimates before driver overhead, assuming the backend grants 4×. Rotated UI edges may look rougher. On a discrete GPU the main saving may be VRAM.

## Engine priorities

| Priority | Evidence and potential saving | Change and verification |
| --- | --- | --- |
| 1. Defer sky noise | `DynamicSky` starts a job at renderer creation. Both menu runs generated or read the cache. The payload is 50,760,528 bytes, including a 41.1 MiB field. The menu uses a color clear. | Start the job on first procedural sky demand, with optional prefetch during venue loading. Keep fixed-step captures deterministic and check first outdoor frames. CPU cloud queries still read the field after GPU upload. |
| 2. Reduce cold sky generation peaks | `BakeField` produces a float volume and a 32-bit winner index per voxel. Two pairs at 384 × 64 × 384 occupy 144 MiB together. The packed base level adds 36 MiB before mip growth. Fresh per-client user directories each need a cache. | Preallocate the final 41.1 MiB mip chain and bake, rank and pack one channel at a time. This removes one 72 MiB pair from the overlap. Compare generated cache bytes and fixed-step images. This saving overlaps with deferring generation. |
| 3. Allocate shadow maps on demand | With 32-bit depth, the default sun atlas is 64 MiB and the local atlas is 32 MiB. Low reduces the sun atlas to 16 MiB. The renderer creates both before applying player settings and retains them even when unused. | Bind small valid comparison textures until a shadow pass needs each atlas. Check disabled shadows, camera changes, local lights and transitions. Only unused maps can be saved without changing shadow quality. |
| 4. Measure transient buffer occupancy | The trace recorded **two 64 MiB CPU reservations** even with the render thread off. bgfx also requests corresponding backend vertex buffers. Untouched capacity may cost little resident RAM. | Record `bgfx::Stats::transientVbUsed` high-water marks in menus, dense venues, particles and UI. A 16 MiB limit would remove 96 MiB of CPU capacity across the pair. Do not count that as RSS savings or lower the default without testing dropped draws. |
| 5. Compact world text and mesh uploads | Three `FontAtlas::Load` calls allocated 12 MiB of CPU pixels. RGB is constant white. `MeshData` copies by-value vectors into members before uploading and copying collision indices. | A single-channel glyph atlas could save 9 MiB each on CPU and GPU for those fonts with a matching shader. Move owned mesh vectors and indices, preserving source data used by vertex animation. The mesh improvement targets loading peaks. |

## Game lifetime checks

- **Played charts stay in the library.** `PlayVersion` returns a reference into the database. `SetupTrack` loads notes and venue cues into it. `ShutdownTrack` clears the live lanes and show, leaving the library payload in place. The local 121 chart files with metadata contain 404,751 drum rows across difficulties. At an estimated 56 bytes per `NoteData` on 64-bit libstdc++, that is about 21.6 MiB if every chart were loaded, before beats, cues and spare capacity. This is a scale estimate, not a startup allocation. Prefer a session-owned chart or release the loaded vectors after the last consumer. Test retries, chart versions, practice, story cuts and song handoffs.
- **Artwork can spike during decoding.** The shelf uses 256-pixel covers and the wall uses 512. The trace saw full-size PNG and JPEG work before resizing. Cache thumbnails by source revision and size if library browsing is a problem. The engine's 8 MiB upload budget spreads uploads across frames and does not cap decoded data waiting for upload.
- **Keep the audio path intact.** `AudioPack::LoadStem` already streams songs. Short drum hits use resident samples for latency. The size of the DLC directory is a poor predictor of RAM use.

## Validation for future changes

Use one client at a time with a fixed backend, window, settings and profile. Record cold start separately from warm start. Sample PSS and private dirty memory in the menu, during a dense song, and after returning to the menu for at least 20 seconds. The default resource cache grace period is 15 seconds. Repeat with the same song and then different charts to distinguish resource reuse from library growth. Record GPU allocations separately. For automation, `--hardware-profile "2004 PC" --no-profile-enforcement --perf-report <file>` enables separate process and graphics counters without applying that profile's quality caps. Stop if memory pressure rises.

### Source references

- [Renderer](../Engine/Modules/Moonlight/Source/Renderer.cpp), [sky noise](../Engine/Modules/Moonlight/Source/Graphics/DynamicSky.cpp), [UI targets](../Engine/Source/Cores/UI/RmlUiCore.cpp), [world text](../Engine/Source/Text/FontAtlas.cpp), [mesh uploads](../Engine/Modules/Moonlight/Source/Graphics/MeshData.cpp)
- [bgfx setup](../Engine/ThirdParty/bgfx/src/bgfx.cpp), [transient allocation](../Engine/ThirdParty/bgfx/src/bgfx_p.h), [Metal buffers](../Engine/ThirdParty/bgfx/src/renderer_mtl.cpp)
- [Track database](../Game/Source/CoreGame/TrackList.cpp), [highway lifetime](../Game/Source/Cores/NoteHighwayCore.cpp), [record covers](../Game/Source/Hideout/HideoutRecords.cpp), [stem loading](../Game/Source/CoreGame/AudioPack.cpp)
- [Player settings](../Engine/Docs/Player-Settings.md), [hardware budgets](../Engine/Docs/Hardware-Profiles.md), [resource cache](../Engine/Modules/Dementia/Source/Resource/ResourceCache.h), [build wrapper](../Engine/Tools/BuildProject.sh)
