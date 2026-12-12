#!/usr/bin/env bash
# Rebuilds the venue shader graphs whose Custom Function is kept as GLSL in Tools/Venues/graphs/:
# writes each source into its graph (graph_function.py), regenerates the graph's .sg/ sources (the
# engine's shader graph test with ME_SHADERGRAPH_UPDATE), and compiles them for Linux/Vulkan (spirv;
# Windows and macOS compile at load).
#
#   Tools/Venues/build_graphs.sh [Name...]        # default: every graph with a source
#
# Needs a built MitchEngine_Tests (TESTS=<path> to say which; default the Debug game's).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"
tests="${TESTS:-$root/.build/Game_linux_Debug/MitchEngine_Tests}"
cd "$root"
python3 Tools/Venues/graph_function.py "$@"
names=("$@")
if [[ ${#names[@]} -eq 0 ]]; then
    for f in Tools/Venues/graphs/*.glsl; do names+=("$(basename "$f" .glsl)"); done
fi
ME_SHADERGRAPH_UPDATE=1 Engine/Tools/NixEnv.sh "$tests" -tc="ShaderGraph: project graphs match their generated sources" | tail -3
for name in "${names[@]}"; do
    dir="Assets/ShaderGraphs/Venue/$name.sg"
    for source in "$dir"/*.frag "$dir"/*.vert; do
        [[ -f "$source" ]] || continue
        case "$source" in *.vert) type=vertex ;; *) type=fragment ;; esac
        if ! Engine/Tools/NixEnv.sh env -u NIX_CC Engine/Tools/RunShaderCompiler.sh -f "$source" -o "$source.spirv.bin" --varyingdef "${source%.*}.var" \
            --platform linux -p spirv --type "$type" -i Engine/Assets/Shaders --depends > "/tmp/venue_graph_$$.log" 2>&1; then
            echo "FAILED: $source"; head -30 "/tmp/venue_graph_$$.log"; rm -f "/tmp/venue_graph_$$.log"; exit 1
        fi
        echo "compiled $source"
    done
done
rm -f "/tmp/venue_graph_$$.log"
