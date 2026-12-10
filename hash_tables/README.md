# C - Hash tables

A hash table implementation in C using chaining (linked lists) to handle
collisions, with the djb2 hash function.

## Files

| File | Description |
| ---- | ----------- |
| `hash_tables.h` | Header: data structures and prototypes |
| `0-hash_table_create.c` | `hash_table_create` - creates a hash table |
| `1-djb2.c` | `hash_djb2` - djb2 hash function |
| `2-key_index.c` | `key_index` - index of a key in the array |
| `3-hash_table_set.c` | `hash_table_set` - adds or updates an element |
| `4-hash_table_get.c` | `hash_table_get` - retrieves a value by key |
| `5-hash_table_print.c` | `hash_table_print` - prints a hash table |
| `6-hash_table_delete.c` | `hash_table_delete` - frees a hash table |

## Compilation

```
gcc -Wall -Werror -Wextra -pedantic -std=gnu89 *.c -o hash_table
```
