#!/usr/bin/env bash
set -euo pipefail
project_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
install_prefix="$HOME/.local"
desktop_entry="$install_prefix/share/applications/io.github.markleaf.Markleaf.desktop"

printf 'Installing Markleaf for %s in %s\n' "$(id -un)" "$install_prefix"
printf 'COMMAND: cmake --install %s/build --prefix %s --strip\n' "$project_root" "$install_prefix"
cmake --install "$project_root/build" --prefix "$install_prefix" --strip

# Absolute executable and icon paths also work when the desktop's PATH is minimal.
printf -v desktop_command '"%s/bin/markleaf" %%F' "$install_prefix"
desktop-file-edit --set-key=Exec --set-value="$desktop_command" "$desktop_entry"
desktop-file-edit --set-key=TryExec --set-value="$install_prefix/bin/markleaf" "$desktop_entry"
desktop-file-edit --set-key=Icon --set-value="$install_prefix/share/icons/hicolor/scalable/apps/markleaf.svg" "$desktop_entry"
desktop-file-validate "$desktop_entry"
update-desktop-database "$install_prefix/share/applications"

desktop_dir="$HOME/Desktop"
if command -v xdg-user-dir >/dev/null 2>&1; then desktop_dir=$(xdg-user-dir DESKTOP); fi
if [[ -d "$desktop_dir" && ! -e "$desktop_dir/Markleaf.desktop" ]]; then
    install -m 0755 "$desktop_entry" "$desktop_dir/Markleaf.desktop"
    printf 'Desktop shortcut: %s/Markleaf.desktop\n' "$desktop_dir"
fi
printf 'Application menu: Markleaf (Development)\n'
stat --printf='INSTALLED BINARY: %n | %s bytes\n' "$install_prefix/bin/markleaf"
sha256sum -- "$install_prefix/bin/markleaf"
