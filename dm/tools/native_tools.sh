#!/bin/sh
# Builds the repository's two C# tools as native executables (NativeAOT), universal (arm64 and x86_64) as spirv-cross is, so running them needs no .NET (GitHub issue #1853);
# building them needs the .NET SDK 10:
#   dmsh_xlate → dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate   the shader translator (Ryujinx's shader library, dm/third_party/ryujinx), part of the translation chain
#   nx_extract → dm/tools/nx_extract_bin/nx_extract        NSP extraction (LibHac)
# Each embeds its own sources and prints their digest with --source-sha: tool_lock.py refuses a translator, and the NSP script an nx_extract, not built from the sources in the repository.
# NativeAOT rebuilds can have different UUIDs and hashes. The native-tools workflow publishes the universal binaries,
# pins their full SHA-256 values on the source branch and updates the shader lock and header from the published bytes.
# Usage: native_tools.sh [dmsh_xlate] [nx_extract]   (default: both)   Environment: WORK=folder for the intermediate files (default: a temporary folder)
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
WORK=${WORK:-$(mktemp -d -t native_tools)}
mkdir -p "$WORK"
command -v dotnet > /dev/null || { echo '[RED] building the native tools needs the .NET SDK 10 (brew install --cask dotnet-sdk); running them does not' >&2; exit 1; }

build() {   # <name> <csproj> <output executable> [extra dotnet publish args...]
    name=$1; csproj=$2; out=$3; shift 3
    mkdir -p "$(dirname "$out")"
    for rid in osx-arm64 osx-x64; do   # NativeAOT compiles one architecture per publish; the SDK cross-compiles the other
        dotnet publish "$csproj" -c Release -r "$rid" -nologo -v quiet --artifacts-path "$WORK/$name-artifacts" -o "$WORK/$name-$rid" "$@" > "$WORK/$name-$rid.log" 2>&1 \
            || { tail -20 "$WORK/$name-$rid.log" >&2; echo "[RED] $name did not build for $rid (log: $WORK/$name-$rid.log)" >&2; exit 1; }
        # A weak import is a libSystem function newer than the executable's minimum macOS: it binds to 0 on a Mac without it, and the runtime calls it unchecked. A .NET whose native
        # libraries were configured against the current SDK (a source-built one, such as Homebrew's formula) gives these; Microsoft's SDK (the cask) does not (GitHub issue #2190: pipe2)
        weak=$(nm -m -u "$WORK/$name-$rid/$name" | grep -w weak || true)
        [ -z "$weak" ] || { echo "$weak" >&2; echo "[RED] $name ($rid) imports functions its minimum macOS does not have, and would crash at address 0 there: build with Microsoft's .NET SDK (brew install --cask dotnet-sdk), not a source-built one" >&2; exit 1; }
    done
    lipo -create "$WORK/$name-osx-arm64/$name" "$WORK/$name-osx-x64/$name" -output "$out"
    for a in arm64 x86_64; do sha=$(arch -"$a" "$out" --source-sha); echo "$name ($a): source $sha"; done
    echo "$name: sha256 $(shasum -a 256 "$out" | cut -c1-64), $(wc -c < "$out" | tr -d ' ') bytes"
}

for t in ${*:-dmsh_xlate nx_extract}; do
    case $t in
        dmsh_xlate)
            xlate_sha=$(python3 "$REPO/dm/gfx/tools/dmsh_chain.py" --xlate-source-sha)
            build dmsh_xlate "$REPO/dm/gfx/tools/dmsh_xlate/dmsh_xlate.csproj" "$REPO/dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate" "-p:XlateSourceSha=$xlate_sha"
            ;;
        nx_extract) build nx_extract "$REPO/dm/tools/nx_extract/nx_extract.csproj" "$REPO/dm/tools/nx_extract_bin/nx_extract" ;;
        *) echo "usage: native_tools.sh [dmsh_xlate] [nx_extract]" >&2; exit 2 ;;
    esac
done
