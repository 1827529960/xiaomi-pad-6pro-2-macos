#!/bin/sh
# On the tablet, in macOS's Terminal: what the battery gives, what the charger brings, and what is busy, every five seconds. No root.
# The battery's figure is negative while it runs down, positive while it charges.
while :; do
    sysctl -n kern.unixnu_charger_diag | awk '
        function of(name,  i, at) {for (i = 1; i <= NF; ++i) {at = index($i, "="); if (substr($i, 1, at - 1) == name) return substr($i, at + 1)} return 0}
        /^battery:/ {pct = of("pct"); battery = of("mv") * of("ma") / 1e6; warm = of("temp") / 100}
        /^charger:/ {usb = of("mv") * of("ma") / 1e6}
        END {printf "%d%%  battery %+.1f W  USB %.1f W  %.0f C", pct, battery, usb, warm}'
    ps -A -r -o %cpu=,comm= | awk 'NR <= 4 {use = $1; sub(/^ *[0-9.]+ +/, ""); sub(/.*\//, ""); printf "  %s %d%%", $0, use} END {print ""}'
    sleep "${1:-5}"
done
