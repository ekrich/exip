# Schema with only a simple-typed global element

`simple-type-only.xsd` declares one global element of type `xs:string`. Its grammars are
only the built-in simple type grammars, so `staticGrCount == SIMPLE_TYPE_COUNT`, which
`freeAllMem` used to take for the schema-less / built-in-types schema that a stream
allocates itself. The caller's schema was then freed when the first stream was closed.

`simple-type-only.xsd.exi` is the schema encoded as schema-less EXI with Preserve.prefixes
(produced with exip's serializer). Used by `test_simple_type_only_schema_reuse` in
`tests/check_exip.c`.
