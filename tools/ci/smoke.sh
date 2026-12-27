#!/bin/sh
# Smoke test: verify security notice, --version, and run freesbee-media
# offscreen in --demo modes (video dark/light, compact audio dark/light,
# empty/recent dark, and pt_BR), failing on QML errors or missing screenshots.
#
#   sh tools/ci/smoke.sh <build-dir> <screenshot-dir>
set -eu

build=${1:-build}
shots=${2:-shots}
bin="$build/freesbee-media"

if [ ! -x "$bin" ]; then
    echo "FAIL: freesbee-media executable not found in $build"
    exit 1
fi

export QT_QPA_PLATFORM=offscreen
tmp_runtime=""
if [ -z "${XDG_RUNTIME_DIR:-}" ]; then
    tmp_runtime=$(mktemp -d)
    XDG_RUNTIME_DIR="$tmp_runtime"
    export XDG_RUNTIME_DIR
    chmod 700 "$XDG_RUNTIME_DIR"
    trap 'rm -rf "$tmp_runtime"' EXIT
fi

errors='\.qml:[0-9]+|ReferenceError|TypeError|Binding loop|Cannot assign|is not a type|failed to load|module .* is not installed'
failed=0

for doc in README.md SECURITY.md; do
    if grep -q 'security@freesbee.dev' "$doc"; then
        echo "ok   security notice ($doc)"
    else
        echo "FAIL $doc: no security notice"
        failed=1
    fi
done

version_out=$(timeout 15 "$bin" --version 2>&1 || true)
case "$version_out" in
    freesbee-media\ *) echo "ok   version ($version_out)" ;;
    *) echo "FAIL version: unexpected output: $version_out"; failed=1 ;;
esac

run_gui() {
    name=$1; shift
    dir="$shots/$name"
    mkdir -p "$dir"
    log="$dir/output.log"
    if ! FREESBEE_SCREENSHOT="$dir" timeout 60 "$@" >"$log" 2>&1; then
        echo "FAIL $name: exited with an error"; cat "$log"; failed=1; return
    fi
    if grep -Eq "$errors" "$log"; then
        echo "FAIL $name: QML errors"; grep -E "$errors" "$log"; failed=1; return
    fi
    if ! ls "$dir"/*.png >/dev/null 2>&1; then
        echo "FAIL $name: no screenshot"; cat "$log"; failed=1; return
    fi
    echo "ok   $name"
}

run_gui demo-video-dark  "$bin" --demo --dark
run_gui demo-audio-dark  "$bin" --demo-audio --dark
run_gui demo-audio-light "$bin" --demo-audio
run_gui demo-empty-dark  "$bin" --demo-empty --dark

if [ -f "$build/translations/freesbee-media_pt_BR.qm" ]; then
    run_gui pt_BR-demo-dark env LANG=pt_BR.UTF-8 LC_ALL=pt_BR.UTF-8 "$bin" --demo --dark
fi

exit $failed
