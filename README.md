# Drumsmith

[![Windows builds](https://github.com/wobbier/Drumsmith/actions/workflows/Win64.yml/badge.svg?branch=overhaul)](https://github.com/wobbier/Drumsmith/actions/workflows/Win64.yml?query=branch%3Aoverhaul)

Windows test builds
-----------------------

Open a push in [Windows Actions](https://github.com/wobbier/Drumsmith/actions/workflows/Win64.yml?query=branch%3Aoverhaul) and sign in to download its artifacts. Extract the whole ZIP to a writable folder. Use the x64 .NET 8 runtime and the Visual C++ x64 redistributable. Builds with Optick also need the Vulkan loader supplied by current graphics drivers.

| Artifact | What to run |
| --- | --- |
| `Drumsmith-Game_Win64_Release-…` | `Game_EntryPoint_x64.exe` |
| `Drumsmith-Editor_Release-…` | `Havana.exe` opens the bundled project |
| Debug, Profile and Retail | Binaries only. Use a matching checkout with prepared assets or a cooked tree for Profile and Retail. Debug also needs the MSVC debug runtime. |

Release includes the tracked campaign, project assets and Windows shader and texture tools. The first launch compiles assets. Local DLC stays on your machine. The run summary links the downloads and gives their SHA-256 checksums. Artifacts expire after seven days.

Push MitchEngine commits before pushing a Drumsmith revision that needs them. Pull requests run without the audio SDK. On trusted branches the workflow uses the `FMOD_WIN64` secret for the HTTPS SDK ZIP and checks `FMOD_WIN64_SHA256` when set as a repository variable. With no URL it builds without audio.

Linux development
-----------------------

Install Nix and VS Code's C/C++ extension, initialize the engine submodules, and open this folder. F5 enters the engine-owned environment, generates build files, builds, and starts the debugger.

```bash
Engine/Tools/BuildProject.sh Havana editor_release
Engine/Tools/NixEnv.sh ./.build/Editor_Release/Havana
```

For everyday edits, `Engine/Tools/BuildProject.sh Havana editor_debug` skips release optimizations. Both build commands enter the pinned SDK and regenerate the project. To skip generation between edits to existing files, run `Engine/Tools/DevShell.sh` once and use `make -f Drumsmith.make Havana config=editor_release -j"$(nproc)"` inside it. Run `BuildProject.sh` again after adding or removing sources or changing build settings.

Drumsmith adds Node, ALSA, fontconfig and GTK through `devshell.nix`. The engine owns the shared package lock. See [the environment guide](Engine/Docs/Development-Environment.md) for incremental builds and caching.
