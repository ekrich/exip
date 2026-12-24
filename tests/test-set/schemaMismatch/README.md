# schemaMismatch

Files for `test_schema_mismatch` in `tests/check_exip.c`: one EXI document decoded with the
schema it was encoded with, and with a later version of that schema.

| File | What it is |
|---|---|
| `Schema.xsd` | The 2011 example schema, `examples/simpleDecoding/exip-test.xsd` at commit 22821bf |
| `Schema.xsd.exi` | `Schema.xsd` encoded with `scripts/exificient.sh` |
| `exip-test.si.exi` | The 2011 example document, `examples/simpleDecoding/exip-test-schema.exi` at commit 22821bf, encoded schema-informed with `Schema.xsd`. Its header has no options: decode it with the default options out of band. |
| `exipd-test.xsd` | Copy of the 2013 example schema `examples/simpleDecoding/exipd-test.xsd` as of commit 8153d3b |
| `exipd-test.xsd.exi` | Copy of its EXI encoding, `examples/simpleDecoding/exipd-test.xsd.exi`, as of commit 8153d3b |

The copies keep the test independent of later changes to the examples.

`../Schema-WrongBody.exi` and `../Schema-TotallyWrong.exi` are copies of `exip-test.si.exi`
with some bytes overwritten.

## The two schema versions

In 2013 (commit 8153d3b) the example schema changed two attributes of `EXIP`:

- `version` changed from `decimal` to `string`
- the optional attribute `decTest` (`decimal`) was added

With `Schema.xsd.exi` the document decodes completely. With `exipd-test.xsd.exi` the decoder
follows the 2013 grammar, reads the document's bits as the wrong events and values, and
reaches a local value table hit for a name that has no local values. The decoder returns
`EXIP_INVALID_EXI_INPUT` (it used to stop on an assert).
