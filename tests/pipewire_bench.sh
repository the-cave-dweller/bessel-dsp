#!/bin/sh
# Runs the test of the audio service against a PipeWire of its own, with
# WirePlumber and pipewire-pulse: private runtime folder, home and D-Bus
# session, a null sink as the only output. WirePlumber is told to look for no
# hardware, so nothing of the sound of the machine is touched.
#
#   tests/pipewire_bench.sh BUILD_DIR [ASSETS]
#
# Exit status: 0 good, 1 a check failed, 77 PipeWire is not installed.
set -eu
build=$1
assets=${2:-$(dirname "$0")/../data/assets}
for tool in pipewire wireplumber pipewire-pulse pw-cli pactl pacat parec dbus-run-session; do
    command -v "$tool" >/dev/null || { echo "$tool is not installed"; exit 77; }
done
trap 'exit 1' INT TERM

# First pass: the private folders, then this script again inside a D-Bus
# session of its own.
if [ -z "${JDSP_BENCH_WORK:-}" ]; then
    # WirePlumber 0.4 does not read the file below and would take the sound cards.
    case $(wireplumber --version) in
    *"libwireplumber 0.4"*) echo "WirePlumber 0.5 or newer is not installed"; exit 77 ;;
    esac
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    export HOME="$work/home" XDG_RUNTIME_DIR="$work/run" XDG_CONFIG_HOME="$work/home/.config"
    mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME/wireplumber/wireplumber.conf.d"
    chmod 700 "$XDG_RUNTIME_DIR"
    cat >"$XDG_CONFIG_HOME/wireplumber/wireplumber.conf.d/90-bench.conf" <<'EOF'
wireplumber.profiles = {
  main = {
    monitor.alsa = disabled
    monitor.alsa-midi = disabled
    monitor.bluez = disabled
    monitor.bluez-midi = disabled
    monitor.libcamera = disabled
    monitor.v4l2 = disabled
    support.reserve-device = disabled
  }
}
EOF
    unset PULSE_RUNTIME_PATH PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR PIPEWIRE_CONFIG_DIR WIREPLUMBER_CONFIG_DIR
    unset XDG_STATE_HOME XDG_DATA_HOME XDG_CACHE_HOME DBUS_SESSION_BUS_ADDRESS DISPLAY WAYLAND_DISPLAY
    # Named outright, so no client starts a PulseAudio while the server is not up.
    export PULSE_SERVER="unix:$XDG_RUNTIME_DIR/pulse/native"
    status=0
    JDSP_BENCH_WORK="$work" dbus-run-session -- sh "$0" "$build" "$assets" || status=1
    exit "$status"
fi

work=$JDSP_BENCH_WORK
daemons= # the newest first: they are stopped in that order
finish() {
    for pid in $daemons; do
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    done
}
trap finish EXIT

start() {
    "$1" >"$work/$1.log" 2>&1 &
    daemons="$! $daemons"
}
logs() {
    for name in pipewire wireplumber pipewire-pulse; do
        echo "--- log of $name"
        tail -n 60 "$work/$name.log" 2>/dev/null || true
    done
}
# Runs a command until it succeeds, for ten seconds at most.
await() {
    complaint=$1
    shift
    tries=0
    until "$@" >/dev/null 2>&1; do
        tries=$((tries + 1))
        if [ "$tries" -gt 100 ]; then
            echo "$complaint"
            logs
            exit 1
        fi
        sleep 0.1
    done
}
# WirePlumber publishes this once it manages the graph.
managed() {
    pw-cli ls Metadata | grep -q 'metadata.name = "default"'
}
output_is_default() {
    pactl set-default-sink bench_out && [ "$(pactl get-default-sink)" = bench_out ]
}

start pipewire
await "PipeWire did not start" test -S "$XDG_RUNTIME_DIR/pipewire-0"
start wireplumber
await "WirePlumber did not start" managed
start pipewire-pulse
await "pipewire-pulse did not start" pactl info

info=$(LC_ALL=C pactl info)
printf '%s\n' "$info" | grep -i -E "server (name|version)"
wireplumber --version | tail -n 1
case $info in
*"Server Name: PulseAudio (on PipeWire "*) ;;
*) echo "FAIL the server is not PipeWire"; logs; exit 1 ;;
esac

pactl load-module module-null-sink sink_name=bench_out rate=48000 channels=2 >/dev/null
await "bench_out did not become the default sink" output_is_default

status=0
for latency in 0 1 2; do
    echo "--- buffer $latency"
    "$build/tests/pulse_test" run "$assets" "$latency" || status=1
done
left=$(pactl list short sinks | grep -c -E "jdsp_test_sink|bessel_dsp_sink" || true)
if [ "$left" != "0" ]; then
    echo "FAIL the virtual sink was left behind"
    status=1
fi
if [ "$status" != "0" ]; then
    echo "--- sinks"
    pactl list short sinks || true
    echo "--- sink inputs"
    pactl list short sink-inputs || true
    echo "--- nodes"
    pw-cli ls Node | grep -E "id [0-9]+|node\.name|media\.class" || true
    logs
fi
exit "$status"
