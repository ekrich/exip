# Scripts

## exificient.sh

Encodes XML Schema files (`.xsd`) to EXI so EXIP can load them.

```sh
scripts/exificient.sh myschema.xsd common.xsd
```

Each output is written next to its input with `.exi` appended: `myschema.xsd` becomes
`myschema.xsd.exi`. This is the name EXIP expects; an `<xs:include schemaLocation="common.xsd"/>`
is looked up as `common.xsd.exi`.

The script uses [EXIficient](https://exificient.github.io/java/). The first time it runs it
downloads `exificient-gui-jar-with-dependencies.jar` into `scripts/`; the jar is git-ignored.
It needs Java and `curl`. On Windows run it from Git Bash.

The schemas are encoded with the settings EXIP expects (see `docs/user/Schema-information.tex`):

- schema-less, bit-packed
- Preserve prefixes (required: maps the elements to the XML Schema namespace)
- EXI options and the `$EXI` cookie included in the header, so no out-of-band options are needed

These are the same settings as the EXIficient GUI steps in the user guide; they reproduce
`tests/test-set/schemaImport/main.xsd.exi` and `tests/test-set/xsWhitespace/whitespace-test.xsd.exi`
byte for byte.
