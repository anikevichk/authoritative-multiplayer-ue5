#!/usr/bin/env bash
# Shows project messages, warnings and errors of the latest launch.sh run.
#
# Usage:
#   ./run/logs.sh                 # server log
#   ./run/logs.sh client_1        # client 1 (bot_1 for bot 1)
#   ./run/logs.sh all             # all processes
#   ./run/logs.sh server -f       # follow live

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LAUNCH_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)/Saved/Launch"

TARGET="server"
FOLLOW=0
RUN=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        -f|--follow) FOLLOW=1; shift ;;
        --run)       RUN="$2"; shift 2 ;;
        -h|--help)   sed -n '2,/^[^#]/p' "$0" | grep '^#' | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)           TARGET="$1"; shift ;;
    esac
done

if [[ -z "$RUN" ]]; then
    RUN="$(ls -d "$LAUNCH_DIR"/20*/ 2>/dev/null | sort -r | head -n 1)"
    [[ -z "$RUN" ]] && { echo "No runs found in $LAUNCH_DIR" >&2; exit 1; }
else
    RUN="$LAUNCH_DIR/$RUN"
fi
RUN="${RUN%/}"

# Known harmless engine warnings, the same ones launch.sh limits to errors,
# and the LogMState lines meant for consistency.py
NOISE="(LogPlayerManagement|LogWorldPartition|LogStreaming|LogLinker|LogLiveCoding): Warning:|LogMState:|LogMPerf:"

# Keeps project lines, warnings and errors; turns "[2026.10.23-18.37.57:218][429]" into "18:37:57"
# and collapses repeated messages into one line with a counter.
filter() {
    grep --line-buffered -E "LogM[A-Z][A-Za-z]*:|Warning:|Error:" \
        | grep --line-buffered -v -E "$NOISE" \
        | sed -u -E 's/^\[[0-9.]+-([0-9]+)\.([0-9]+)\.([0-9]+):[0-9]+\]\[ *[0-9]+\]/\1:\2:\3 /' \
        | awk -v follow="$FOLLOW" '
            function flush() { if (count > 1) print last "  (x" count ")"; else if (count == 1) print last; fflush() }
            {
                message = $0; sub(/^[0-9:]+ /, "", message)
                if (message == last_message) { count++; next }
                flush(); last = $0; last_message = message; count = 1
                if (follow) { print last; fflush(); count = 0 }
            }
            END { flush() }'
}

show() {
    local FILE="$RUN/$1.log"
    [[ -f "$FILE" ]] || { echo "No $1.log in $RUN" >&2; return 1; }
    echo "=== $1  ($(basename "$RUN"))"
    if [[ $FOLLOW -eq 1 ]]; then
        tail -n +1 -f "$FILE" | filter
    else
        filter < "$FILE" || true
    fi
}

if [[ "$TARGET" == "all" ]]; then
    for LOG in "$RUN"/server.log "$RUN"/client_*.log "$RUN"/bot_*.log; do
        [[ -f "$LOG" ]] || continue
        show "$(basename "$LOG" .log)"
        echo
    done
else
    show "$TARGET"
fi
