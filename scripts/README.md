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

## test-exipg.sh

Checks the grammar generator by hand (it is not run in CI). Build first, then run from the exip
directory (on Windows from Git Bash):

```sh
scripts/test-exipg.sh
```

It regenerates the two committed static grammars (`src/contentIO/src/staticEXIOptions.c` and
`src/grammarGen/xmlSchema/staticXmlSchema.c`, the same commands as `regen-static-grammars.sh`)
into a temporary directory and compares them with the committed files, ignoring the
AUTO-GENERATED timestamp line.

To read the grammars of a schema in text form, run exipg with `-text`, e.g.

```sh
bin/utils/exipg -text -schema=examples/simpleEncoding/exipe-test-xsd.exi,examples/simpleEncoding/exipe-test-types-xsd.exi,examples/simpleEncoding/exipe-test-nested-xsd.exi
```

## test-exipb.sh

Checks the binding generator by hand (it is not run in CI). Build first, then run from the exip
directory (on Windows from Git Bash):

```sh
scripts/test-exipb.sh
```

It compares exipb's output with the committed headers (`examples/simpleEncoding/exipe_types.h`,
and `tests/test-set/schemaInclude/main_types.h` for `xs:include`), and checks that exipb fails on
the bad include fixtures in `tests/test-set/schemaInclude`. After an intended change to the output,
regenerate the header and review its diff, e.g.

```sh
bin/utils/exipb tests/test-set/schemaInclude/main.xsd.exi > tests/test-set/schemaInclude/main_types.h
```

## run-leaks-tests.sh and run-leaks-examples.sh

Check for memory leaks on macOS with `leaks --atExit`, which comes with macOS. They run the same
cases as `run-valgrind-tests.sh` and `run-valgrind-examples.sh`, which are for Linux (valgrind does
not work on macOS). Build first, then run from the exip directory:

```sh
scripts/run-leaks-tests.sh
scripts/run-leaks-examples.sh
```

Each case prints one line, e.g. `Process 123: 0 leaks for 0 total leaked bytes.` A leak prints
its allocation stack and the script exits with 1.
