#!/usr/bin/env bash
set -euo pipefail

PURGE=false
[[ ${1:-} == --purge-user-data ]] && PURGE=true
if [[ $# -gt 0 && ${1:-} != --purge-user-data ]]; then
  echo "Usage: $0 [--purge-user-data]" >&2
  exit 2
fi

if [[ -z "${XDG_RUNTIME_DIR:-}" && -d "/run/user/$(id -u)" ]]; then
  export XDG_RUNTIME_DIR="/run/user/$(id -u)"
fi
if [[ -z "${DBUS_SESSION_BUS_ADDRESS:-}" &&
      -S "${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/bus" ]]; then
  XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}
  export DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
fi
systemctl --user disable --now vocotype-uos.service 2>/dev/null || true

rm -f "$HOME/.local/bin/vocotype-uos-daemon" \
  "$HOME/.config/systemd/user/vocotype-uos.service" \
  "$HOME/.local/share/applications/io.github.LeonardNJU.VoCoType.UOS.desktop" \
  "$HOME/.local/lib/vocotype-native/bin/vocotype-audio-recorder" \
  "$HOME/.local/lib/vocotype-native/bin/vocotype-model-manager" \
  "$HOME/.local/lib/vocotype-streaming/bin/vocotype-core" \
  "$HOME/.local/lib/vocotype-streaming/bin/vocotype-offline-worker" \
  "$HOME/.local/lib/vocotype-streaming/bin/vocotype-streaming-worker"
systemctl --user daemon-reload

if [[ "$PURGE" == true ]]; then
  echo "This will remove $HOME/.config/vocotype and $HOME/.cache/modelscope/hub/models/iic."
  read -r -p "Type PURGE to continue: " confirmation
  [[ "$confirmation" == PURGE ]] || { echo "Purge cancelled."; exit 1; }
  rm -rf "$HOME/.config/vocotype" \
    "$HOME/.cache/modelscope/hub/models/iic"
fi
echo "VoCoType UOS/X11 removed. Configuration and models were preserved unless purged."
