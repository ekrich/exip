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
bin/utils/exipg -text -schema=examples/simpleEncoding/exipe-test.xsd.exi,examples/simpleEncoding/exipe-test-types.xsd.exi,examples/simpleEncoding/exipe-test-nested.xsd.exi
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

## run-memory-checks.sh

Checks exipd and exipe for memory leaks and memory errors, on malformed input and on the
examples. On macOS it uses `leaks --atExit`, which comes with macOS; on Linux it uses valgrind
(valgrind does not work on macOS). Build first, then run from the exip directory:

```sh
scripts/run-memory-checks.sh
```

Each case prints one line (`leaks`: e.g. `Process 123: 0 leaks for 0 total leaked bytes.`,
valgrind: `no memory errors`). A leak or memory error prints the report and the script exits with 1.

## create-user-doc.sh and install-tectonic.sh

`create-user-doc.sh` builds the user guide PDF from `docs/user/exip.tex` with
[Tectonic](https://tectonic-typesetting.github.io) and moves it to `docs/www/exip-user-guide.pdf`.
`install-tectonic.sh` installs Tectonic into `/usr/local/bin` on Linux x86_64; CI uses it.

CI builds the guide on pull requests that change it (`.github/workflows/user-guide.yml`) and builds
and publishes it on main (`.github/workflows/ci.yml`).

## clangfmt

Formats the C code with `clang-format` (`.clang-format` at the repo root: WebKit style, includes
in one sorted block). The style follows the [WebKit Code Style Guidelines](https://webkit.org/code-style-guidelines/),
except that pointers are written `Type* p` in C too. Includes follow the guide (the file's own
header first, the rest sorted), but like most of the original EXIP code they form one block without
blank lines, with system headers `<...>` before the project's `"..."` headers. If includes must
come first, put a comment above them saying why and one after them: `clang-format` sorts each side of
a comment separately (see `include/procTypes.h`, where Newlib on Zoul needs `<stdio.h>` first for `_REENT`).

```sh
scripts/clangfmt              # format all tracked .c and .h files in place
scripts/clangfmt src/x.c      # format only these files
scripts/clangfmt --test       # check only (CI): report files that need formatting, lines over 120 and tabs
```

The `clang-format` version is pinned in `scripts/requirements.txt`, so everyone, CI included,
formats the same way; a locally installed `clang-format` is not used. The script runs it through
`uvx` ([uv](https://docs.astral.sh/uv/)) or `pipx`, which download it on first use; install one
of them. Dependabot opens a PR when a new `clang-format` is released.

Both modes also warn about each tab and exit 1. `clang-format` turns tabs in code into spaces, but it
leaves whitespace inside comments, strings and `#if 0` blocks alone. `.editorconfig` sets spaces for
C files; install your editor's [EditorConfig](https://editorconfig.org) plugin if it doesn't read it.

The WebKit default format allows any line length and doesn't wrap, so both modes warn about each
line over 120 columns and exit 1; wrap those lines by hand. Break after `(` or `,`, or before an
operator (`&&`, `||` start the next line): a break after an operator is joined back into one line.
When you split a string, put the space at the start of the next piece (`"... a"` / `" b ..."`):
a leading space is easy to see, a trailing one is easy to miss, and a missing space joins two words.
When a trailing `//` comment makes a line too long, move it to its own line above the code.
In a multi-line initializer, put a comma after the last member too. In a nested list the comma keeps
the closing `},` on its own line (without the comma, `clang-format` moves the `}` up onto the last
member's line); the outer `};` stays on its own line anyway, but add the comma there too for
consistency. The comma also makes adding a member later a one-line diff (Go requires the comma,
rustfmt and Prettier add one by default). `clang-format` can't add the comma for C, so this is up to you.
The comma forces `clang-format` to wrap: each member goes on its own line and the `}` on the next,
even if the list could fit on one line.

```c
        .type_test = {
            .choiceType = basicType_bool,
            .choice = { .bool_ = true },
            .id = { .value = 1001, .exists = true },        // ends the nested list
        },
        .extendedTypeTest = { .value = types, .exists = true },  // ends the outer list, before };
    };
```
