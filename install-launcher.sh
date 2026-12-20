#!/usr/bin/env bash
# Ярлык указывает на собранный файл в проекте. Запуск из меню не открывает терминал.
set -eu
cd -- "$(dirname -- "$0")"
make components
app="$(pwd -P)/run.sh"
apps_dir="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p -- "$apps_dir"
# Экранируем особенности поля Exec, включая пробелы, кавычки и знак процента.
escaped=$(printf '%s' "$app" | sed 's/[\\"$`]/\\&/g;s/\\/\\\\/g;s/%/%%/g')
cat > "$apps_dir/coursework-components.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=Склад комплектующих
Comment=Учёт компьютерных комплектующих и контроль остатков
Exec=/bin/bash "$escaped"
Icon=applications-office
Terminal=false
Categories=Office;
ENTRY
echo 'В меню приложений появился «Склад комплектующих».'
