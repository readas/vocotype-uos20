#!/usr/bin/env bash
set -euo pipefail

DOWNLOAD_MODELS=false
for argument in "$@"; do
  case "$argument" in
    --download-models) DOWNLOAD_MODELS=true ;;
    -h|--help)
      echo "Usage: $0 [--download-models]"
      exit 0
      ;;
    *) echo "Unknown argument: $argument" >&2; exit 2 ;;
  esac
done

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
PROJECT_DIR=$(cd -- "$SCRIPT_DIR/../../.." && pwd)
BUILD_DIR="$PROJECT_DIR/build/uos-user"
RUNTIME_HOME="$HOME/.local/lib/vocotype-streaming"
NATIVE_HOME="$HOME/.local/lib/vocotype-native"
CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/vocotype"
SERVICE_DIR="$HOME/.config/systemd/user"
APPLICATION_DIR="$HOME/.local/share/applications"

if [[ ! -x "$PROJECT_DIR/src/workers/funasr/build/bundle/bin/vocotype-offline-worker" ]]; then
  bash "$PROJECT_DIR/src/workers/funasr/build.sh"
fi
bash "$PROJECT_DIR/src/workers/funasr/audit_bundle.sh" \
  "$PROJECT_DIR/src/workers/funasr/build/bundle"

cmake -S "$PROJECT_DIR/src/core" -B "$BUILD_DIR/core" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build "$BUILD_DIR/core" --parallel "${JOBS:-2}"
cmake -S "$PROJECT_DIR/src/desktop" -B "$BUILD_DIR/desktop" \
  -DCMAKE_BUILD_TYPE=Release -DVOCOTYPE_BUILD_IBUS=OFF \
  -DVOCOTYPE_BUILD_RIME=OFF -DVOCOTYPE_BUILD_UOS_X11=ON \
  -DBUILD_TESTING=OFF
cmake --build "$BUILD_DIR/desktop" --parallel "${JOBS:-2}"

if [[ -z "${XDG_RUNTIME_DIR:-}" && -d "/run/user/$(id -u)" ]]; then
  export XDG_RUNTIME_DIR="/run/user/$(id -u)"
fi
if [[ -z "${DBUS_SESSION_BUS_ADDRESS:-}" &&
      -S "${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/bus" ]]; then
  XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}
  export DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
fi
systemctl --user stop vocotype-uos.service 2>/dev/null || true

install -d "$RUNTIME_HOME/bin" "$RUNTIME_HOME/lib" \
  "$NATIVE_HOME/bin" "$HOME/.local/bin" "$CONFIG_DIR" \
  "$SERVICE_DIR" "$APPLICATION_DIR"
cp -a "$PROJECT_DIR/src/workers/funasr/build/bundle/." "$RUNTIME_HOME/"
install -m755 "$BUILD_DIR/core/vocotype-core" "$RUNTIME_HOME/bin/vocotype-core"
install -m755 "$BUILD_DIR/desktop/vocotype-audio-recorder" \
  "$NATIVE_HOME/bin/vocotype-audio-recorder"
install -m755 "$BUILD_DIR/desktop/vocotype-model-manager" \
  "$NATIVE_HOME/bin/vocotype-model-manager"
install -m755 "$BUILD_DIR/desktop/uos_x11/vocotype-uos-daemon" \
  "$HOME/.local/bin/vocotype-uos-daemon"
install -m644 "$PROJECT_DIR/resources/uos/vocotype-uos.service" \
  "$SERVICE_DIR/vocotype-uos.service"
install -m644 \
  "$PROJECT_DIR/resources/uos/io.github.LeonardNJU.VoCoType.UOS.desktop" \
  "$APPLICATION_DIR/io.github.LeonardNJU.VoCoType.UOS.desktop"
if [[ ! -f "$CONFIG_DIR/uos.json" ]]; then
  install -m600 "$PROJECT_DIR/resources/uos/uos.json" "$CONFIG_DIR/uos.json"
fi
if [[ ! -f "$CONFIG_DIR/config.json" ]]; then
  install -m600 "$PROJECT_DIR/resources/uos/config.json" "$CONFIG_DIR/config.json"
fi

if [[ "$DOWNLOAD_MODELS" == true ]]; then
  "$NATIVE_HOME/bin/vocotype-model-manager" --download --minimal
fi
"$NATIVE_HOME/bin/vocotype-model-manager" --check --minimal

systemctl --user daemon-reload
systemctl --user enable --now vocotype-uos.service
"$HOME/.local/bin/vocotype-uos-daemon" --doctor
echo "VoCoType UOS/X11 installed for $USER. Hold F9 to dictate."
