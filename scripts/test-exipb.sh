#!/usr/bin/env bash
# Test exipb (Git Bash on Windows or Linux/macOS)
# Run from the exip directory: scripts/test-exipb.sh
set -euo pipefail

# Detect platform
if [[ "$(uname -s)" == MINGW* ]] || [[ "$(uname -s)" == MSYS* ]]; then
    # Windows (Git Bash)
    EXIPB="./build/vs2022/Debug/exipb.exe"
else
    # Linux/macOS/WSL
    EXIPB="./bin/utils/exipb"
fi

ENCODING_DIR="examples/simpleEncoding"
INCLUDE_DIR="tests/test-set/schemaInclude"

# The generated header is compared with the committed one; --strip-trailing-cr because
# exipb writes CRLF to stdout on Windows
echo "[1] exipb output for the simpleEncoding schemas matches exipe_types.h"
"$EXIPB" "$ENCODING_DIR/exipe-test.xsd.exi" "$ENCODING_DIR/exipe-test-nested.xsd.exi" \
    "$ENCODING_DIR/exipe-test-types.xsd.exi" | diff --strip-trailing-cr - "$ENCODING_DIR/exipe_types.h"

echo "[2] exipb follows xs:include from the main schema"
"$EXIPB" "$INCLUDE_DIR/main.xsd.exi" | diff --strip-trailing-cr - "$INCLUDE_DIR/main_types.h"

echo "[3] exipb rejects bad includes (each prints the reason)"
for bad in main-other-ns main-chameleon main-missing main-url; do
    if "$EXIPB" "$INCLUDE_DIR/$bad.xsd.exi" > /dev/null; then
        echo "ERROR: exipb accepted $bad.xsd.exi" >&2
        exit 1
    fi
done

echo "Done."
