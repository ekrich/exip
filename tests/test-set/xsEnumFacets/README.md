# Enumeration with other facets

`enum-facets.xsd` restricts `xs:string` with `xs:whiteSpace` followed by two enumerations.
The enumeration index used to advance on every facet, so the second value was written past
the end of the enumeration array and the first slot stayed uninitialized.

`enum-facets.xsd.exi` is the schema encoded as schema-less EXI with Preserve.prefixes
(produced with exip's serializer), as loaded by `generateSchemaInformedGrammars()` with
`SCHEMA_FORMAT_XSD_EXI`. Used by `test_enum_with_other_facets` in `tests/check_strict_grammar.c`.
