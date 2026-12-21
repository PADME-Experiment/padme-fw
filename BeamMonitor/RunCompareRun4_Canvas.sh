#!/bin/bash
# [CHANGE] Previous version (8 TMM combinations, hardcoded), kept for reference:
# # Run CompareRun4_Canvas.C for the 8 TMM combinations:
# #   modes   Raw, Calib_external
# #   methods Direct, SingleGaussian, DoubleGaussian, Voigt
# # Target and LG inputs are the same in every configuration.
# # The macro is compiled once (ACLiC), then the 8 jobs run in parallel
# # (at most NJOBS at a time). One log per configuration in LOG_DIR.
# #
# # Usage: ./RunCompareRun4_Canvas.sh [NJOBS]   (default 4)
#
# cd "$(dirname "$0")" || exit 1
# NJOBS=${1:-4}
# LOG_DIR=CanvasRun4_v0/logs
# mkdir -p "$LOG_DIR"
#
# MODES=(Raw Calib_external)
# METHODS=(Direct SingleGaussian DoubleGaussian Voigt)
#
# # Compile once so the parallel jobs do not rebuild the library at the same time.
# root -l -b -q -e '.L CompareRun4_Canvas.C+' || { echo "Compilation failed"; exit 1; }
#
# for mode in "${MODES[@]}"; do
#   for method in "${METHODS[@]}"; do
#     while [ "$(jobs -rp | wc -l)" -ge "$NJOBS" ]; do wait -n; done
#     log="$LOG_DIR/${mode}_${method}.log"
#     echo "Start ${mode} / ${method} -> $log"
#     root -l -b -q -e '.L CompareRun4_Canvas_C.so' \
#       -e "CompareRun4_Canvas(\"${mode}\",\"${method}\")" > "$log" 2>&1 &
#   done
# done
# wait
#
# echo
# for mode in "${MODES[@]}"; do
#   for method in "${METHODS[@]}"; do
#     log="$LOG_DIR/${mode}_${method}.log"
#     if grep -q "^ERROR" "$log"; then status="ERROR"; else status="OK"; fi
#     printf "%-15s %-15s %s  (%s)\n" "$mode" "$method" "$status" "$log"
#   done
# done

# [CHANGE] Config-driven runner. Every combination
#   TMM_MODES x TMM_METHODS x MM_METHODS x MM_BACKS
# from the config file is one CompareRun4_Canvas job; jobs run in parallel
# (NJOBS at a time). All other keys are passed to the macro through the
# effective config file written in LOG_DIR (config + command-line overrides).
#
# Usage: ./RunCompareRun4_Canvas.sh [CONFIG] [KEY=VALUE ...]
#   CONFIG     default: config.txt next to this script
#   KEY=VALUE  overrides the config, e.g. MM_METHODS=all NJOBS=8 DRY_RUN=1
# Examples:
#   ./RunCompareRun4_Canvas.sh                                   # what config.txt says
#   ./RunCompareRun4_Canvas.sh config.txt TMM_METHODS=all MM_METHODS='FitSlicesY_*'
#   ./RunCompareRun4_Canvas.sh config.txt RUNS='80436 80451' OUTPUT_TAG=test DRAW='MM_Pages MM_Summary'

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
CONFIG="$SCRIPT_DIR/config.txt"
if [ $# -gt 0 ] && [[ "$1" != *=* ]]; then
  CONFIG="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
  shift
fi
[ -f "$CONFIG" ] || { echo "Config file not found: $CONFIG"; exit 1; }
cd "$SCRIPT_DIR" || exit 1

# ---- read the config (KEY = value, '#' comments), keep the key order
declare -A CFG
KEYS=()
setKey(){
  local k="$1" v="$2"
  [ -z "${CFG[$k]+x}" ] && KEYS+=("$k")
  CFG[$k]="$v"
}
while IFS= read -r line || [ -n "$line" ]; do
  line="${line%%#*}"
  [[ "$line" =~ ^[[:space:]]*$ ]] && continue
  if [[ "$line" != *=* ]]; then echo "CONFIG WARNING: no '=' in: $line"; continue; fi
  k="${line%%=*}"; v="${line#*=}"
  k="$(echo "$k" | xargs)"; v="$(echo "$v" | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')"
  setKey "$k" "$v"
done < "$CONFIG"
for arg in "$@"; do
  [[ "$arg" == *=* ]] || { echo "Bad argument (KEY=VALUE expected): $arg"; exit 1; }
  setKey "${arg%%=*}" "${arg#*=}"
done
get(){ local v="${CFG[$1]}"; echo "${v:-$2}"; }

# ---- expand the lists ("all", wildcards)
TMM_MODES_ALL=(Raw Calib_external)
TMM_METHODS_ALL=(Direct SingleGaussian DoubleGaussian Voigt)
# MM_BACKS_ALL=(BkgSub Plain)
# [CHANGE] 2026-12-18: new AnalysisMM (full range, SatGaus, no Voigt; back planes = occupancy peak)
MM_METHODS_ALL=(Direct
  Mean_SingleGaussian Mean_GaussianPol0 Mean_DoubleGaussian
  FitSlicesY_SingleGaussian FitSlicesY_GaussianPol0 FitSlicesY_DoubleGaussian
  SatGaus_SingleGaussian SatGaus_GaussianPol0 SatGaus_DoubleGaussian
  PeakGaus_SingleGaussian PeakGaus_GaussianPol0 PeakGaus_DoubleGaussian
  PeakGaus_NoSatGaussian PeakGaus_NoSatGaussianPol0) # [CHANGE] 2026-12-21: + PeakGaus
MM_BACKS_ALL=(Occupancy)
# expand <list> <name> <allowed...>: "all" -> allowed list, patterns matched against it
expand(){
  local list="${1//,/ }" name="$2"; shift 2
  local allowed=("$@") out=() w a found
  set -f
  for w in $list; do
    [ "$w" = "all" ] && w="*"
    found=0
    for a in "${allowed[@]}"; do
      if [[ "$a" == $w ]]; then found=1; [[ " ${out[*]} " == *" $a "* ]] || out+=("$a"); fi
    done
    # Calib_run is valid but not in "all"
    if [ $found -eq 0 ] && [ "$name" = "TMM_MODES" ] && [ "$w" = "Calib_run" ]; then out+=("$w"); found=1; fi
    [ $found -eq 1 ] || { echo "ERROR: $name: '$w' matches nothing (allowed: ${allowed[*]})" >&2; set +f; return 1; }
  done
  set +f
  echo "${out[@]}"
}
TMM_MODES=($(expand "$(get TMM_MODES Calib_external)" TMM_MODES "${TMM_MODES_ALL[@]}")) || exit 1
TMM_METHODS=($(expand "$(get TMM_METHODS DoubleGaussian)" TMM_METHODS "${TMM_METHODS_ALL[@]}")) || exit 1
# MM_METHODS=($(expand "$(get MM_METHODS FitSlicesY_GaussianPol0)" MM_METHODS "${MM_METHODS_ALL[@]}")) || exit 1
# MM_BACKS=($(expand "$(get MM_BACKS BkgSub)" MM_BACKS "${MM_BACKS_ALL[@]}")) || exit 1
MM_METHODS=($(expand "$(get MM_METHODS SatGaus_GaussianPol0)" MM_METHODS "${MM_METHODS_ALL[@]}")) || exit 1 # [CHANGE] 2026-12-18
MM_BACKS=($(expand "$(get MM_BACKS Occupancy)" MM_BACKS "${MM_BACKS_ALL[@]}")) || exit 1
[ ${#TMM_MODES[@]} -gt 0 ] && [ ${#TMM_METHODS[@]} -gt 0 ] && [ ${#MM_METHODS[@]} -gt 0 ] && [ ${#MM_BACKS[@]} -gt 0 ] || { echo "ERROR: empty configuration list"; exit 1; }

NJOBS=$(get NJOBS 4)
NICE=$(get NICE 0)
LOG_DIR=$(get LOG_DIR CanvasRun4_v0/logs)
SKIP_EXISTING=$(get SKIP_EXISTING 0)
DRY_RUN=$(get DRY_RUN 0)
OUTPUT_ROOT_DIR=$(get OUTPUT_ROOT_DIR .)
OUTPUT_FILE=$(get OUTPUT_FILE Comparison_v0_canvases.root)
PDF_DIR=$(get PDF_DIR CanvasRun4_v0)
OUTPUT_TAG=$(get OUTPUT_TAG "")
MM_SIGMA=$(get MM_SIGMA Sigma)

# same tag as the macro
tagOf(){ # mode method mmMethod mmBack
  local t="${1}_${2}__MM_${3}"
  [ "$4" = "Plain" ] && t+="_Plain"
  [ "$MM_SIGMA" = "SigmaCore" ] && [ "$3" != "Direct" ] && t+="_SigmaCore"
  [ -n "$OUTPUT_TAG" ] && t+="_${OUTPUT_TAG}"
  echo "$t"
}

# ---- job list
JOBS=()
for mode in "${TMM_MODES[@]}"; do
  for method in "${TMM_METHODS[@]}"; do
    for mm in "${MM_METHODS[@]}"; do
      for back in "${MM_BACKS[@]}"; do
        tag=$(tagOf "$mode" "$method" "$mm" "$back")
        out="$OUTPUT_ROOT_DIR/${OUTPUT_FILE%.root}_${tag}.root"
        if [ "$SKIP_EXISTING" = "1" ] && [ -f "$out" ]; then echo "Skip (exists): $out"; continue; fi
        JOBS+=("$mode|$method|$mm|$back|$tag")
      done
    done
  done
done
echo "Config : $CONFIG $*"
echo "Jobs   : ${#JOBS[@]}  (TMM modes: ${TMM_MODES[*]} | TMM methods: ${TMM_METHODS[*]} | MM: ${MM_METHODS[*]} | back: ${MM_BACKS[*]})"
echo "Draw   : $(get DRAW all)    NJOBS=$NJOBS NICE=$NICE"
for j in "${JOBS[@]}"; do echo "  ${j##*|}"; done
if [ "$DRY_RUN" = "1" ] || [ ${#JOBS[@]} -eq 0 ]; then exit 0; fi

# ---- effective config (config + overrides), read by every job
mkdir -p "$LOG_DIR" || exit 1
STAMP=$(date +%Y%m%d_%H%M%S)
EFF="$LOG_DIR/config_used_${STAMP}.txt"
{
  echo "# effective config, $(date), from $CONFIG $*"
  for k in "${KEYS[@]}"; do echo "$k = ${CFG[$k]}"; done
} > "$EFF"
echo "Effective config: $EFF"

# ---- ROOT environment (cvmfs can be slow: retry)
if ! command -v root >/dev/null 2>&1; then
  SETUP=$(get ROOT_SETUP ../Configure/padme_init_cvmfs_alma9.sh)
  for i in 1 2 3 4 5; do
    [ -f "$SETUP" ] && source "$SETUP" >/dev/null 2>&1
    command -v root >/dev/null 2>&1 && break
    echo "root not found yet, retry $i ..."; sleep 5
  done
  command -v root >/dev/null 2>&1 || { echo "ERROR: root not available (ROOT_SETUP=$SETUP)"; exit 1; }
fi

# Compile once so the parallel jobs do not rebuild the library at the same time.
root -l -b -q -e '.L CompareRun4_Canvas.C+' || { echo "Compilation failed"; exit 1; }

T0=$(date +%s)
for j in "${JOBS[@]}"; do
  IFS='|' read -r mode method mm back tag <<< "$j"
  while [ "$(jobs -rp | wc -l)" -ge "$NJOBS" ]; do wait -n; done
  log="$LOG_DIR/${tag}.log"
  echo "Start $tag -> $log"
  nice -n "$NICE" root -l -b -q -e '.L CompareRun4_Canvas_C.so' \
    -e "CompareRun4_Canvas(\"$mode\",\"$method\",\"$mm\",\"$back\",\"$EFF\")" > "$log" 2>&1 &
done
wait

echo
printf "%-70s %-6s %8s  %s\n" "configuration" "status" "FLAG MM" "log"
nErr=0
for j in "${JOBS[@]}"; do
  tag="${j##*|}"
  log="$LOG_DIR/${tag}.log"
  if grep -q "^ERROR" "$log" || ! grep -q "^Output:" "$log"; then status="ERROR"; nErr=$((nErr + 1)); else status="OK"; fi
  printf "%-70s %-6s %8s  %s\n" "$tag" "$status" "$(grep -c "FLAG MM" "$log")" "$log"
done
echo "Done: ${#JOBS[@]} jobs, $nErr with errors, $(( $(date +%s) - T0 )) s"
