# Crash Report: crash_example

## 1. Description of the crash

`crash_example` prints `requesting n=0` and then terminates with signal 11 (SIGSEGV, exit status 139). The last line executed is `crash_example.c:32`:

```c
nums[0] = 42;
```

GDB stops on exactly this line (`Program received signal SIGSEGV ... main () at crash_example.c:32`). Valgrind reports:

```
Invalid write of size 4
   at main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
Process terminating with default action of signal 11 (SIGSEGV)
 Access not within mapped region at address 0x0
```

The message `nums[0]=...` on line 34 is never printed, because the process dies on line 32.

## 2. Root cause analysis

The causal chain, line by line:

1. `main` sets `int n = 0;` (line 25). The value is a constant, so the sequence below is the same on every run.
2. `nums = allocate_numbers(n);` (line 30) calls the function with `n = 0`.
3. Inside `allocate_numbers`, the guard `if (n <= 0) return NULL;` (lines 9-10) is true, so the function returns `NULL` **before** `malloc` is ever called (line 12 is never reached). No heap block is created for `nums`.
4. `nums` in `main` (a stack variable) now holds the value `0x0`.
5. `main` never checks the returned value. Line 32 `nums[0] = 42;` is evaluated as `*(nums + 0) = 42`, a 4-byte store to address `0x0`.
6. The MMU cannot translate address `0x0`: the first page of the process address space is deliberately left unmapped. The CPU raises a page fault, the kernel finds no mapping for that address and delivers SIGSEGV to the process.

**Root cause:** the NULL return value, which is the function's documented way to say "no array", is used as a valid pointer. The missing check is in `main` between line 30 and line 32. The segfault is only the final symptom of this.

## 3. Why the memory access is invalid

- **Category of undefined behavior:** null pointer dereference (CERT C rule EXP34-C, "Do not dereference null pointers"). Dereferencing a null pointer is undefined behavior in the C standard, so the compiler is allowed to assume it never happens. On Linux x86-64 it happens to become a SIGSEGV, because page 0 is unmapped.
- **Stack or heap?** Neither region holds the accessed memory.
  - The *pointer variable* `nums` is on the **stack** (in the frame of `main`) and is perfectly valid: it contains `NULL`.
  - The *target* of the write, address `0x0`, is not part of the stack, the heap, the data segment or any mapped region. There is no heap object involved at all, because `malloc` was never called by `allocate_numbers`.
  - Valgrind's wording "not stack'd, malloc'd or (recently) free'd" confirms this. (The `4,096 bytes in 1 blocks` in its heap summary is the internal stdout buffer allocated by `printf`, not `nums`.)
- It is an **invalid write**, not a read: the faulting instruction is the store of the value `42`.

## 4. Critique of AI suggestions

**AI tool used:** Claude, asked for possible causes and fixes of the segfault in `crash_example.c`. The suggestions below are the typical ones, and each was checked against the code and the Valgrind/GDB output.

| AI suggestion | Verdict | Why |
|---|---|---|
| "`malloc` failed (out of memory) and returned NULL, so `nums` is NULL." | **Incorrect** | `malloc` is never called. The NULL comes from the early `return NULL` at line 10 because `n <= 0`. Valgrind's heap summary shows no allocation for `nums`. |
| "Buffer overflow: the loop `arr[i] = (i + 1) * 7` writes past the end." | **Incorrect** | The loop is never executed, as `allocate_numbers` returns at line 10 before reaching it. The crashing line is in `main`, and Valgrind reports it as address `0x0`, not an address next to a block. |
| "Use-after-free of `nums`." | **Incorrect** | `free(nums)` is on line 36, which is after the crash and never executes. Valgrind would label such an address "free'd", but here it says address `0x0`. |
| "`nums` is NULL, and `main` dereferences it without checking the return value of `allocate_numbers`." | **Correct** | This is exactly the chain above. |
| "Segmentation fault happens because the pointer is wrong/invalid." | **Too vague** | The pointer is not random. It is exactly `NULL` (`0x0`), as a result of `n = 0`. "Invalid pointer" does not say which kind, so it does not explain anything. |
| Fix: "Change `n` to a positive number." | **Speculative / only hides the symptom** | It makes this run work, but the missing NULL check remains, and any other caller that passes `n <= 0` crashes in the same way. |

## 5. Suggested fix (optional, not applied)

Check the result before using it:

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    printf("  allocation failed or n <= 0\n");
    return 1;
}
nums[0] = 42;
```

This enforces the invariant "`nums` is dereferenced only if it points to a valid allocation", which is the actual violated assumption. The program itself was not modified for this analysis.
