# Single-byte corruption of exip-test.si.exi

Done on 2026-12-24 to choose a corruption for `Schema-WrongBody.exi`, used by case [3] of
`scripts/run-memory-checks.sh`: the 2011 version decoded without an error, so it no longer
tested an error path for leaks.

## Procedure

Every byte of `exip-test.si.exi` after the header (offsets 14 to 602, counted from 1) was
inverted (XOR 0xFF) one at a time. Each result was decoded with `Schema.xsd.exi` and the
default options out of band, and each decode that failed was run again under
`leaks --atExit` (macOS). From the repository root, after `make examples` in `build/gcc`:

    D=tests/test-set/schemaMismatch
    for off in $(seq 13 601); do        # counted from 0 here
        python3 -c "import sys; b=bytearray(open('$D/exip-test.si.exi','rb').read()); b[$off]^=0xFF; open('/tmp/c.exi','wb').write(b)"
        bin/examples/exipd -xml -ops='-%-%-%-%-' -schema=$D/Schema.xsd.exi /tmp/c.exi > /tmp/out.txt 2>&1
        echo "$((off + 1)) $? $(grep -o 'Error EXIP_[A-Z_]*' /tmp/out.txt | head -1)"
    done

    # for each failing offset:
    leaks --atExit -- bin/examples/exipd -xml -ops='-%-%-%-%-' -schema=$D/Schema.xsd.exi /tmp/c.exi

## Results

| Result | Corruptions | Leaks |
|---|---|---|
| EXIP_UNEXPECTED_ERROR | 310 | 0 |
| EXIP_MEMORY_ALLOCATION_ERROR | 182 | 0 |
| EXIP_INVALID_EXI_INPUT | 87 | 0 |
| EXIP_INCONSISTENT_PROC_STATE | 7 | 0 |
| EXIP_NOT_IMPLEMENTED_YET | 2 | 0 |
| decoded without an error | 1 (offset 196) | not checked |

No decode crashed and none leaked. All 87 EXIP_INVALID_EXI_INPUT failures come from
`decodeQName` (a bad URI or local name index). None reaches the value table checks in
`decodeStringValue`; `test_schema_mismatch` in `tests/check_exip.c` covers those.

`Schema-WrongBody.exi` is the corruption at offset 506 (0xCA to 0x35): five `module` elements
decode correctly, the sixth comes out garbled (`grammarGen` becomes `grammarGn`), and then the
decode fails with EXIP_INVALID_EXI_INPUT, late in the body.

## EXIP_NOT_IMPLEMENTED_YET

At these offsets the corrupted bits decode as an event code for an event EXIP does not
implement. `bodyDecode.c` returns EXIP_NOT_IMPLEMENTED_YET for SC, ER, CM, PI, DT and
untyped AT events; the error trace does not say which one was hit.

| Offset | Result | Leaks |
|---|---|---|
| 302 | EXIP_NOT_IMPLEMENTED_YET | 0 |
| 507 | EXIP_NOT_IMPLEMENTED_YET | 0 |
