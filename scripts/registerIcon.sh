#!/bin/sh
# On the car, as root: puts the icon into the app menu. The menu is only read when QtCar starts, so the
# centre screen goes black for some 10 s unless --no-restart is given.
set -eu
APP=/var/wany/patchmanager/webapp/tesla.patchmanager
TARGET=/usr/tesla/UI/assets/web-apps
if ! grep -q " $TARGET " /proc/mounts; then
    S=/run/wany/web-apps
    rm -rf /run/wany/web-apps; mkdir -p $S
    cp -a $TARGET/. $S/
    mount --bind $S $TARGET
fi
rm -rf /usr/tesla/UI/assets/web-apps/tesla.patchmanager
cp -a "$APP" $TARGET/tesla.patchmanager
chmod -R a+rX $TARGET/tesla.patchmanager
echo "[patch-manager] icon registered"
[ "${1:-}" = --no-restart ] && exit 0
sv restart /service/qtcar >/dev/null; sleep 10
pidof QtCar >/dev/null && echo "[patch-manager] the screen is back" || { echo "[patch-manager] QtCar did not come back" >&2; exit 1; }
