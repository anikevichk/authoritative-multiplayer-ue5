#!/usr/bin/env bash
# Compiles the editor and runs the automated tests headless, log in Saved/Tests/.
#
# Usage:
#   ./tests/test.sh                        # all project tests
#   ./tests/test.sh MultiplayerGame.Lobby  # only tests starting with this name

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
UE_ROOT="${UE_ROOT:-C:/UnrealEngine}"
PROJECT="$(cd "$PROJECT_DIR" && pwd -W)/MultiplayerGame.uproject"

FILTER="${1:-MultiplayerGame}"

echo "Compiling MultiplayerGameEditor..."
BUILD_OUT="$("$UE_ROOT/Engine/Build/BatchFiles/Build.bat" MultiplayerGameEditor Win64 Development -Project="$PROJECT" -WaitMutex 2>&1 || true)"
if ! grep -q "Result: Succeeded" <<< "$BUILD_OUT"; then
    grep -E "error|Live Coding|Result:" <<< "$BUILD_OUT" || tail -n 20 <<< "$BUILD_OUT"
    echo "Compilation failed. If the editor is open with Live Coding, close it." >&2
    exit 1
fi

LOG_DIR="$PROJECT_DIR/Saved/Tests"
mkdir -p "$LOG_DIR"
LOG="$LOG_DIR/$(date +%Y-%m-%d_%H-%M-%S).log"

echo "Running tests: $FILTER"
"$UE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PROJECT" \
    -ExecCmds="Automation RunTests $FILTER; Quit" \
    -unattended -nullrhi -nosplash -nosound -NoP4 -abslog="$(cygpath -w "$LOG")" > /dev/null 2>&1 || true

grep -E "Test Completed\. Result=" "$LOG" | sed -E 's/.*Result=\{([A-Za-z]+)\}.*Path=\{([^}]*)\}.*/\1  \2/'
grep -E "LogAutomationController: Error: Expected" "$LOG" | sed -E 's/.*Error: /    /' || true

if grep -q "Critical error" "$LOG"; then
    echo "The editor crashed during the tests:" >&2
    grep -E "Test Started|Unhandled Exception|\[Callstack\]" "$LOG" | tail -n 12 | sed -E 's/.*(Name=\{[^}]*\}|Error: )/    \1/' >&2
fi

PASSED=$(grep -c "Result={Success}" "$LOG" || true)
FAILED=$(grep -c "Result={Fail" "$LOG" || true)
echo "Passed: $PASSED, failed: $FAILED (log: $LOG)"
grep -q "TEST COMPLETE. EXIT CODE: 0" "$LOG" && [[ $PASSED -gt 0 ]]
