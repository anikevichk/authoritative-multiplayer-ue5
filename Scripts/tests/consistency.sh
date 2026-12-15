#!/usr/bin/env bash
# Consistency test: bot matches per network scenario, results in Saved/Consistency/<timestamp>/.
#
# Usage:
#   ./tests/consistency.sh                         # 4 bots, scenarios none, loss5, lag100, lag100loss5
#   ./tests/consistency.sh --repeat 3              # every scenario three times
#   ./tests/consistency.sh --scenarios "lag100"
#
# Options:
#   -b, --bots N          bot clients per match (default 4)
#       --mode MODE       packaged | editor (default editor)
#       --scenarios LIST  none, lossN, lagN, lagNlossM (default "none loss5 lag100 lag100loss5")
#       --repeat N        matches per scenario (default 1)
#       --timeout N       seconds to wait for the end of a match (default 400)
#       --server-args A   extra server arguments
# Network emulation is set on the server and on every client, so it works in both directions:
#   none        no emulation
#   lossN       N% of packets lost, no delay (e.g. loss5)
#   lagN        N ms delay of every packet (round trip about 2N ms), variance N/5 ms (e.g. lag100)
#   lagNlossM   both (e.g. lag100loss5)
set -euo pipefail

BOTS=4
MODE="editor"
SCENARIOS="none loss5 lag100 lag100loss5"
TIMEOUT=400
REPEAT=1
EXTRA_SERVER_ARGS=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        -b|--bots)   BOTS="$2"; shift 2 ;;
        --mode)      MODE="$2"; shift 2 ;;
        --scenarios) SCENARIOS="$2"; shift 2 ;;
        --timeout)   TIMEOUT="$2"; shift 2 ;;
        --repeat)    REPEAT="$2"; shift 2 ;;
        --server-args) EXTRA_SERVER_ARGS="$2"; shift 2 ;;
        -h|--help)   sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)           echo "Unknown option: $1 (see --help)" >&2; exit 1 ;;
    esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
LAUNCH_DIR="$PROJECT_DIR/Saved/Launch"
OUT_DIR="$PROJECT_DIR/Saved/Consistency/$(date +%Y-%m-%d_%H-%M-%S)"
mkdir -p "$OUT_DIR"

emulation_args() {
    if [[ "$1" == "none" ]]; then
        echo ""
    elif [[ "$1" =~ ^(lag([0-9]+))?(loss([0-9]+))?$ && -n "$1" ]]; then
        local ARGS=""
        [[ -n "${BASH_REMATCH[2]}" ]] && ARGS="-PktLag=${BASH_REMATCH[2]} -PktLagVariance=$(( BASH_REMATCH[2] / 5 ))"
        [[ -n "${BASH_REMATCH[4]}" ]] && ARGS="$ARGS -PktLoss=${BASH_REMATCH[4]}"
        echo "${ARGS# }"
    else
        echo "Unknown scenario: $1" >&2
        exit 1
    fi
}

for SCENARIO in $SCENARIOS; do
    emulation_args "$SCENARIO" > /dev/null
done

"$SCRIPT_DIR/test.sh" || { echo "Tests failed, consistency test cancelled" >&2; exit 1; }

echo "scenario,run,hits,misses,cooldown_rejects,rewind_mean_ms,joined,timeouts,result" > "$OUT_DIR/combat.csv"
echo "scenario,run,type,count,delay_mean_ms,delay_p95_ms,delay_max_ms" > "$OUT_DIR/types.csv"
echo "scenario,run,process,received,initial,unknown,final_ok,keys,delay_mean_ms,delay_median_ms,delay_p95_ms,delay_max_ms" > "$OUT_DIR/scenarios.csv"

for SCENARIO in $SCENARIOS; do
for RUN in $(seq 1 "$REPEAT"); do
    EMULATION="$(emulation_args "$SCENARIO")"
    echo
    echo "==> Scenario $SCENARIO, match $RUN/$REPEAT (${EMULATION:-no emulation})"
    "$SCRIPT_DIR/../run/launch.sh" --no-tests --mode "$MODE" -c 0 --bots "$BOTS" \
        --server-args "$EMULATION $EXTRA_SERVER_ARGS" --client-args "$EMULATION" > /dev/null
    RUN_DIR="$(ls -d "$LAUNCH_DIR"/20*/ | sort | tail -n 1)"
    RUN_DIR="${RUN_DIR%/}"

    ELAPSED=0
    until grep -q "Match over" "$RUN_DIR/server.log" 2>/dev/null; do
        if (( ELAPSED >= TIMEOUT )); then
            echo "No end of the match after $TIMEOUT s, see $RUN_DIR" >&2
            break
        fi
        sleep 5
        ELAPSED=$(( ELAPSED + 5 ))
    done
    sleep 3
    "$SCRIPT_DIR/../run/launch.sh" --stop > /dev/null

    python "$SCRIPT_DIR/../analysis/consistency.py" "$RUN_DIR" || true
    if [[ -f "$RUN_DIR/consistency_summary.csv" ]]; then
        tail -n +2 "$RUN_DIR/consistency_summary.csv" | sed "s/^/$SCENARIO,$RUN,/" | tr -d '\r' >> "$OUT_DIR/scenarios.csv"
        tail -n +2 "$RUN_DIR/consistency_types.csv" | sed "s/^/$SCENARIO,$RUN,/" | tr -d '\r' >> "$OUT_DIR/types.csv"
        cp "$RUN_DIR/consistency_delays.csv" "$OUT_DIR/delays_${SCENARIO}_$RUN.csv"
    fi
    LOG="$RUN_DIR/server.log"
    HITS=$(grep -c "hit .* for .* damage" "$LOG" || true)
    MISSES=$(grep -c "attacked and missed" "$LOG" || true)
    REJECTS=$(grep -c "cooldown not finished" "$LOG" || true)
    REWIND=$( (grep -oE "rewound [0-9]+ ms" "$LOG" || true) | awk '{ sum += $2; n++ } END { if (n) printf "%.0f", sum / n }')
    RESULT=$( (grep -oE "Match over: .*" "$LOG" || true) | head -n 1 | sed 's/Match over: //' | tr -d '\r')
    JOINED=$(grep -c "\] .* joined" "$LOG" || true)
    TIMEOUTS=$(grep -ci "timed out" "$LOG" || true)
    echo "$SCENARIO,$RUN,$HITS,$MISSES,$REJECTS,$REWIND,$JOINED,$TIMEOUTS,$RESULT" >> "$OUT_DIR/combat.csv"
    echo "Combat: hits $HITS, misses $MISSES, cooldown rejects $REJECTS, mean rewind ${REWIND:-0} ms, joined $JOINED, timeouts $TIMEOUTS, ${RESULT:-match did not end}"
    for TIMELINE in "$RUN_DIR"/consistency_timeline_*.csv; do
        [[ -f "$TIMELINE" ]] && cp "$TIMELINE" "$OUT_DIR/timeline_${SCENARIO}_${RUN}_${TIMELINE##*consistency_timeline_}"
    done
done
done

echo
echo "Results: $OUT_DIR"
column -s, -t < "$OUT_DIR/scenarios.csv"
echo
column -s, -t < "$OUT_DIR/types.csv"
echo
column -s, -t < "$OUT_DIR/combat.csv"
