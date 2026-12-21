#!/usr/bin/env bash
# Build and run MakeEventHeaders on the merged raw lists (TargetReco/ListDir/RawMerged_run_XXXXXXX.list).
# One output per run: ${OUTPUT_DIR}/EventHeaders_run_XXXXXXX.root (existing outputs are skipped).
# The job is limited by the NFS / 1 Gbit link, not by CPU: few parallel jobs (default 3) are enough.
#
#   bash runEventHeaders.sh --build-only
#   bash runEventHeaders.sh [-j 3] [-n N] [run ...]     (no run given = all the lists in LIST_DIR)
set -euo pipefail

HDR_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
FW_DIR="$(cd -- "${HDR_DIR}/.." && pwd)"
PADMEROOT_DIR="${FW_DIR}/PadmeRoot"
LIST_DIR="${HDR_LIST_DIR:-${FW_DIR}/TargetReco/ListDir}"
OUTPUT_DIR="${HDR_OUTPUT_DIR:-/data9Vd1/padme/mancinima/RecoRun4_v0/EventHeaders}"
EXECUTABLE="${HDR_DIR}/MakeEventHeaders"
JOBS=3
MAX_ENTRIES=0
BUILD_ONLY=0
RUNS=()

build() {
  command -v root-config >/dev/null 2>&1 || { echo "ERROR: root-config not found in PATH (source the PADME/ROOT environment)" >&2; return 1; }
  read -r -a root_cflags <<< "$(root-config --cflags)"
  read -r -a root_libs <<< "$(root-config --libs)"
  (cd "$HDR_DIR" && g++ -O2 -std=c++17 -Wall -Wextra MakeEventHeaders.cpp "${root_cflags[@]}" -I "${PADMEROOT_DIR}/include" -L "${PADMEROOT_DIR}/lib" -lPadmeRoot -Wl,-rpath,"${PADMEROOT_DIR}/lib" "${root_libs[@]}" -o "$EXECUTABLE")
  echo "Built $EXECUTABLE"
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-only) BUILD_ONLY=1; shift ;;
    -j) JOBS="$2"; shift 2 ;;
    -n) MAX_ENTRIES="$2"; shift 2 ;;
    -h|--help) sed -n 2,8p "$0"; exit 0 ;;
    *) RUNS+=("$1"); shift ;;
  esac
done

if [[ $BUILD_ONLY -eq 1 || ! -x "$EXECUTABLE" ]]; then
  build
  [[ $BUILD_ONLY -eq 1 ]] && exit 0
fi

export ROOT_INCLUDE_PATH="${PADMEROOT_DIR}/include${ROOT_INCLUDE_PATH:+:${ROOT_INCLUDE_PATH}}"
mkdir -p "${OUTPUT_DIR}/logs"

if [[ ${#RUNS[@]} -eq 0 ]]; then
  for list in "${LIST_DIR}"/RawMerged_run_*.list; do
    run="$(basename "$list" .list)"
    RUNS+=("${run#RawMerged_run_}")
  done
fi

TODO=()
for run in "${RUNS[@]}"; do
  run7="$(printf "%07d" "$((10#$run))")"
  list="${LIST_DIR}/RawMerged_run_${run7}.list"
  out="${OUTPUT_DIR}/EventHeaders_run_${run7}.root"
  [[ $MAX_ENTRIES -gt 0 ]] && out="${OUTPUT_DIR}/EventHeaders_run_${run7}_${MAX_ENTRIES}evt.root"
  if [[ ! -f "$list" ]]; then
    echo "[SKIP] run ${run7}: missing list ${list}"
    continue
  fi
  if [[ -f "$out" ]]; then
    echo "[SKIP] run ${run7}: output exists"
    continue
  fi
  TODO+=("${list}|${out}|${OUTPUT_DIR}/logs/EventHeaders_run_${run7}.log")
done

echo "[QUEUE] runs=${#TODO[@]} parallel=${JOBS} output=${OUTPUT_DIR}"
[[ ${#TODO[@]} -eq 0 ]] && exit 0

printf "%s\n" "${TODO[@]}" | xargs -P "$JOBS" -I{} bash -c 'IFS="|" read -r list out log <<< "{}"; echo "[START] $(basename "$out")"; if "'"$EXECUTABLE"'" -l "$list" -o "$out" -n '"$MAX_ENTRIES"' > "$log" 2>&1; then echo "[DONE] $(basename "$out")"; else echo "[FAIL] $(basename "$out") (see $log)"; fi'
