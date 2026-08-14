#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
OUT=${1:-"$ROOT/dist/packages"}
. "$ROOT/packaging/scripts/package-common.sh"

VERSION=$(vocotype_version "$ROOT")
DEBIAN_VERSION=$(vocotype_version_field "$VERSION" debian)
PACKAGE_NAME=$(vocotype_flavor_field uos package_name)
BUNDLE=${VOCOTYPE_STREAMING_BUNDLE_DIR:-"$ROOT/src/workers/funasr/build/bundle"}
[[ -x "$BUNDLE/bin/vocotype-offline-worker" && -x "$BUNDLE/bin/vocotype-streaming-worker" ]] || {
  echo "Complete native ASR bundle is required: $BUNDLE" >&2
  exit 1
}
command -v dpkg-buildpackage >/dev/null 2>&1 || { echo "dpkg-buildpackage is required" >&2; exit 127; }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
src="$work/vocotype-uos20-$VERSION"
mkdir -p "$src" "$OUT"
tar -C "$ROOT" --exclude=.git --exclude=build --exclude=dist \
  --exclude=src/workers/funasr/build -cf - . | tar -C "$src" -xf -
mkdir -p "$src/src/workers/funasr/build/bundle"
cp -a "$BUNDLE/." "$src/src/workers/funasr/build/bundle/"
cp -a "$src/packaging/debian" "$src/debian"
"$src/packaging/scripts/render-package-metadata.sh" \
  --format debian --flavor uos \
  --template "$src/packaging/debian/control" --output "$src/debian/control"
sed -i "1s/([^)]*)/($DEBIAN_VERSION-1uos1)/" "$src/debian/changelog"
(
  cd "$src"
  PACKAGE_NAME="$PACKAGE_NAME" PACKAGE_FLAVOR=uos dpkg-buildpackage -us -uc -b
)
find "$work" -maxdepth 1 -type f \( -name '*.deb' -o -name '*.changes' -o -name '*.buildinfo' \) -exec cp -f {} "$OUT/" \;
echo "UOS worktree DEB artifacts written to $OUT"
