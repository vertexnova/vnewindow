#!/usr/bin/env bash
# Gives example_06_clipboard_icon the VertexNova icon in docks that take icons from .desktop files
# (GNOME). Writes two files under ${XDG_DATA_HOME:-~/.local/share}; --remove deletes them.
set -euo pipefail

name=example_06_clipboard_icon  # the window's class on X11 and app_id on Wayland
data="${XDG_DATA_HOME:-$HOME/.local/share}"
entry="$data/applications/$name.desktop"
icon="$data/icons/hicolor/scalable/apps/$name.svg"

if [[ "${1:-}" == "--remove" ]]; then
    rm -f -- "$entry" "$icon"
    echo "removed $entry and $icon"
    exit 0
fi
if [[ $# -ne 1 || ! -x "$1" ]]; then
    echo "usage: $0 <path-to-$name> | --remove" >&2
    exit 1
fi

binary="$(cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")"
mkdir -p -- "$(dirname -- "$entry")" "$(dirname -- "$icon")"
cp -- "$(dirname -- "${BASH_SOURCE[0]}")/vertexnova_icon.svg" "$icon"
cat > "$entry" <<ENTRY
[Desktop Entry]
Type=Application
Name=VneWindow Clipboard and Icon
Exec="$binary"
Icon=$icon
StartupWMClass=$name
Categories=Development;
ENTRY
echo "installed $entry"
