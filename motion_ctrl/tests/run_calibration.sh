#!/bin/sh
# Host simulation only. Pass the Android worktree root to also test the Java/C exchange.
set -eu
if [ "$#" -gt 0 ]; then android=$(cd "$1" && pwd); fi
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for opt in 0 2; do
    set -- -std=c11 -Wall -Wextra -Werror "-O$opt" -g -fno-omit-frame-pointer \
        -fsanitize=address,undefined -fno-sanitize-recover=all -Itorque_draft
    echo "Host -O$opt ASan + UBSan"
    cc "$@" -DTORQUE_TEST torque_draft/torque.c -lm -o "$out/torque"
    "$out/torque"
    cc "$@" -Wno-int-to-pointer-cast tests/test_pressure_fit.c src/calibration.c \
        src/calibration_store.c torque_draft/torque.c -lm -o "$out/pressure"
    "$out/pressure"
    cc "$@" -DCAL_TEST tests/test_calibration.c src/calibration.c src/calibration_store.c \
        -o "$out/store"
    "$out/store"
    cc "$@" -DCAL_TEST -Wno-int-to-pointer-cast tests/calibration_bridge.c \
        src/calibration.c src/calibration_store.c torque_draft/torque.c -lm -o "$out/bridge"
    "$out/bridge" </dev/null
    if [ -n "${android:-}" ]; then
        src="$android/app/src/main/java/com/hndl/ui/activity"
        javac --release 8 -encoding UTF-8 -Xlint:all -Werror -classpath "$out" -d "$out" \
            "$src/StructureTemplate.java" "$src/ModelLink.java" "$src/CalibrationLink.java" "$src/CalibrationFit.java" \
            "$android/tests/calibration/CalibrationIntegration.java"
        java -ea -cp "$out" com.hndl.ui.activity.CalibrationIntegration "$out/bridge"
    else
        echo 'Java integration skipped (no Android worktree argument)'
    fi
done
