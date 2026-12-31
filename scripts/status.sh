#!/bin/sh
# On the car, as root; changes nothing. What the app relies on and could not be checked at the desk.
PATH=$PATH:/sbin:/usr/sbin:/usr/local/bin:/usr/bin:/bin; export PATH
H=/var/wany/patchmanager
R=/run/wany/patchmanager
echo "== firmware / GUI"
for f in /usr/tesla/UI/assets/videos/vehicle-intro.mp4 /usr/tesla/UI/lib/libQtCarGUI.so.1.0.0; do
    ls -l "$f" 2>/dev/null || echo "missing: $f"
done
cat /etc/tesla/version 2>/dev/null || true
echo "== installed package"; ls -l "$H" "$H/bin" "$H/webapp/tesla.patchmanager" 2>/dev/null
echo "== run dir (binaries must be executable here, /home is noexec)"
ls -l "$R" 2>/dev/null; [ -S "$R/shell.sock" ] && echo "socket present" || echo "socket missing"
echo "== daemon"
if [ -f "$R/pid" ]; then p=$(cat "$R/pid"); ps w | grep -E "^ *$p |patchmanagerd" | grep -v grep; else echo "not running"; fi
echo "== log"; tail -15 "$R/log" 2>/dev/null
echo "== webapp icon"; ls -l /usr/tesla/UI/assets/web-apps/tesla.patchmanager 2>/dev/null || echo "not registered"
echo "== DISPLAY"; ls -l /tmp/.X11-unix 2>/dev/null; ls -l /home/tesla/.Xauthority 2>/dev/null
