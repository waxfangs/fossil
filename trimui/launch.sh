#!/bin/sh
# FOSSIL on the stock TrimUI system (Brick Pro). Everything it writes stays in this folder.
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR" || exit 1
export LD_LIBRARY_PATH="$DIR/lib:/usr/trimui/lib:/usr/lib:$LD_LIBRARY_PATH"
export HOME="$DIR"
chmod +x ./fossil 2>/dev/null
for l in fossil-log launch-log; do [ -f $l.txt ] && mv -f $l.txt $l-last-time.txt; done
# another app already knows this pad's buttons? Borrow them.
for app in RASTER SCANNER SPECIMEN SKIFF GRAFT; do
    [ ! -f pad.cfg ] && [ -f "../$app/pad.cfg" ] && cp "../$app/pad.cfg" pad.cfg
done
# the USB camera's driver, if this system keeps it as a separate file
[ -d /sys/module/uvcvideo ] || modprobe uvcvideo >/dev/null 2>&1
{
    echo "=== FOSSIL $(date)"; uname -a
    grep -E "MemTotal|MemAvailable" /proc/meminfo
    ls -l /dev/video* 2>&1
} > launch-log.txt 2>&1
./fossil >> launch-log.txt 2>&1
echo "=== exit $?" >> launch-log.txt
dmesg 2>/dev/null | grep -iE "usb|uvc|oom|killed" | tail -n 40 >> launch-log.txt
sync
