#!/bin/bash
#
# Check exipd and exipe for memory leaks and memory errors:
# leaks --atExit on macOS, valgrind on Linux
# Run from exip directory: scripts/run-memory-checks.sh
#

set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EXAMPLES="$ROOT/bin/examples"
TEST_DIR="$ROOT/tests/test-set"
FAILED=0

if [ "$(uname)" = "Darwin" ]; then
    TOOL=leaks
else
    TOOL=valgrind
fi

if ! command -v "$TOOL" > /dev/null; then
    echo "ERROR: $TOOL not found" >&2
    exit 1
fi

if ! [ -x "$EXAMPLES/exipd" ] || ! [ -x "$EXAMPLES/exipe" ]; then
    echo "ERROR: You need to build exipd and exipe before running this script." >&2
    exit 1
fi

# Run a command under the memory checker. Print one summary line, or the report and mark the
# run as failed. The command's own exit status is ignored: the malformed input cases fail on purpose.
check_memory() {
    local report
    local status=0
    if [ "$TOOL" = leaks ]; then
        # leaks exits with 1 when it finds a leak
        if report=$(leaks --atExit -- "$@" 2>&1); then
            echo "$report" | grep -E "leaks? for"
        else
            echo "$report" | sed -n '/leaks Report/,/Binary Images/p' | grep -vE '^ +0x|^Binary Images:'
            FAILED=1
        fi
    else
        # valgrind exits with 99 on a memory error or leak, otherwise with the command's own status
        report=$(valgrind -q --leak-check=full --error-exitcode=99 "$@" 2>&1 > /dev/null) || status=$?
        if [ "$status" -eq 99 ]; then
            echo "$report"
            FAILED=1
        else
            echo "no memory errors"
        fi
    fi
}

OUT=$(mktemp)
trap 'rm -f "$OUT"' EXIT

echo "Running memory checks with $TOOL..."
echo
echo "exipd, malformed input"
echo
echo "[1] schemaless, wrong body"
check_memory "$EXAMPLES/exipd" "$TEST_DIR/schemaMismatch/SchemaLess-WrongBody.exi"
echo "[2] schemaless, totally wrong"
check_memory "$EXAMPLES/exipd" "$TEST_DIR/schemaMismatch/SchemaLess-TotallyWrong.exi"
echo "[3] schema, wrong body"
check_memory "$EXAMPLES/exipd" -xml -ops='-%-%-%-%-' -schema="$TEST_DIR/schemaMismatch/Schema.xsd.exi" "$TEST_DIR/schemaMismatch/Schema-WrongBody.exi"
echo "[4] schema, totally wrong"
check_memory "$EXAMPLES/exipd" -xml -ops='-%-%-%-%-' -schema="$TEST_DIR/schemaMismatch/Schema.xsd.exi" "$TEST_DIR/schemaMismatch/Schema-TotallyWrong.exi"

echo
echo "examples"
echo
cd "$EXAMPLES"
echo "[5] exipd schema example"
check_memory ./exipd -xml -schema=exipd-test.si.xsd.exi exipd-test.si.exi
echo "[6] exipd schemaless example"
check_memory ./exipd -xml exipd-test.exi
echo "[7] exipd with exipe-test (schema)"
check_memory ./exipd -xml -schema=exipe-test.xsd.exi,exipe-test-nested.xsd.exi,exipe-test-types.xsd.exi exipe-test.exi
echo "[8] exipe schema example"
check_memory ./exipe -schema=exipe-test.xsd.exi,exipe-test-types.xsd.exi,exipe-test-nested.xsd.exi "$OUT"

echo
if [ "$FAILED" -ne 0 ]; then
    echo "Memory errors found." >&2
    exit 1
fi
echo "Done."
