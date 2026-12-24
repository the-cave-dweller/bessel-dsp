#!/bin/sh
# Runs the test of the audio service against a PulseAudio daemon of its own:
# private runtime folder and home, null sinks as the only outputs. Nothing of
# the sound of the machine is touched. PulseAudio refuses to run as root.
#
#   tests/pulse_bench.sh BUILD_DIR [ASSETS]
#
# Exit status: 0 good, 1 a check failed, 77 PulseAudio is not installed.
set -eu
build=$1
assets=${2:-$(dirname "$0")/../data/assets}
for tool in pulseaudio pactl pacat parec; do
    command -v "$tool" >/dev/null || { echo "$tool is not installed"; exit 77; }
done

work=$(mktemp -d)
export HOME="$work/home" XDG_RUNTIME_DIR="$work/run" XDG_CONFIG_HOME="$work/home/.config"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
unset PULSE_SERVER DBUS_SESSION_BUS_ADDRESS DISPLAY WAYLAND_DISPLAY

pulseaudio -n --daemonize=no --exit-idle-time=-1 --disallow-exit --log-target="file:$work/pulse.log" \
    --load="module-native-protocol-unix" \
    --load="module-null-sink sink_name=bench_out rate=48000 channels=2" \
    --load="module-always-sink" &
daemon=$!
finish() {
    kill "$daemon" 2>/dev/null || true
    wait "$daemon" 2>/dev/null || true
    rm -rf "$work"
}
trap finish EXIT

tries=0
until pactl info >/dev/null 2>&1; do
    tries=$((tries + 1))
    if [ "$tries" -gt 100 ]; then
        echo "PulseAudio did not start"
        cat "$work/pulse.log" 2>/dev/null || true
        exit 1
    fi
    sleep 0.1
done
pactl info | grep -i -E "server (name|version)"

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
    echo "--- log of PulseAudio"
    tail -n 60 "$work/pulse.log" 2>/dev/null || true
fi
exit "$status"
