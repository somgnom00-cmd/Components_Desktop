#!/usr/bin/env bash
# Запуск окна Qt в Docker Engine с локальным X11/XWayland.
set -euo pipefail

cd -- "$(dirname -- "$0")"
project_dir=$(pwd -P)
image=components-desktop:coursework

if ! command -v docker >/dev/null || ! docker info >/dev/null 2>&1; then
    echo 'Нужен запущенный Docker Engine с доступом у текущего пользователя.' >&2
    exit 1
fi
if [[ $(id -u) == 0 ]]; then
    echo 'Запустите сценарий как обычный пользователь, без sudo.' >&2
    exit 1
fi
if ! command -v xauth >/dev/null; then
    echo 'Установите xauth: sudo apt install xauth' >&2
    exit 1
fi
if [[ ! "${DISPLAY:-}" =~ ^(:|unix:|unix/:)[0-9]+(\.[0-9]+)?$ ]]; then
    echo 'Нужен локальный сеанс X11 или XWayland (DISPLAY=:0, например).' >&2
    exit 1
fi
# Изолированный контейнер использует сокет локального графического сеанса.
display_tail=${DISPLAY##*:}
display_number=${display_tail%%.*}
if [[ ! -S "/tmp/.X11-unix/X$display_number" ]]; then
    echo 'Не найден сокет X11. Откройте графический сеанс Ubuntu.' >&2
    exit 1
fi

if [[ -L data || ( -e data && ! -d data ) ]]; then
    echo 'data должна быть обычной папкой, а не символической ссылкой.' >&2
    exit 1
fi
mkdir -p -m 700 data
if [[ ! -O data || ! -w data ]]; then
    echo 'Папка data должна принадлежать текущему пользователю и разрешать запись.' >&2
    exit 1
fi

# Повторная сборка после изменения исходников: bash docker-run.sh --build
if [[ ${1:-} == --build ]] || ! docker image inspect "$image" >/dev/null 2>&1; then
    echo "Сборка образа $image..."
    docker build -t "$image" .
fi

# Копируем только cookie выбранного дисплея; не отключаем контроль доступа X11.
umask 077
auth_dir=$(mktemp -d)
trap 'rm -rf -- "$auth_dir"' EXIT
auth_file="$auth_dir/Xauthority"
: > "$auth_file"
# FamilyWild позволяет использовать cookie с иным именем хоста контейнера.
cookie=$(xauth nlist "$DISPLAY")
if [[ -z "$cookie" ]]; then
    echo 'Не удалось получить авторизацию X11. Проверьте DISPLAY и XAUTHORITY.' >&2
    exit 1
fi
printf '%s\n' "$cookie" | sed 's/^..../ffff/' | xauth -f "$auth_file" nmerge -
unset cookie

docker run --rm --init \
    --user "$(id -u):$(id -g)" \
    --network none \
    --cap-drop ALL \
    --security-opt no-new-privileges \
    --read-only \
    --tmpfs /tmp:rw,nosuid,nodev,mode=1777 \
    --env "DISPLAY=:$display_tail" \
    --env XAUTHORITY=/run/components.Xauthority \
    --mount "type=bind,source=/tmp/.X11-unix,target=/tmp/.X11-unix,readonly" \
    --mount "type=bind,source=$auth_file,target=/run/components.Xauthority,readonly" \
    --mount "type=bind,source=$project_dir/data,target=/opt/components/data" \
    "$image"
