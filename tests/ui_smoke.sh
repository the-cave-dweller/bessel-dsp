#!/bin/sh
# Opens every screen of the installed program on a private X server, with a
# private home and no sound server, and looks for a crash or a complaint of
# the toolkit. It catches what a compiler cannot: a QML type or property that
# the Qt of this system does not have, a widget used wrong.
#
#   tests/ui_smoke.sh gtk|qt
#
# Needs xvfb-run and dbus-run-session. Exit status: 0 good, 1 a screen failed.
set -u
ui=${1:?gtk or qt}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export HOME="$work/home" XDG_RUNTIME_DIR="$work/run"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
unset WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
export PULSE_SERVER=unix:/nonexistent/native
export GDK_BACKEND=x11 GSK_RENDERER=cairo GTK_A11Y=none GDK_DEBUG=no-portals
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software QT_ACCESSIBILITY=0 QT_FORCE_STDERR_LOGGING=1

screens="main settings settings:audio settings:appearance settings:profiles settings:backup settings:misc
 settings:troubleshooting settings:about apps library:Presets library:DDC library:Convolver library:Liveprog
 params graphic parametric autoeq editor:stereowide.eel"
if [ "$ui" = qt ]; then
    # every-file: each QML file through the compiler, also the ones no screen here loads.
    screens="$screens bands:eq_bands bands:compander_response profiles headphones every-file"
    complaint='qrc:/|ReferenceError|TypeError|is not a type|unavailable|Cannot assign|QQmlApplicationEngine failed'
else
    complaint='CRITICAL'
fi

status=0
for screen in $screens; do
    log="$work/$(printf %s "$screen" | tr ':/' '__').log"
    open=$screen
    [ "$screen" = main ] && open=
    JAMESDSP_OPEN=$open xvfb-run -a -s "-screen 0 360x720x24" dbus-run-session -- sh -c '
        jamesdsp-mobile & app=$!
        sleep 4
        jamesdsp-mobile --status >/dev/null 2>&1
        jamesdsp-mobile --quit
        wait $app' > "$log" 2>&1
    code=$?
    if [ "$code" != 0 ] || grep -q -E "$complaint" "$log"; then
        echo "FAIL $screen (exit $code)"
        grep -E "$complaint" "$log" | head -8 | cut -c1-300
        [ "$code" != 0 ] && tail -n 5 "$log" | cut -c1-300
        status=1
    else
        echo "ok   $screen"
    fi
done
exit "$status"
