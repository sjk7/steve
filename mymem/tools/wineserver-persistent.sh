#!/bin/sh
# Keep one wineserver running for the msvc-wine prefix, persistently.
#
#   tools/wineserver-persistent.sh start    load the LaunchAgent (runs at login)
#   tools/wineserver-persistent.sh stop     unload it
#   tools/wineserver-persistent.sh status   is a server up, and is the agent loaded
#
# Why this exists: when no wineserver is running, several Wine programs
# starting at once (ninja running cl.exe in parallel, or ctest -j) can
# deadlock while they race to start one. The msvc-wine toolchain wrappers
# call ensure-wineserver, which does this under a lock - but that is a cold
# start on every session until something is left running for good.
#
# The command is the wineserver BINARY, not "wine wineserver": wine treats a
# bare name as a Windows program and fails with "File not found".
set -eu

wine_dir=${WINE_DIR:-$HOME/wine-install}
prefix=${MYMEM_WINE_PREFIX:-$HOME/msvc/wine-prefix}
label=com.mymem.wineserver
plist=$HOME/Library/LaunchAgents/$label.plist

[ -x "$wine_dir/bin/wineserver" ] || {
    echo "no wineserver at $wine_dir/bin/wineserver (set WINE_DIR)" >&2
    exit 2
}

write_plist() {
    cat >"$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key><string>$label</string>
    <key>ProgramArguments</key>
    <array>
        <string>$wine_dir/bin/wineserver</string>
        <string>-p</string>
    </array>
    <key>EnvironmentVariables</key>
    <dict>
        <key>WINEPREFIX</key><string>$prefix</string>
        <key>WINEDLLOVERRIDES</key><string>mscoree,mshtml=</string>
        <key>WINEDEBUG</key><string>-all</string>
        <key>PATH</key><string>$wine_dir/bin:/usr/local/bin:/usr/bin:/bin</string>
    </dict>
    <key>RunAtLoad</key><true/>
    <key>KeepAlive</key><true/>
    <!-- A server that finds no live client exits; without a throttle
         launchd restarts it in a tight loop. -->
    <key>ThrottleInterval</key><integer>10</integer>
    <key>ProcessType</key><string>Background</string>
    <key>StandardErrorPath</key><string>/tmp/wineserver-agent.err</string>
    <key>StandardOutPath</key><string>/tmp/wineserver-agent.out</string>
</dict>
</plist>
PLIST
}

do_start() {
    mkdir -p "$(dirname "$plist")"
    write_plist
    plutil -lint "$plist" >/dev/null
    launchctl bootout "gui/$(id -u)" "$plist" 2>/dev/null || true
    launchctl bootstrap "gui/$(id -u)" "$plist"
    # RunAtLoad starts it; wait for the server to answer.
    i=0
    while [ "$i" -lt 30 ]; do
        pgrep -qx wineserver && break
        i=$((i + 1))
        sleep 1
    done
    pgrep -qx wineserver || {
        echo "wineserver did not start; see /tmp/wineserver-agent.err" >&2
        exit 1
    }
    echo "wineserver running (pid $(pgrep -x wineserver | head -1)), agent $label loaded"
}

do_stop() {
    launchctl bootout "gui/$(id -u)" "$plist" 2>/dev/null || true
    rm -f "$plist"
    echo "agent $label unloaded; a running server is left alone"
}

do_status() {
    if pgrep -qx wineserver; then
        echo "wineserver: running (pid $(pgrep -x wineserver | head -1), prefix $prefix)"
    else
        echo "wineserver: NOT running"
    fi
    if launchctl list 2>/dev/null | grep -q "$label"; then
        echo "agent: loaded ($label)"
    else
        echo "agent: not loaded"
    fi
}

case "${1:-status}" in
start) do_start ;;
stop) do_stop ;;
status) do_status ;;
*)
    echo "usage: $0 {start|stop|status}" >&2
    exit 2
    ;;
esac
