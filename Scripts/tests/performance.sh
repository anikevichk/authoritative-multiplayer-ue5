#!/usr/bin/env bash
# Performance test: bot matches with a growing bot count, results in Saved/Performance/<timestamp>/performance.csv.
#
# Usage:
#   ./tests/performance.sh                                     # 2, 4, 6, 8, 10 bots, three times each
#   ./tests/performance.sh --bots "4" --repeat 1
#   ./tests/performance.sh --bots "12 16 20" --team-size 10    # above 10 players
#
# Options:
#       --bots LIST       bot counts (default "2 4 6 8 10")
#       --repeat N        matches per bot count (default 3)
#       --mode MODE       packaged | editor (default editor)
#       --timeout N       seconds to wait for the end of a match (default 400)
#       --score N         kill limit (default 1000, so the match lasts the whole time limit)
#       --team-size N     players per team (default 5)

set -euo pipefail

BOTS_LIST="2 4 6 8 10"
REPEAT=3
MODE="editor"
TIMEOUT=400
SCORE=1000
TEAM_SIZE=5

while [[ $# -gt 0 ]]; do
    case "$1" in
        --bots)    BOTS_LIST="$2"; shift 2 ;;
        --repeat)  REPEAT="$2"; shift 2 ;;
        --mode)    MODE="$2"; shift 2 ;;
        --timeout) TIMEOUT="$2"; shift 2 ;;
        --score)   SCORE="$2"; shift 2 ;;
        --team-size) TEAM_SIZE="$2"; shift 2 ;;
        -h|--help) sed -n '2,/^[^#]/p' "$0" | grep '^#' | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)         echo "Unknown option: $1 (see --help)" >&2; exit 1 ;;
    esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
LAUNCH_DIR="$PROJECT_DIR/Saved/Launch"
OUT_DIR="$PROJECT_DIR/Saved/Performance/$(date +%Y-%m-%d_%H-%M-%S)"
mkdir -p "$OUT_DIR"

"$SCRIPT_DIR/test.sh" || { echo "Tests failed, performance test cancelled" >&2; exit 1; }

echo "bots,run,$(python "$SCRIPT_DIR/../analysis/performance.py" . --header | tr -d '\r')" > "$OUT_DIR/performance.csv"

for BOTS in $BOTS_LIST; do
for RUN in $(seq 1 "$REPEAT"); do
    echo
    echo "==> $BOTS bots, match $RUN/$REPEAT"
    "$SCRIPT_DIR/../run/launch.sh" --no-tests --mode "$MODE" -c 0 --bots "$BOTS" --server-args "-ScoreToWin=$SCORE -PlayersPerTeam=$TEAM_SIZE" \
        --client-args "-PlayersPerTeam=$TEAM_SIZE" > /dev/null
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

    ROW="$(python "$SCRIPT_DIR/../analysis/performance.py" "$RUN_DIR" | tr -d '\r')"
    echo "$BOTS,$RUN,$ROW" >> "$OUT_DIR/performance.csv"
    echo "$ROW"
done
done

echo
echo "Results: $OUT_DIR"
column -s, -t < "$OUT_DIR/performance.csv"
