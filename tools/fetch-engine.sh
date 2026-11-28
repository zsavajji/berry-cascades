#!/bin/sh
# Unpacks the Chromium engine from a Berry Browser package into engine/:
# content_shell.exe, its data files and the runtime libraries it ships with.
# Berry Browser's packages are the releases of
# https://github.com/sw7ft/chromium-for-bb10 (build 112 on) and of
# https://github.com/sw7ft/berry-browser (up to build 106).
#
#   tools/fetch-engine.sh path/to/BerryBrowserV3-3.0.2-build106.bar
#
# Without an argument it downloads build 114 and checks its sha256.
set -eu

repo=$(cd "$(dirname "$0")/.." && pwd)
url=https://github.com/sw7ft/chromium-for-bb10/releases/download/v3.0.2-build114/BerryBrowserV3-3.0.2-build114.bar
sum=6d0e6a3982639e71037e38ba13bd66e66f3d26d40ffbc870b32eb8608bd4ebff

bar=${1:-}
if [ -z "$bar" ]; then
    bar=$repo/build/BerryBrowserV3-3.0.2-build114.bar
    mkdir -p "$repo/build"
    [ -f "$bar" ] || curl -fL -o "$bar" "$url"
    [ "$(sha256sum "$bar" | cut -d' ' -f1)" = "$sum" ] || {
        echo "error: $bar does not have the expected sha256" >&2
        exit 1
    }
fi

rm -rf "$repo/engine"
mkdir -p "$repo/engine"
for f in content_shell.exe content_shell.pak shell_resources.pak \
         ui_resources_100_percent.pak icudtl.dat snapshot_blob.bin \
         root_store.certs libstdc++.so.6 libgcc_s.so.1 libm.so.2 libasound.so.2; do
    unzip -p "$bar" "native/$f" > "$repo/engine/$f"
    [ -s "$repo/engine/$f" ] || { echo "error: native/$f missing from $bar" >&2; exit 1; }
done
chmod +x "$repo/engine/content_shell.exe"
echo "engine: $repo/engine"
