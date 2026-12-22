#!/bin/bash
#
# Check the examples for memory leaks (macOS)
# The same cases as scripts/run-valgrind-examples.sh, which is for Linux
# Run from exip directory: scripts/run-leaks-examples.sh
#

set -euo pipefail

DIR="./bin/examples"
FAILED=0

if ! command -v leaks > /dev/null; then
    echo "ERROR: leaks not found; it comes with macOS (on Linux use scripts/run-valgrind-examples.sh)" >&2
    exit 1
fi

if [ -z "$(ls -A "$DIR")" ]; then
    echo "Directory '$DIR' is empty. Please run build first." >&2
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

OUT=$(mktemp)
trap 'rm -f "$OUT"' EXIT

echo "Running leaks memory tests on examples..."
cd "$DIR"

echo
echo "exipd (decode)"
echo

echo "[1] exipd schema example"
check_leaks ./exipd -xml -schema=exipd-test-schema-xsd.exi exipd-test-schema.exi
echo "[2] exipd schemaless example"
check_leaks ./exipd -xml exipd-test.exi
echo "[3] exipd with exipe-test (schema)"
check_leaks ./exipd -xml -schema=exipe-test-xsd.exi,exipe-test-nested-xsd.exi,exipe-test-types-xsd.exi exipe-test.exi

echo
echo "exipe (encode)"
echo

echo "[4] exipe schema example"
check_leaks ./exipe -schema=exipe-test-xsd.exi,exipe-test-types-xsd.exi,exipe-test-nested-xsd.exi "$OUT"

echo
if [ "$FAILED" -ne 0 ]; then
    echo "Leaks found." >&2
    exit 1
fi
echo "Done."
