# schemaMismatch

EXI files from 2011 and 2013 used by a C test and by the memory checks.

## test_schema_mismatch and test_schema_no_prefixes (tests/check_exip.c)

Decodes one document with the schema it was encoded with, and with a later version of that
schema.

| File | What it is | Used for |
|---|---|---|
| `exip-test.si.exi` | The 2011 example document, `examples/simpleDecoding/exip-test-schema.exi` at commit 22821bf, encoded schema-informed with `Schema.xsd` | the document, decoded twice |
| `Schema.xsd.exi` | The 2011 schema, `Schema.xsd` encoded with `scripts/exificient.sh` | 1st decode: must succeed |
| `exipd-test.xsd.exi` | Copy of the 2013 example schema `examples/simpleDecoding/exipd-test.xsd.exi` as of commit 8153d3b | 2nd decode: must return `EXIP_INVALID_EXI_INPUT` |
| `Schema.xsd` | The 2011 example schema, `examples/simpleDecoding/exip-test.xsd` at commit 22821bf | source of `Schema.xsd.exi` |
| `exipd-test.xsd` | Copy of `examples/simpleDecoding/exipd-test.xsd` as of commit 8153d3b | source of `exipd-test.xsd.exi` |
| `Schema.noprefix.xsd.exi` | `Schema.xsd` encoded without Preserve.prefixes, options in the header (see below) | `test_schema_no_prefixes`: loading must return `EXIP_NO_PREFIXES_PRESERVED_XML_SCHEMA` |

`Schema.noprefix.xsd.exi` was made from the repository root with the command in
`scripts/exificient.sh`, minus `-preservePrefixes`:

```
java -cp scripts/exificient-gui-jar-with-dependencies.jar com.siemens.ct.exi.main.cmd.EXIficientCMD \
    -encode -noSchema -includeOptions -includeCookie \
    -i tests/test-set/schemaMismatch/Schema.xsd -o tests/test-set/schemaMismatch/Schema.noprefix.xsd.exi
```

The document has no options in its header, so it is decoded with the default options out of
band. The copies of the 2013 schema keep the test independent of later changes to the examples.

In 2013 (commit 8153d3b) the example schema changed two attributes of `EXIP`:

- `version` changed from `decimal` to `string`
- the optional attribute `decTest` (`decimal`) was added

With `exipd-test.xsd.exi` the decoder follows the 2013 grammar, reads the document's bits as
the wrong events and values, and reaches a local value table hit for a name that has no local
values. The decoder returns `EXIP_INVALID_EXI_INPUT` (it used to stop on an assert).

## scripts/run-memory-checks.sh

Cases [1] to [4] decode corrupted documents and check that the error paths free their memory.
Each pair is a valid 2011 EXI file with some bytes overwritten (commit 22821bf). The
WrongBody file keeps the header and breaks the body; the TotallyWrong file also breaks the
start of the file.

| Case | File | Original | Bytes overwritten (offsets counted from 1, as `cmp -l` prints them) |
|---|---|---|---|
| [1] | `SchemaLess-WrongBody.exi` | `EXIOptions-xsd.exi` | 33 from offset 59 |
| [2] | `SchemaLess-TotallyWrong.exi` | `EXIOptions-xsd.exi` | 45 from offset 1 |
| [3] | `Schema-WrongBody.exi` | `exip-test.si.exi` | 1 at offset 506 inverted (0xCA to 0x35); re-corrupted in 2026 because the 2011 version (in git at 22821bf) decodes without an error |
| [4] | `Schema-TotallyWrong.exi` | `exip-test.si.exi` | 33 from offset 2 |

[1] and [2] decode without a schema. [3] and [4] decode with `Schema.xsd.exi` and the default
options out of band. All four fail with an error. [ANALYSIS.md](ANALYSIS.md) describes how the
corruption for [3] was chosen.

`EXIOptions-xsd.exi` is `utils/schemaHandling/EXIOptions-xsd.exi` at commit 22821bf: the EXI
options schema, `utils/schemaGen/EXIOptions.xsd`, encoded schema-less without prefixes.
Nothing reads it; it is kept to show where [1] and [2] came from.

The 2011 files `exip-test.si.exi` and `EXIOptions-xsd.exi` start with the byte `0x90`: the
preview bit of their EXI version is set, as written by an encoder from before EXI 1.0 became
a W3C Recommendation in March 2011. The corrupted copies keep that byte, except
`SchemaLess-TotallyWrong.exi`, whose first byte was overwritten. EXIP stores the bit
(`is_preview_version`) but decodes these files like version 1.
