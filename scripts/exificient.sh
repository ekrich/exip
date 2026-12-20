#!/usr/bin/env bash
# Encode XML Schema files to EXI for EXIP with EXIficient
# Works on Windows (Git Bash) and Unix; needs Java and curl
#
# Usage:
#   scripts/exificient.sh file.xsd ...      write file.xsd.exi next to each file.xsd
#
# The EXIficient jar is downloaded into scripts/ the first time.
# Schemas are encoded the way EXIP expects them (see docs/user/Schema-information.tex):
# schema-less, bit-packed, Preserve prefixes, EXI options and cookie included in the header.
set -eu

URL="https://exificient.github.io/java/exificient-gui-jar-with-dependencies.jar"
JAR="$(cd "$(dirname "$0")" && pwd)/exificient-gui-jar-with-dependencies.jar"
MAIN="com.siemens.ct.exi.main.cmd.EXIficientCMD"

if [ $# -eq 0 ]; then
    echo "Usage: $0 file.xsd ..." >&2
    echo "Writes file.xsd.exi next to each file.xsd" >&2
    exit 1
fi

if [ ! -f "$JAR" ]; then
    echo "Downloading $URL"
    curl -fL -o "$JAR.tmp" "$URL"
    mv "$JAR.tmp" "$JAR"
fi

for xsd in "$@"; do
    java -cp "$JAR" "$MAIN" -encode -noSchema -preservePrefixes -includeOptions -includeCookie \
        -i "$xsd" -o "$xsd.exi"
    echo "Encoded $xsd.exi"
done
