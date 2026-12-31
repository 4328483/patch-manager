#!/bin/sh
# Installs or updates patch管理器 from an unpacked release package. Runs on the car, as root:
#
#   sh patch-manager-0.1.0/install.sh
#   sh patch-manager-0.1.0/install.sh --no-start
#
# Keeps existing settings under /var/wany/patchmanager (e.g. sidebar.collapsed).
# After installing, starts the app and registers the menu icon by default; --no-start skips both.
set -eu

AUTO_START=1
for arg in "$@"; do
    case "$arg" in
        --no-start) AUTO_START=0 ;;
        *) echo "ERROR: unknown option: $arg" >&2; exit 1 ;;
    esac
done

SRC="$(cd "$(dirname "$0")" && pwd)"
DEST="${DEST:-/var/wany/patchmanager}"
STAGE="$DEST/incoming"

die() { echo "ERROR: $*" >&2; exit 1; }

[ "$(id -u)" = 0 ] || die "run this as root on the car."
[ "$(uname -m)" = x86_64 ] || die "this is not a Tesla MCU (AMD) x86_64 system (found $(uname -m))."
[ "$DEST" != /var/wany/patchmanager ] || [ -d /usr/tesla/UI ] || die "run this on the car, not on your computer."

cd "$SRC"
sha256sum -c SHA256SUMS >/dev/null || die "the package is damaged; download and copy it again."

umask 022
mkdir -p "$DEST"
rm -rf "$STAGE"
mkdir "$STAGE"
trap 'rm -rf "$STAGE"' EXIT
cp -R bin scripts webapp SHA256SUMS "$STAGE/"
cd "$STAGE"
sha256sum -c SHA256SUMS >/dev/null || die "copying to $DEST failed; is the disk full?"

mkdir -p "$DEST/bin" "$DEST/scripts" "$DEST/webapp/tesla.patchmanager"
chmod 644 bin/* scripts/* webapp/tesla.patchmanager/*
for f in bin/* scripts/* webapp/tesla.patchmanager/*; do mv -f "$f" "$DEST/$f"; done

echo "Installed to $DEST."

if [ "$DEST" = /var/wany/patchmanager ] && [ "$AUTO_START" = 1 ]; then
    echo "Starting the app..."
    sh "$DEST/scripts/start.sh"
    echo "Registering the menu icon (screen goes black for ~10 s, Park only)..."
    sh "$DEST/scripts/registerIcon.sh"
else
    echo "Start the app:"
    echo "  sh $DEST/scripts/start.sh"
    echo "First time only (or after a car reboot), register the menu icon (screen goes black for ~10 s, Park only):"
    echo "  sh $DEST/scripts/registerIcon.sh"
fi
