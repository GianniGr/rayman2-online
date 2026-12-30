#!/bin/sh
# rayman2-pc-sdl: start the engine in the game folder (the retail data of the user's own GOG copy).
#
#   rayman2-pc-sdl                    start the game
#   rayman2-pc-sdl --setup FOLDER     use an installed game folder (holds Data/)
#   rayman2-pc-sdl --setup SETUP.exe  extract the GOG installer (innoextract) into
#                                     $XDG_DATA_HOME/games/Rayman 2 and use that
#   rayman2-pc-sdl --where            print the game folder in use
#
# The game folder is the working directory of the engine (GAM/GAM_userdir.c). It is only read:
# ubi.ini, options and saves go to the user's folders (XDG config and data, DEVIATIONS 21), and the
# renderer module is loaded from beside the engine (DEVIATIONS 22). Game folder, in this order:
# $RAYMAN2_GAME_DIR, the folder --setup recorded, $XDG_DATA_HOME/games/Rayman 2. Without one the
# engine asks for the installed game folder with a folder dialog and records it the same way.
set -eu

ME=rayman2-pc-sdl
CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/$ME"
CONFIG_FILE="$CONFIG_DIR/gamedir"
DEFAULT_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/games/Rayman 2"
# The engine's folder: $R2_LIBDIR, else ../lib/rayman2-pc-sdl from this script
# (/usr/bin -> /usr/lib/rayman2-pc-sdl; in the AppImage $APPDIR/usr/bin -> $APPDIR/usr/lib/...).
HERE=$(dirname "$(readlink -f "$0")")
LIBDIR="${R2_LIBDIR:-$HERE/../lib/$ME}"

say() {
    printf '%s: %s\n' "$ME" "$*" >&2
    if [ ! -t 2 ] && command -v notify-send >/dev/null 2>&1; then
        notify-send "Rayman 2 (rayman2-pc-sdl)" "$*" || true
    fi
}

# A game folder holds the retail Data/ folder (any case).
is_game_dir() {
    [ -d "$1" ] && [ -n "$(find "$1" -maxdepth 1 -type d -iname data -print -quit 2>/dev/null)" ]
}

record() {
    mkdir -p "$CONFIG_DIR"
    printf '%s\n' "$1" > "$CONFIG_FILE"
    say "game folder: $1"
}

setup() {
    src=$1
    if [ -d "$src" ]; then
        src=$(readlink -f "$src")
        is_game_dir "$src" || { say "no Data/ folder in $src"; exit 1; }
        record "$src"
    elif [ -f "$src" ]; then
        command -v innoextract >/dev/null 2>&1 || { say "innoextract is needed to extract $src"; exit 1; }
        if [ -e "$DEFAULT_DIR" ]; then
            say "$DEFAULT_DIR already exists; remove it or use --setup FOLDER"
            exit 1
        fi
        tmp="$DEFAULT_DIR.extract"
        rm -rf "$tmp"
        mkdir -p "$tmp"
        # Only what the engine reads: the retail Data/, the sound driver list DLL/Snd_Cpa.ini and
        # ubi.ini (the first start copies it to the user's folder). The installer lists the empty
        # Options/ and SaveGame/ folders under app/Data/; they join Data/. The Windows exe, its
        # DLLs and the installer's own files stay out.
        innoextract --gog --silent --output-dir "$tmp" \
            --include /Data --include /DLL/Snd_Cpa.ini --include /ubi.ini --include /app/Data "$src"
        if [ -d "$tmp/app/Data" ]; then
            mkdir -p "$tmp/Data"
            cp -R "$tmp/app/Data/." "$tmp/Data/"
            rm -rf "$tmp/app"
        fi
        if ! is_game_dir "$tmp" || [ ! -f "$tmp/DLL/Snd_Cpa.ini" ]; then
            say "no Data/ folder or DLL/Snd_Cpa.ini in what $src holds (left in $tmp)"
            exit 1
        fi
        mv "$tmp" "$DEFAULT_DIR"
        record "$DEFAULT_DIR"
    else
        say "not a folder or a file: $src"
        exit 1
    fi
}

game_dir() {
    if [ -n "${RAYMAN2_GAME_DIR:-}" ]; then
        printf '%s\n' "$RAYMAN2_GAME_DIR"
    elif [ -f "$CONFIG_FILE" ]; then
        head -n 1 "$CONFIG_FILE"
    else
        printf '%s\n' "$DEFAULT_DIR"
    fi
}

case "${1:-}" in
    --setup)
        [ $# -ge 2 ] || { say "--setup needs a game folder or the GOG installer (setup_*.exe)"; exit 2; }
        setup "$2"
        exit 0 ;;
    --where)
        game_dir
        exit 0 ;;
    --help|-h)
        sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'
        exit 0 ;;
esac

GAME=$(game_dir)
if ! is_game_dir "$GAME"; then
    if [ -n "${RAYMAN2_GAME_DIR:-}" ]; then
        say "no game data in \"$GAME\" (RAYMAN2_GAME_DIR)"
        exit 1
    fi
    # No game folder set up yet: the engine asks for it with a folder dialog and records the
    # pick in $CONFIG_FILE, as --setup does (GAM/GAM_gamedir.c).
    exec "$LIBDIR/Rayman2" "$@"
fi
cd "$GAME"
exec "$LIBDIR/Rayman2" "$@"
