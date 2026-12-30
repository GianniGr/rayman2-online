#!/usr/bin/env bash
set -euo pipefail
src="$(cd "$(dirname "$0")" && pwd)"
root="${RUNNER_TEMP:?}/rt-proton"
mkdir -p "$root"/{results,compat,steam}
cd "$root"
get() {
    curl -fsSL --retry 3 --max-time 300 "https://github.com/$1" -o "$2"
    echo "$3  $2" | sha256sum --check
}
get GloriousEggroll/proton-ge-custom/releases/download/GE-Proton11-20/GE-Proton11-20-x86_64.tar.gz ge.tar.gz \
    7a5212a5ef8329daebd726afa45db6281f8e9d7d7b1f9da17db3020f8c22bff1
get GianniGr/RayTogether-Launcher/releases/download/v0.1.7/RayTogether-v0.1.7-Windows-x64.zip rt.zip \
    725e05539688afc866479aa7240de9a9427845cefae611502409fd1b77404000
tar -xzf ge.tar.gz
unzip -q rt.zip -d launcher
kit=launcher/payload/OpenSpace-Coop-4P-32cbb8e22617.zip
echo "03f16bdfc124ba51f4df04636cbd9c836f14980a01494f955bda366f2a7d36b1  $kit" | sha256sum --check
unzip -q "$kit"
unzip -q launcher/payload/python-3.13.12-embed-amd64.zip -d python
# The embedded interpreter isolates sys.path. Add the package to its private path file.
printf '\r\n..\\OpenSpace-Coop\r\n' >> python/python313._pth
for role in client patched; do
    cp launcher/payload/x86/*.dll "OpenSpace-Coop/$role/build/Release/"
done
cp "$src/windows.py" OpenSpace-Coop/proton_test.py
i686-w64-mingw32-gcc-posix -Wall -Werror "$src/wgl.c" -o OpenSpace-Coop/client/build/Release/wgl-test.exe -lopengl32 -lgdi32
