# Enumeration index out of range

`enum-index.xsd` declares one global element whose type is an enumeration of three
values. Its index takes 2 bits, so the value 3 can occur in a corrupted stream although
no fourth value exists.

`enum-index.xsd.exi` is the schema encoded as schema-less EXI with Preserve.prefixes.
Used by `test_enum_index_out_of_range` in `tests/check_exip.c`.
