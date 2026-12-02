# Valgrind Analysis

Tool: Valgrind 3.22.0 (Memcheck), run as `valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./program`. Programs were built with `-g` so each message shows file and line. The memory layouts referred to here are in `memory_maps.md`.

## Summary

| Program | Valgrind result | Classification |
|---------|-----------------|----------------|
| `stack_example` | 0 errors, no heap use | Clean: the program never allocates on the heap |
| `aliasing_example` | 3 errors | 2 invalid reads + 1 invalid write, all use-after-free of one freed block |
| `heap_example` | 1 error | 6 bytes definitely lost (leak due to lost ownership) |

No program produced "Conditional jump depends on uninitialised value" or any other use of uninitialised memory (`--track-origins=yes` had nothing to report).

## 1. aliasing_example: 3 errors, one root cause

The heap block: 20 bytes (`5 * sizeof(int)`) allocated at `make_numbers` (aliasing_example.c:12), called from `main` (line 30), and freed at line 38 with `free(a)`. `a` and `b` are aliases of the same address (`b = a`, line 34), so after `free(a)` the pointer `b` is dangling.

### Error 1: Invalid read of size 4, aliasing_example.c:42

```
Invalid read of size 4
   at main (aliasing_example.c:42)
 Address 0x4a7f088 is 8 bytes inside a block of size 20 free'd
   at free ... by main (aliasing_example.c:38)
 Block was alloc'd at malloc ... by make_numbers (aliasing_example.c:12) ... by main (aliasing_example.c:30)
```

- **Type:** use-after-free (read).
- **Memory object:** the 20-byte heap block. "8 bytes inside" = offset 8 = `b[2]` (index 2 times 4 bytes).
- **Misuse:** `printf("reading b[2]=%d\n", b[2])` reads through the alias `b` after the block's lifetime ended at line 38. Freeing through `a` also invalidated `b`.

### Error 2: Invalid write of size 4, aliasing_example.c:44

- **Type:** use-after-free (write).
- **Memory object:** the same block, "12 bytes inside" = offset 12 = `b[3]`.
- **Misuse:** `b[3] = 1234;` writes to memory that already belongs to the allocator again. This is the most dangerous of the three because it can corrupt the allocator's metadata or another object that reuses the block.

### Error 3: Invalid read of size 4, aliasing_example.c:45

- **Type:** use-after-free (read).
- **Memory object:** the same block, offset 12 (`b[3]`).
- **Misuse:** `printf("wrote b[3]=%d\n", b[3])` reads back the value that was just written. It is a separate error because it is a separate access (the read is line 45, the write is line 44).

**Not a leak:** `HEAP SUMMARY` shows 2 allocs / 2 frees and "All heap blocks were freed". The block was freed exactly once, the problem is only that it was used after that. (The second allocation is the internal buffer of `printf`/stdout.)

## 2. heap_example: 6 bytes definitely lost (leak due to lost ownership)

```
6 bytes in 1 blocks are definitely lost in loss record 1 of 1
   at malloc ... by person_new (heap_example.c:21)
   by main (heap_example.c:51)
```

- **Type:** definitely lost. At exit there is no pointer left anywhere that points to the block.
- **Memory object:** the `name` buffer of `alice` (6 bytes = `"Alice"` plus `'\0'`), allocated at `person_new` line 21 and called from `main` line 51 (`alice = person_new("Alice", 30)`).
- **Misuse:** `person_free_partial(alice)` (line 69) frees only the `Person` struct. `alice->name` was the only pointer to the name buffer and it lived inside the struct, so when the struct was freed the last pointer to the buffer vanished. Ownership of the buffer was never released first.
- **Why Bob is not reported:** `free(bob->name); free(bob);` frees the inner buffer first and then the struct.
- **Counts check:** 5 allocs and 4 frees. Allocations are 2 structs, 2 names and the stdout buffer. Frees are bob name, bob, alice struct and stdout buffer. The one missing free is Alice's name.
- There is no "indirectly lost" entry because no lost block contained a pointer to another block. "Still reachable" is 0.

## 3. stack_example: no errors

0 errors, and no heap summary beyond printf's buffer. All variables live in stack frames and are popped automatically, so there is nothing to free or leak. This confirms the stack/heap distinction in `memory_maps.md`: Valgrind cannot report a leak or use-after-free on memory that never came from `malloc`.

## 4. AI explanation that was incorrect

**AI tool used:** Claude, asked to interpret the Valgrind output for `aliasing_example` and `heap_example` as a starting point.

**AI claim 1:** "Valgrind reports two errors in `aliasing_example`: the read `b[2]` and the write `b[3]`."

- **Why it is incorrect:** Valgrind reported **three** errors. The AI overlooked line 45 (`printf` reading `b[3]` back), which is a separate invalid read at offset 12. I checked this by counting the contexts in `ERROR SUMMARY: 3 errors from 3 contexts` and matching each `at main (aliasing_example.c:N)` line to the source.
- **Correction:** 2 invalid reads (lines 42 and 45) and 1 invalid write (line 44).

**AI claim 2:** "Since `b[2]` is an invalid read, the program must print garbage."

- **Why it is incorrect:** Under Valgrind the program printed `reading b[2]=22`, the old value. Valgrind keeps freed blocks in quarantine, so the data was not overwritten. In a normal run (without Valgrind) the same line printed `115315996`, because glibc reused the start of the block. The value is unspecified, but the access is invalid in both cases.
- **Correction:** whether the value looks right says nothing about whether the access is valid. Valgrind reports the access because the block's lifetime ended, not because the value is wrong.

**AI claim 3:** "`heap_example` leaks Alice's struct, because `person_free_partial` only frees part of the data."

- **Why it is incorrect (partially):** the struct is freed. What leaks is the 6-byte **name buffer** that the struct pointed to. Valgrind says `6 bytes`, which is the size of `"Alice"` plus `'\0'`, whereas a `Person` struct is 16 bytes. I checked this against `heap_example.c:21` in the stack trace, which is the `malloc` for the name, not for the struct (line 14).
- **Correction:** the lost object is `alice->name`, a leak due to lost ownership, since the only pointer to it was inside the freed struct.
