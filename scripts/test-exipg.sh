#!/usr/bin/env bash
# Test exipg (Git Bash on Windows or Linux/macOS)
# Run from the exip directory: scripts/test-exipg.sh
set -euo pipefail

# Detect platform
if [[ "$(uname -s)" == MINGW* ]] || [[ "$(uname -s)" == MSYS* ]]; then
    # Windows (Git Bash)
    EXIPG="./build/vs2022/Debug/exipg.exe"
else
    # Linux/macOS/WSL
    EXIPG="./bin/utils/exipg"
fi

OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT

# exipg regenerates the committed static grammars (see regen-static-grammars.sh); the output must be
# identical except for the AUTO-GENERATED timestamp line. --strip-trailing-cr for Windows.
echo "[1] exipg -static reproduces staticEXIOptions.c"
"$EXIPG" -static -pfx=ops_ -ops=0001000 -schema=utils/schemaGen/EXIOptions.xsd.exi "$OUT/ops.c"
diff --strip-trailing-cr -I 'AUTO-GENERATED' "$OUT/ops.c" src/contentIO/src/staticEXIOptions.c

echo "[2] exipg -static reproduces staticXmlSchema.c"
"$EXIPG" -static=10:0:1:5 -pfx=xmlscm_ \
    -schema=src/grammarGen/xmlSchema/XMLSchema.xsd.exi,src/grammarGen/xmlSchema/xml.xsd.exi "$OUT/xs.c"
diff --strip-trailing-cr -I 'AUTO-GENERATED' "$OUT/xs.c" src/grammarGen/xmlSchema/staticXmlSchema.c

echo "Done."
