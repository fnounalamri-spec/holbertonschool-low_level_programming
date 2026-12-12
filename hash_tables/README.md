# Hash tables

Exercises on hash tables in C, using the djb2 hash function and chaining to handle collisions.

| File | Description |
| --- | --- |
| hash_tables.h | header with the structs and all prototypes |
| 0-hash_table_create.c | creates a hash table |
| 1-djb2.c | djb2 hash function |
| 2-key_index.c | gives the index of a key |
| 3-hash_table_set.c | adds or updates an element |
| 4-hash_table_get.c | retrieves a value from a key |
| 5-hash_table_print.c | prints a hash table |
| 6-hash_table_delete.c | deletes a hash table |

## Compilation

```
gcc -Wall -pedantic -Werror -Wextra -std=gnu89 *.c -o hash
```
