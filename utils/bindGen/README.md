# exipb - EXI binding generator

`exipb` reads EXI-encoded XSD schemas and writes C declarations for them: name
constants and plain C structs that hold the data of a document. It is in
development. Only the header of types is generated so far; the encode and decode
code is planned (see `info/CODE_GENERATION_VISION.md`).

## Usage

```
exipb [--help] [schema.xsd.exi ...] > schema.h
```

- The schemas must be EXI-encoded with prefixes preserved (the `.xsd.exi` files in
  `examples/simpleEncoding` are).
- Give every schema that is imported as well as the schema that imports it. There is
  no import loader; the files you pass are all that `exipb` knows.
- With no arguments it uses the three `examples/simpleEncoding/exipe-test-*xsd.exi`
  schemas, so run it from the repository root.
- Generated code goes to stdout. Progress and warnings go to stderr.
- The output is an include-guarded header. The guard is built from the first schema's file name
  (`exipe-test-xsd.exi` gives `EXIPB_EXIPE_TEST_XSD_H_`).
- The types in it are plain C and need no EXIP header. The namespace, element and attribute
  name constants (`NS_*_STR`, `ELEM_*_STR`, `ATTR_*_STR`) use the EXIP `String` type, so they
  sit in a section you turn on with `#define EXIPB_NAMES` before including the header. That
  section includes `procTypes.h` itself and declares the constants `static const`, so several
  files can include it.

Build it with `make utils` in `build/gcc`; the binary is `bin/utils/exipb`.

## How the generator works

```
schema.xsd.exi --> TreeTable --> binding model --> C emitters --> header
                  (shared with     (XSD meaning,     (C types and
                   exipg)           no C)             naming)
```

- The **TreeTable** is the parsed schema, built and linked by the same code `exipg`
  uses.
- The **binding model** (`bindModel.h`) holds what the schema says: types, fields,
  occurrence, enumerations, length facets, namespaces. It contains no C decisions, so
  another language backend could use it.
- The **C emitters** (`emitTypes.c`, `emitNames.c`) decide how that looks in C.

## What is generated

Names are the exact schema names. A name that is not a valid C identifier is made one
(`type-test` becomes `type_test`, a leading digit gets a `_`), and a C keyword gets a
trailing `_` (`int` becomes `int_`). Type collisions and namespaces are not handled yet.

| XSD | C |
|---|---|
| `int`, `long`, `short`, `byte`, `unsignedInt`, `boolean`, `float`, `double` | `int32_t`, `int64_t`, `int16_t`, `int8_t`, `uint32_t`, `bool`, `float`, `double` |
| optional such value (`minOccurs="0"`, or an attribute without `use="required"`) | a wrapper, e.g. `OptionalInt8 { int8_t value; bool exists; }` |
| `string` with `maxLength` or `length` | `char name[maxLength + 1]`; an optional one is empty when absent |
| `string` with no length facet | `char* name` (no size limit); `NULL` when absent. A warning is printed. |
| `base64Binary` | `Binary name` where `Binary { uint8_t* value; size_t len; }`; `value == NULL` when absent |
| `dateTime` | `DateTime`: a `struct tm` plus fractional seconds, time zone and a presence mask; wrapper `OptionalDateTime` |
| named `simpleType` with enumerations | `typedef enum`, with the values as the enumerators; wrapper `Optional_<name>` when used as optional |
| `maxOccurs` greater than 1 | `T name[N]` and `size_t nameCount` |
| `maxOccurs="unbounded"` | `T* name` and `size_t nameCount` |
| `complexType` with a sequence and attributes | a struct, sequence elements first, then attributes |
| element or attribute whose type is a complexType | a member of that struct type, declared before use; wrapper `Optional_<type>` when optional |
| `ref=` | the member takes its name and type from the element it refers to |
| global element with an inline `complexType` | a struct named after the element |
| `simpleContent` with `extension` | a struct with the text as the first member `value`, then the attributes |
| `choice` | a tag enum `<type>Choice` (first value `<type>_none`, the zero value), then `choiceType` and a `union` named `choice` |

Strings and `Binary` use an empty value or `NULL` for absent, so they have no wrapper.
An alternative of a choice is selected or not, so it never gets a wrapper either.

Name constants for namespaces, elements and attributes (`NS_*_STR`, `ELEM_*_STR`,
`ATTR_*_STR`) are emitted last, in the `EXIPB_NAMES` section; they are `String` values for
the encoder.

## Warnings

- `no maxLength, using char* (no size limit)` - a string member with no length facet.
- `maxOccurs is unbounded, using a pointer and a count (needs heap memory)` - an array
  with no limit; give it a `maxOccurs` number to get a fixed-size array.
- `facet '...' is ignored` - the schema constrains a member in a way the generator does
  not use yet (`pattern`, `whiteSpace`, `minLength`, `min`/`maxInclusive`/`Exclusive`,
  `totalDigits`, `fractionDigits`). The member is still generated, without the constraint.
- `unsupported element '...' (type '...')` - the member is written as a `TODO` comment
  in the struct and is not usable yet.
- `skipping complexType` - the content is not a plain sequence or choice (for example
  `complexContent`, `all`, or a choice that repeats); the type is written as a `TODO`.
- `recursive type, not supported in C yet` - a type contains itself; the output will not
  compile until this is supported.

## Not supported yet

- `all`, `group`, `attributeGroup`, `list`, `union`, `any`, `complexContent`, and
  `simpleContent` with `restriction`
- a choice with `maxOccurs` other than 1, and repeated alternatives inside a choice
- `fixed` and `default` values and `annotation` text (the shared parser drops them)
- facets other than `maxLength`, `length` and `enumeration` (`minLength`, `pattern`,
  `whiteSpace`, `min`/`maxInclusive`/`Exclusive`, `totalDigits`, `fractionDigits`) are
  ignored; each one is reported with a warning
- recursive types, and type name collisions across namespaces
- encode and decode code, and a `release` function for decoded data. `release` is planned to
  free what a struct owns (decoded `char*`, `Binary.value`, array buffers), not the struct
  itself, so it is safe on a stack struct. The name follows nanopb's `pb_release`.
