# Crash Report — crash_example.c

## 1. Description of the crash

| Item | Value |
|---|---|
| Program | `crash_example` (built with `-Wall -Wextra -Werror -pedantic -std=gnu89 -g`) |
| Signal | SIGSEGV (signal 11), shell exit status 139 (128 + 11) |
| Faulting line | `crash_example.c:32` — `nums[0] = 42;` |
| Faulting access | write of 4 bytes (one `int`) |
| Faulting address | `0x0` |
| Memory region | none: address 0 is not stack, not heap, it is an unmapped page |
| UB category | NULL pointer dereference (C89/C99 6.5.3.2: unary `*` on a null pointer is undefined) |

Evidence:

    $ ./crash_example
    crash_example: deterministic NULL dereference (segmentation fault)
      requesting n=0
    Segmentation fault (core dumped)

    valgrind ./crash_example
    Invalid write of size 4
       at 0x10928A: main (crash_example.c:32)
     Address 0x0 is not stack'd, malloc'd or (recently) free'd
    Process terminating with default action of signal 11 (SIGSEGV)
     Access not within mapped region at address 0x0

    gdb: Program received signal SIGSEGV
    #0  main () at crash_example.c:32
    32      nums[0] = 42;
    rax  0x0

Lines 34-37 (`printf nums[0]`, `free(nums)`, `return 0`) never execute.

## 2. Root cause

The root cause is **not** line 32. Line 32 is where the undefined behaviour becomes visible.
The root cause is the **missing NULL check on the return value of `allocate_numbers`** at line 30,
combined with calling it with `n = 0`.

`allocate_numbers` has a documented failure path: it returns `NULL` when `n <= 0` (line 9-10) or when
`malloc` fails (line 13-14). `main` treats the return value as always valid.

## 3. Full causal chain

    line 25  int n = 0;                       main frame (stack): nums = NULL, n = 0
    line 30  nums = allocate_numbers(n);      call with n = 0
      line 6-7   arr = NULL; i = 0;           allocate_numbers frame (stack)
      line 9     if (n <= 0)                  0 <= 0 -> true
      line 10    return NULL;                 malloc at line 12 is NEVER reached
                                              frame destroyed; NO heap block exists
    line 30  nums = NULL                      main.nums (stack) = 0x0
    line 32  nums[0] = 42;                    *(int *)(0x0 + 0*4) = 42
                                              CPU: 4-byte store to virtual address 0x0
                                              MMU: page 0 not mapped -> page fault
                                              kernel: fault in user mode, no mapping -> SIGSEGV
                                              default action: terminate (+ core dump)

## 4. Why the access is invalid

- `nums` is a valid stack variable (alive, in `main`'s frame). The variable itself is fine.
- Its **value** is the null pointer. A null pointer is guaranteed to compare unequal to the address
  of any object, so it points to **no object**. There is no lifetime to talk about: no object was
  ever created.
- `nums[0]` means `*(nums + 0)`. Dereferencing a null pointer is undefined behaviour in C.
- On Linux x86-64 the first pages of the address space (at least 0..`vm.mmap_min_addr`, 64 KiB by
  default) are never mapped, precisely so NULL dereferences fault immediately. That is why the
  crash is **deterministic**: with `n = 0` hardcoded, `nums` is always 0x0, and address 0x0 is
  always unmapped.

Stack vs heap: the pointer variable lives on the **stack**; the access targets **neither** stack nor
heap. No heap memory is involved at all, because no `malloc` was executed.

This is a different category from `aliasing_example`: there the pointer referred to a real heap block
whose lifetime had ended (use-after-free, does not crash, silently corrupts). Here the pointer never
referred to any object (null dereference, crashes immediately).

## 5. AI suggestions — critical evaluation

Prompt given to the AI: the source code + "this program segfaults, what are the possible causes and fixes?"

| # | AI suggestion | Verdict | Reason |
|---|---|---|---|
| 1 | `allocate_numbers(0)` returns NULL and line 32 dereferences it | **Correct** | Matches line 9-10 and Valgrind "Address 0x0" |
| 2 | `malloc(0)` returns NULL, causing the crash | **Incorrect** | `malloc` is never called: line 10 returns first. Also `malloc(0)` may return a non-NULL unique pointer in glibc, so even then it would not be guaranteed NULL |
| 3 | `malloc` may have failed because the system is out of memory | **Speculative / wrong here** | Possible in general, but `n = 0` is hardcoded so the `n <= 0` branch is always taken. The crash is deterministic, not environmental |
| 4 | Stack overflow | **Incorrect** | No recursion, tiny frames. Valgrind says the access is at address 0x0, not near the stack limit |
| 5 | `free(nums)` on NULL causes the crash | **Incorrect** | Line 36 is never reached. And `free(NULL)` is defined as a no-op by the C standard |
| 6 | The `printf` on line 34 crashes | **Incorrect** | gdb and Valgrind both stop at line 32, the write; line 34 is never executed |
| 7 | "The pointer is uninitialised" | **Incorrect** | `nums` is initialised to NULL at line 24 and then assigned NULL at line 30. Its value is fully determined, which is why the crash is deterministic. Valgrind reports no uninitialised-value error |

AI fix proposals:

| AI fix | Verdict |
|---|---|
| Check `if (!nums) return 1;` after line 30 | Correct, addresses the root cause |
| Change `n` to a positive value | Hides the bug for this input only; the missing check remains |
| Replace `malloc` with `calloc` | Irrelevant: no allocation happens |
| Set `nums = NULL` after `free` | Good practice, but unrelated to this crash |

## 6. Suggested fix (optional — NOT applied, code was not modified)

    nums = allocate_numbers(n);
    if (nums == NULL)
    {
        fprintf(stderr, "allocate_numbers(%d) failed\n", n);
        return 1;
    }
    nums[0] = 42;

Every caller of a function that can return NULL must check the result before dereferencing it
(CERT EXP34-C: do not dereference null pointers; MEM32-C: detect and handle allocation errors).
