#!/bin/bash
#
# Check exipd for memory leaks with malformed input files (macOS)
# The same cases as scripts/run-valgrind-tests.sh, which is for Linux
# Run from exip directory: scripts/run-leaks-tests.sh
#

set -euo pipefail

EXIPD=./bin/examples/exipd
TEST_DIR=./tests/test-set
FAILED=0

if ! command -v leaks > /dev/null; then
    echo "ERROR: leaks not found; it comes with macOS (on Linux use scripts/run-valgrind-tests.sh)" >&2
    exit 1
fi

if ! [ -f "$EXIPD" ]; then
    echo "ERROR: You need to compile the exipd executable before executing this test." >&2
    exit 1
fi

# Run a command under leaks, which exits with 1 when it finds a leak.
# Print the summary line, or the leak report with its allocation stacks.
check_leaks() {
    local out
    if out=$(leaks --atExit -- "$@" 2>&1); then
        echo "$out" | grep -E "leaks? for"
    else
        echo "$out" | sed -n '/leaks Report/,/Binary Images/p' | grep -vE '^ +0x|^Binary Images:'
        FAILED=1
    fi
}

echo "Running leaks memory tests on exipd..."
echo

echo "[1] schemaless, wrong body"
check_leaks "$EXIPD" "$TEST_DIR/SchemaLess-WrongBody.exi"
echo "[2] schemaless, totally wrong"
check_leaks "$EXIPD" "$TEST_DIR/SchemaLess-TotallyWrong.exi"
echo "[3] schema, wrong body"
check_leaks "$EXIPD" -schema="$TEST_DIR/Schema.exi" "$TEST_DIR/Schema-WrongBody.exi"
echo "[4] schema, totally wrong"
check_leaks "$EXIPD" -schema="$TEST_DIR/Schema.exi" "$TEST_DIR/Schema-TotallyWrong.exi"

echo
if [ "$FAILED" -ne 0 ]; then
    echo "Leaks found." >&2
    exit 1
fi
echo "Done."
