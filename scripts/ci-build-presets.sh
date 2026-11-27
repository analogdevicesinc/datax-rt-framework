#!/bin/bash
# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Build every workflow preset of the repository, as CI's "Build all presets" job does.
# Presets run JOBS at a time. The VP_PRESETS run on the virtual platform, which allows one run at
# a time, so they run one after another in a lane of their own, next to the others.
# Each preset writes its own log; in GitHub Actions every log is printed in a group once all
# presets are done, elsewhere only the logs of failed presets are.
#
# Usage: ci-build-presets.sh
#
# Environment:
#   JOBS             presets built at once, besides the VP lane (default: 3)
#   PRESET_TIMEOUT   time limit per preset, in timeout(1) syntax (default: 10m)
#   SKIPPED_PRESETS  presets to leave out, whitespace separated
#   VP_PRESETS       presets that run on the virtual platform (default: none)
#   LOG_DIR          directory for the logs (default: build/preset-logs)
#   SUMMARY_FILE     if set, a Markdown summary is written there

set -euo pipefail

ROOT=$(git rev-parse --show-toplevel)
export DATAX_RT_FRAMEWORK_ROOT=${DATAX_RT_FRAMEWORK_ROOT:-$ROOT}
if [[ "$(realpath "$DATAX_RT_FRAMEWORK_ROOT")" != "$ROOT" ]]; then
    echo "Set DATAX_RT_FRAMEWORK_ROOT to this checkout: $ROOT" >&2
    exit 2
fi

JOBS=${JOBS:-3}
PRESET_TIMEOUT=${PRESET_TIMEOUT:-10m}
# Whitespace includes newlines: the workflow lists one preset per line
read -r -d '' -a skipped <<< "${SKIPPED_PRESETS:-}" || true
read -r -d '' -a vp_presets <<< "${VP_PRESETS:-}" || true
LOG_DIR=${LOG_DIR:-$ROOT/build/preset-logs}
rm -rf "$LOG_DIR"
mkdir -p "$LOG_DIR"

contains() {
    local needle=$1 item
    shift
    for item in "$@"; do
        [[ "$item" == "$needle" ]] && return 0
    done
    return 1
}

# Discover the workflow presets of every project directory
dirs=()
presets=()
declare -A seen=()
cd "$ROOT"
for dir in examples/*/ packages/*/examples/*/ packages/*/tests/ packages/*/tests/*/ .; do
    dir=${dir%/}
    [[ -f "$dir/CMakeLists.txt" && -f "$dir/CMakePresets.json" ]] || continue
    while IFS= read -r preset; do
        [[ -n "$preset" ]] || continue
        if contains "$preset" "${skipped[@]}"; then
            echo "::notice::Skipping $preset (see SKIPPED_PRESETS)"
            continue
        fi
        if [[ -n "${seen[$preset]:-}" ]]; then
            # The root project re-lists presets already found under their defining examples/ or
            # packages/ directory; that is expected, not a clash.
            [[ "$dir" == "." ]] && continue
            echo "::error title=Duplicate preset name::$preset is defined in both ${seen[$preset]}" \
                "and $dir; rename one so a failure in either project cannot be masked"
            exit 1
        fi
        seen[$preset]=$dir
        dirs+=("$dir")
        presets+=("$preset")
    done < <(cd "$dir" && cmake --workflow --list-presets \
        | sed -n 's/^[[:space:]]*"\([^"]*\)".*/\1/p')
done

if [[ ${#presets[@]} -eq 0 ]]; then
    echo "::error::No workflow presets found. Check the example, package, and root presets."
    exit 1
fi
echo "Found ${#presets[@]} presets: ${presets[*]}"

vp_lane=()
pool=()
for i in "${!presets[@]}"; do
    if contains "${presets[$i]}" "${vp_presets[@]}"; then vp_lane+=("$i"); else pool+=("$i"); fi
done

# Writes "<exit code> <seconds>" to <preset>.result
run_preset() {
    local dir=${dirs[$1]} preset=${presets[$1]} log="$LOG_DIR/${presets[$1]}.log"
    local start=$SECONDS rc attempt
    for attempt in 1 2; do
        rc=0
        (cd "$ROOT/$dir" && timeout --kill-after=30s "$PRESET_TIMEOUT" \
            cmake --workflow --preset="$preset") > "$log" 2>&1 || rc=$?
        # The Xtensa license server sometimes refuses a checkout under load: retry once
        if [[ $rc -eq 0 || $attempt -eq 2 ]] || ! grep -q "License checkout failed" "$log"; then
            break
        fi
        echo "Retrying $preset after a license checkout failure"
        mv "$log" "$log.attempt1"
    done
    echo "$rc $((SECONDS - start))" > "$LOG_DIR/$preset.result"
    if [[ $rc -eq 0 ]]; then
        echo "✓ $preset ($((SECONDS - start)) s)"
    else
        echo "✗ $preset ($((SECONDS - start)) s)"
    fi
}

run_lane() {
    local i
    for i in "$@"; do run_preset "$i"; done
}

run_pool() {
    local i
    for i in "$@"; do
        while [[ $(jobs -rp | wc -l) -ge $JOBS ]]; do wait -n; done
        run_preset "$i" &
    done
    wait
}

echo "Building ${#pool[@]} presets ${JOBS} at a time, and ${#vp_lane[@]} VP presets in order"
start=$SECONDS
run_lane "${vp_lane[@]}" &
run_pool "${pool[@]}" &
wait
elapsed=$((SECONDS - start))

failed=()
for i in "${!presets[@]}"; do
    preset=${presets[$i]}
    read -r rc seconds < "$LOG_DIR/$preset.result"
    if [[ $rc -ne 0 ]]; then
        failed+=("$preset")
    fi
    if [[ "${GITHUB_ACTIONS:-}" == "true" ]]; then
        echo "::group::$preset (${dirs[$i]}, $seconds s)"
        cat "$LOG_DIR/$preset.log"
        echo "::endgroup::"
    elif [[ $rc -ne 0 ]]; then
        echo "=== $preset (${dirs[$i]}): last lines of $LOG_DIR/$preset.log"
        tail -n 50 "$LOG_DIR/$preset.log"
    fi
    if [[ $rc -eq 124 || $rc -eq 137 ]]; then
        echo "::error title=Preset timed out::$preset (${dirs[$i]}) exceeded $PRESET_TIMEOUT"
    fi
    if [[ $rc -ne 0 ]]; then
        echo "::error title=Preset failed::$preset (${dirs[$i]})"
    fi
done

if [[ -n "${SUMMARY_FILE:-}" ]]; then
    {
        echo "## Preset build summary"
        echo "- Presets: ${#presets[@]}, built in $elapsed s"
        echo "- Excluded presets: ${skipped[*]:-none}"
        if [[ ${#failed[@]} -gt 0 ]]; then
            echo "- Failed presets (${#failed[@]}): ${failed[*]}"
        else
            echo "- Result: all presets passed"
        fi
        echo ""
        echo "| Preset | Directory | Time | Result |"
        echo "|---|---|---|---|"
        for i in "${!presets[@]}"; do
            read -r rc seconds < "$LOG_DIR/${presets[$i]}.result"
            echo "| ${presets[$i]} | ${dirs[$i]} | $seconds s | $([[ $rc -eq 0 ]] && echo ok || echo "failed ($rc)") |"
        done
    } > "$SUMMARY_FILE"
fi

if [[ ${#failed[@]} -gt 0 ]]; then
    echo "Failed presets (${#failed[@]}/${#presets[@]}): ${failed[*]}"
    exit 1
fi
echo "All ${#presets[@]} presets built successfully in $elapsed s."
