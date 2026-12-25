#!/bin/bash
set -eu
cd -- "$(dirname -- "$0")"
/usr/bin/make -s components

session=(HOME="$HOME" PATH=/usr/bin:/bin LANG="${LANG:-C.UTF-8}")
for name in DISPLAY XAUTHORITY DBUS_SESSION_BUS_ADDRESS LC_ALL LC_CTYPE; do
    if [[ -n ${!name:-} ]]; then session+=("$name=${!name}"); fi
done
runtime="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
if [[ $runtime == */snap.* && -d /run/user/$(id -u) ]]; then
    runtime="/run/user/$(id -u)"
fi
session+=(XDG_RUNTIME_DIR="$runtime")

if [[ -n ${DISPLAY:-} ]]; then
    session+=(QT_QPA_PLATFORM=xcb)
elif [[ -n ${WAYLAND_DISPLAY:-} ]]; then
    session+=(QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY="$WAYLAND_DISPLAY")
else
    echo 'Откройте программу из графического рабочего стола Ubuntu.' >&2
    exit 1
fi

exec /usr/bin/env -i "${session[@]}" ./components
