# Memory Maps

Programs analysed: `stack_example.c`, `aliasing_example.c`, `heap_example.c` (built with `-g`, run normally, heap/aliasing also checked with Valgrind). Addresses are from one run on x86-64 Linux with ASLR, so they change between runs. Only their relative layout matters.

## 1. stack_example.c: recursion and stack frames

**Stack (all memory here is stack; this program never calls malloc).**

Each call to `walk_stack(depth, 3)` creates one frame holding `depth`, `max_depth` and `marker`. Each call to `dump_frame` then creates a temporary frame on top of it holding `local_int`, `local_buf[16]` and `p_local`.

| depth | &marker | &local_int (inside dump_frame) | marker |
|-------|---------|-------------------------------|--------|
| 0 | 0x7ffef6c53974 | 0x7ffef6c53924 | 0 |
| 1 | 0x7ffef6c53944 | 0x7ffef6c538f4 | 10 |
| 2 | 0x7ffef6c53914 | 0x7ffef6c538c4 | 20 |
| 3 | 0x7ffef6c538e4 | 0x7ffef6c53894 | 30 |

- Every deeper call sits at a **lower** address (the stack grows downward). The distance between consecutive `walk_stack` frames is 0x30 = 48 bytes.
- `p_local` is an alias of `local_int` inside the same frame: both print the same address. It is valid only while that `dump_frame` call is running.
- Lifetimes: `marker` of depth N lives from the entry of `walk_stack(N)` until it returns, so it is still alive at the `[exit]` print (same address and value as at `[enter]`). `local_int`, `local_buf`, `p_local` live only during one `dump_frame` call. The `exit` dump of depth N reuses the same stack addresses as the `enter` dump because the earlier `dump_frame` frame was already popped and the new one is created at the same position.
- After `walk_stack(3)` returns, the frames of depth 3, 2, 1 are popped in reverse order (LIFO). Their addresses are not "deleted", but they are no longer valid to use.

## 2. aliasing_example.c: aliasing and use-after-free

**Stack:** `main` frame with `a`, `b`, `n`. `make_numbers` frame (`i`, `arr`, parameter `n`) exists only during the call.
**Heap:** one block of `5 * sizeof(int)` = 20 bytes, filled with `0, 11, 22, 33, 44`.

Step by step:

1. `a = make_numbers(5)`: `arr` (stack, inside `make_numbers`) receives the address of the malloc block, is returned, and its value is copied into `a`. The `arr` variable dies when the function returns, but the heap block stays alive.
2. `b = a;` copies the pointer value. `a` and `b` are **aliases**: two stack variables holding the same heap address (`a=0x55e54771a2b0 b=0x55e54771a2b0` in the run). There is still **one** heap block and one owner responsible for freeing it.
3. `free(a);` ends the life of the block. Both `a` and `b` still contain the old address. Freeing through `a` also invalidates `b`, since they refer to the same block. `b` is now a **dangling pointer**.
4. `b[2]` (read) is a use-after-free (invalid read of size 4). `b[3] = 1234` (write) is a use-after-free (invalid write of size 4). Both are undefined behavior.

Observed output of the read in my run: `reading b[2]=115315996`, not `22`. After `free`, the allocator reuses the first bytes of the block for its own bookkeeping, so the old value is overwritten. The value is unspecified and can differ between runs and libc versions.

Ownership: the pointer that is passed to `free` is the one that releases the memory, and from that moment no alias may be used. Fix: set `a = NULL; b = NULL;` after `free`, or do not keep `b` after the free.

## 3. heap_example.c (optional): allocations and a leak

**Heap, per `person_new`:** two blocks. A `Person` struct (16 bytes on x86-64: 8 for `name`, 4 for `age`, 4 padding) and a separate char buffer for the name (6 bytes for `"Alice"`, 4 for `"Bob"`). `p->name` on the heap points to the second block.

- `alice` and `bob` (stack, in `main`) each own one struct, and each struct owns its name buffer.
- Bob is released correctly: `free(bob->name)` first, then `free(bob)`. (Reversed order would lose the pointer to the name.)
- Alice is released with `person_free_partial`, which frees only the struct. The 6-byte name buffer is now unreachable. Valgrind confirms: `6 bytes in 1 blocks are definitely lost` (allocated at `person_new`, heap_example.c:21, called from main:51).

## 4. AI error case

**AI tool used:** Claude (asked to generate step-by-step memory maps for `aliasing_example.c` and `heap_example.c`). The two claims below are the typical statements to check, and I verified each one by running the programs.

**Claim A (aliasing_example.c):** "After `free(a)`, `b[2]` still holds 22, because `free` only marks the block as available and does not erase it. So the read is harmless and just prints 22."

- Why it is wrong/misleading: reading freed memory is undefined behavior whether or not the value happens to survive. In my run it printed `115315996`, because the allocator reused the start of the block. Valgrind also reports it as `Invalid read of size 4`. The AI treated "usually still holds the old data" as a guarantee.
- Correction: `b` is a dangling alias of `a`; both `b[2]` and `b[3] = 1234` are invalid accesses to freed heap memory, and their results can't be relied on.

**Claim B (heap_example.c):** "All memory is released: `person_free_partial` frees alice, so there is no leak."

- Why it is wrong: `person_free_partial` frees only the struct and not `alice->name`. The name buffer is a separate heap block, so it is leaked.
- Evidence: Valgrind `--leak-check=full`: `6 bytes in 1 blocks are definitely lost` at `person_new (heap_example.c:21)`.
- Correction: free `p->name` before `free(p)`, as is done for `bob`.
