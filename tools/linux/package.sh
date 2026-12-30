#!/bin/sh
# Linux packages of the engine, 32-bit (i686) or 64-bit (x86_64) x86 as BUILD_DIR's engine is: a .deb
# (Architecture i386 / amd64), an AppImage (ARCH i686 / x86_64) and a tarball of the AppImage's
# folder (linux-ARCH.tar.xz). They hold the engine and the launcher; never
# game data or Ubisoft binaries.
#
#   tools/linux/package.sh VERSION BUILD_DIR OUT_DIR [deb] [appimage] [tarball]
#
# BUILD_DIR is a Linux build (configure line in CMakeLists.txt): BUILD_DIR/Release/Rayman2.
# The installed tree, in OUT_DIR/root:
#   usr/bin/rayman2-pc-sdl                      launcher (tools/linux/rayman2-pc-sdl.sh)
#   usr/lib/rayman2-pc-sdl/Rayman2              engine
#   usr/share/{applications,metainfo,icons}     desktop entry, AppStream metadata, icon
# deb: needs dpkg-deb. appimage: needs $APPIMAGETOOL (appimagetool) and $APPIMAGE_RUNTIME (the
# type2 runtime of ARCH) and $SDL3_LIB: the libSDL3.so.0 of ARCH it bundles (most 64-bit systems
# have no 32-bit one). That SDL3 must load its video and audio backends at run time (upstream's default,
# SDL_DEPS_SHARED) and link only the C runtime; a distribution build that links X11, Wayland,
# PipeWire, ... directly (Debian's) does not start where one of them is missing, so it is refused.
# glibc and libGL are never bundled; they come from the system (of ARCH). tarball: needs $SDL3_LIB
# too. The AppImage and the tarball carry recomplauncher.json at their top (RecompLauncher).
set -eu

[ $# -ge 3 ] || { sed -n '6p' "$0" | sed 's/^# \{0,1\}//' >&2; exit 2; }
VERSION=$1
BUILD=$(readlink -f "$2")
OUT=$3
shift 3

ME=rayman2-pc-sdl
ID=io.github.torisutan.rayman2_pc_sdl
SRC=$(readlink -f "$(dirname "$0")/../..")

[ -f "$BUILD/Release/Rayman2" ] || { echo "package.sh: $BUILD/Release/Rayman2 not found (build first)" >&2; exit 1; }

# the engine's ELF class gives the architecture
case "$(od -An -t x1 -j 4 -N 1 "$BUILD/Release/Rayman2" | tr -d ' ')" in
    01) ARCH=i686;   DEBARCH=i386 ;;
    02) ARCH=x86_64; DEBARCH=amd64 ;;
    *)  echo "package.sh: $BUILD/Release/Rayman2 is not an ELF file" >&2; exit 1 ;;
esac

mkdir -p "$OUT"
OUT=$(readlink -f "$OUT")
ROOT=$OUT/root
rm -rf "$ROOT"

# installed tree
install -D -m 755 "$SRC/tools/linux/$ME.sh" "$ROOT/usr/bin/$ME"
install -D -m 755 "$BUILD/Release/Rayman2" "$ROOT/usr/lib/$ME/Rayman2"
strip --strip-unneeded "$ROOT/usr/lib/$ME/Rayman2"
install -D -m 644 "$SRC/tools/linux/$ID.desktop" "$ROOT/usr/share/applications/$ID.desktop"
install -D -m 644 "$SRC/tools/linux/$ID.metainfo.xml" "$ROOT/usr/share/metainfo/$ID.metainfo.xml"
mkdir -p "$ROOT/usr/share/icons/hicolor/256x256/apps"
python3 "$SRC/tools/make_icon.py" "$ROOT/usr/share/icons/hicolor/256x256/apps/$ID.png"
install -D -m 644 "$SRC/README.md" "$ROOT/usr/share/doc/$ME/README.md"
install -D -m 644 "$SRC/CHANGELOG.md" "$ROOT/usr/share/doc/$ME/CHANGELOG.md"
install -D -m 644 "$SRC/tools/linux/copyright" "$ROOT/usr/share/doc/$ME/copyright"

# The AppImage's folder in $OUT/AppDir: the installed tree, the bundled SDL3, AppRun, the
# desktop entry and icon at the top, and recomplauncher.json.
make_appdir() {
    : "${SDL3_LIB:?$1 needs SDL3_LIB}"
    extra=$(readelf -d "$SDL3_LIB" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' |
        grep -v -x -e 'libc\.so\.6' -e 'libm\.so\.6' -e 'libdl\.so\.2' -e 'libpthread\.so\.0' \
            -e 'librt\.so\.1' -e 'libgcc_s\.so\.1' -e 'ld-linux\.so\.2' -e 'ld-linux-x86-64\.so\.2' || true)
    if [ -n "$extra" ]; then
        echo "package.sh: $SDL3_LIB links" $extra "directly; bundle an SDL3 built with SDL_DEPS_SHARED" >&2
        exit 1
    fi
    APPDIR=$OUT/AppDir
    rm -rf "$APPDIR"
    cp -a "$ROOT" "$APPDIR"
    install -m 644 "$(readlink -f "$SDL3_LIB")" "$APPDIR/usr/lib/libSDL3.so.0"
    strip --strip-unneeded "$APPDIR/usr/lib/libSDL3.so.0"
    cp "$ROOT/usr/share/applications/$ID.desktop" "$APPDIR/$ID.desktop"
    cp "$ROOT/usr/share/icons/hicolor/256x256/apps/$ID.png" "$APPDIR/$ID.png"
    # AppRun: the launcher, with the bundled SDL3 found first.
    cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE=$(dirname "$(readlink -f "$0")")
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/usr/bin/rayman2-pc-sdl" "$@"
EOF
    chmod 755 "$APPDIR/AppRun"
    install -m 644 "$SRC/recomplauncher.json" "$APPDIR/recomplauncher.json"
}

for target in "$@"; do
    case "$target" in
    deb)
        PKG=$OUT/deb
        rm -rf "$PKG"
        cp -a "$ROOT" "$PKG"
        mkdir -p "$PKG/DEBIAN"
        cat > "$PKG/DEBIAN/control" <<EOF
Package: $ME
Version: $VERSION
Architecture: $DEBARCH
Maintainer: Torisutan <Torisutan@users.noreply.github.com>
Installed-Size: $(du -sk "$ROOT" | cut -f1)
Depends: libc6, libsdl3-0 (>= 3.2)
Suggests: innoextract, libnotify-bin
Section: games
Priority: optional
Homepage: https://github.com/Torisutan/rayman2-pc-sdl
Description: engine for Rayman 2: The Great Escape (no game data)
 A portable build of the Rayman 2 engine, made from a decompilation of the
 PC version, with SDL3, an OpenGL 3.3 and a Vulkan 1.3 renderer. It plays the
 data of your own copy of the game: run "rayman2-pc-sdl --setup" with an installed game
 folder or the GOG offline installer (needs innoextract).
EOF
        dpkg-deb --root-owner-group --build "$PKG" "$OUT/${ME}_${VERSION}_$DEBARCH.deb"
        rm -rf "$PKG"
        ;;
    appimage)
        : "${APPIMAGETOOL:?appimage needs APPIMAGETOOL}" "${APPIMAGE_RUNTIME:?appimage needs APPIMAGE_RUNTIME}"
        make_appdir appimage
        ARCH=$ARCH "$APPIMAGETOOL" --runtime-file "$APPIMAGE_RUNTIME" \
            "$APPDIR" "$OUT/$ME-$VERSION-$ARCH.AppImage"
        rm -rf "$APPDIR"
        ;;
    tarball)
        # the AppImage's folder as a plain folder, for a player or launcher that does not
        # run AppImages; AppRun starts it
        make_appdir tarball
        rm -rf "$OUT/$ME-$VERSION-linux-$ARCH"
        mv "$APPDIR" "$OUT/$ME-$VERSION-linux-$ARCH"
        tar -C "$OUT" -cJf "$OUT/$ME-$VERSION-linux-$ARCH.tar.xz" "$ME-$VERSION-linux-$ARCH"
        rm -rf "$OUT/$ME-$VERSION-linux-$ARCH"
        ;;
    *)
        echo "package.sh: unknown target $target (deb, appimage, tarball)" >&2
        exit 2 ;;
    esac
done
