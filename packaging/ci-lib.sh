# Shared by packaging/*/ci.sh, which run as root in a container of the distro
# with the checkout in /src.
set -eu
src=/src
user=builder
home=/home/$user
tree=$home/jamesdsp
out=$src/out/$distro

step() { printf '\n==== %s\n' "$*"; }

as_user() { su "$user" -s /bin/sh -c "cd '$tree' && $1"; }

# abuild and makepkg refuse to run as root. The build user gets a copy, so the
# checkout of the runner keeps its owner.
copy_tree() {
    rm -rf "$out"
    mkdir -p "$out"
    cp -a "$src" "$tree"
    rm -rf "$tree/out"
    chown -R "$user" "$tree"
}

list_packages() {
    step "Packages"
    [ "$(ls "$out" | wc -l)" = 2 ] || { ls -l "$out"; echo "FAIL expected two packages"; exit 1; }
    (cd "$out" && wc -c ./*)
}

# With the toolkits of the build still there, a dependency missing in the
# packages would go unnoticed.
no_toolkits() {
    if ls /usr/lib*/libgtk-4.so* /usr/lib*/libQt6Core.so* 2>/dev/null; then
        echo "FAIL GTK or Qt is still installed"; exit 1
    fi
    echo "neither GTK nor Qt is installed"
}

check_program() {
    jamesdsp-mobile --version
    jamesdsp-mobile --benchmark
}

# A check that fails is remembered, so that one run shows all of them.
failed=
try() {
    name=$1
    shift
    step "$name"
    if "$@"; then echo "==== passed: $name"; else echo "==== FAILED: $name"; failed="$failed [$name]"; fi
}

finish() {
    step "Result"
    [ -z "$failed" ] || { echo "FAILED:$failed"; exit 1; }
    echo "all good"
}
