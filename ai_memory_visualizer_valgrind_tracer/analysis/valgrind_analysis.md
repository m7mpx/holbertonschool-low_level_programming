# Valgrind Analysis

Command used for every program:

    valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./<program>

Build: `-Wall -Wextra -Werror -pedantic -std=gnu89 -g` (debug symbols, so Valgrind shows `file:line`).
`aliasing_example.c` does not compile with GCC 12+ and `-Werror` (`-Werror=use-after-free`),
so it was rebuilt once with `gcc -g -std=gnu89` to observe it at run time.

## Summary

| Program | Valgrind report | Classification | Memory object | Region |
|---|---|---|---|---|
| stack_example | 0 errors | none | - | stack |
| heap_example | 6 bytes in 1 block definitely lost | leak due to lost ownership | `alice->name` ("Alice\0") | heap |
| aliasing_example | Invalid read of size 4 (line 42) | use-after-free (read) | H1, offset 8 (`b[2]`) | heap |
| aliasing_example | Invalid write of size 4 (line 44) | use-after-free (write) | H1, offset 12 (`b[3]`) | heap |
| aliasing_example | Invalid read of size 4 (line 45) | use-after-free (read) | H1, offset 12 (`b[3]`) | heap |
| crash_example | Invalid write of size 4 (line 32) + SIGSEGV | NULL pointer dereference | `nums` == NULL | neither (address 0 is unmapped) |

No "Conditional jump or move depends on uninitialised value(s)" or "Use of uninitialised value"
was reported by any program: every heap byte that is read was written first
(`make_numbers` and `person_new` fill their blocks before returning).

---

## 1. heap_example.c — leak due to lost ownership

    HEAP SUMMARY:
        in use at exit: 6 bytes in 1 blocks
      total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated
    6 bytes in 1 blocks are definitely lost in loss record 1 of 1
       at 0x4846828: malloc (vgpreload_memcheck-amd64-linux.so)
       by 0x109211: person_new (heap_example.c:21)
       by 0x1092FA: main (heap_example.c:51)

**Type:** memory leak, category "definitely lost".

**Object:** the block allocated at line 21, `p->name = malloc(len + 1)`, during the call at line 51
(`person_new("Alice", 30)`). Size 6 = `strlen("Alice") + 1`. That is `alice->name`.

**Ownership chain:**

    main.alice (stack) -> P1 (heap, 16 B, Person) -> P1.name -> N1 (heap, 6 B, "Alice\0")

The only pointer to N1 is stored **inside** P1.

**Misuse:** line 69 calls `person_free_partial(alice)`, which does `free(p)` only.
When P1 is freed, the field `P1.name` stops existing, so the last pointer to N1 is destroyed while
N1 is still allocated. N1 can never be freed again: ownership was lost.

**Why "definitely" and not "indirectly":** "indirectly lost" means a block reachable only from
another *leaked* block. P1 is not leaked (it was freed), so no leaked block points to N1.
No pointer anywhere in memory points to N1, so it is "definitely lost".

**Counts:** 5 allocs = P1, N1 (Alice), P2, N2 (Bob), and the 4096-byte stdout buffer created by
`printf`. 4 frees = N2, P2, P1, stdout buffer. Unfreed: N1.

**Bob is not leaked:** lines 66-67 free `bob->name` first, then `bob`. The inner block is freed
while the pointer to it is still readable.

---

## 2. aliasing_example.c — use-after-free through an alias

    Invalid read of size 4
       at 0x1092F5: main (aliasing_example.c:42)
     Address 0x4a7c088 is 8 bytes inside a block of size 20 free'd
       at 0x484988F: free (vgpreload_memcheck-amd64-linux.so)
       by 0x1092D1: main (aliasing_example.c:38)
     Block was alloc'd at
       at 0x4846828: malloc (vgpreload_memcheck-amd64-linux.so)
       by 0x1091E4: make_numbers (aliasing_example.c:12)
       by 0x109272: main (aliasing_example.c:30)

    Invalid write of size 4
       at 0x109315: main (aliasing_example.c:44)
     Address 0x4a7c08c is 12 bytes inside a block of size 20 free'd
       (same free / alloc stacks)

    Invalid read of size 4
       at 0x109323: main (aliasing_example.c:45)
     Address 0x4a7c08c is 12 bytes inside a block of size 20 free'd
       (same free / alloc stacks)

    All heap blocks were freed -- no leaks are possible
    ERROR SUMMARY: 3 errors from 3 contexts

**Object:** H1, the 20-byte block (`5 * sizeof(int)`) allocated at line 12 in `make_numbers`,
returned to `main` and stored in `a` (line 30).

**How to read the report (each part maps to one event in the object's life):**

| Valgrind part | Event | Line |
|---|---|---|
| "Block was alloc'd at ... make_numbers:12" | H1 lifetime begins | 12 |
| "free'd at ... main:38" | H1 lifetime ends (`free(a)`) | 38 |
| "at main:42 / 44 / 45" | access after the lifetime ended | 42, 44, 45 |
| "size 4" | one `int` is read/written | - |
| "8 bytes inside" | `b[2]` = base + 2*4 | 42 |
| "12 bytes inside" | `b[3]` = base + 3*4 | 44, 45 |

Address check: `0x4a7c088 - 0x4a7c080 = 8` and `0x4a7c08c - 0x4a7c080 = 12`.

**Misuse:** `b = a` (line 34) copies the address, not the block. `a` is the owner and `b` is an alias.
`free(a)` ends the lifetime of H1 for **every** pointer that holds its address. `free` cannot modify
`a` or `b` (pass by value), so both still contain `0x4a7c080` and both are dangling.
Lines 42, 44 and 45 dereference the dangling alias `b`.

- line 42: use-after-free **read**
- line 44: use-after-free **write** (the most dangerous: it modifies memory the allocator owns again)
- line 45: use-after-free **read** of the value just written

**Not reported:** line 40, `printf("%p", (void *)b)`, only reads the pointer variable `b` (on the
stack, still alive). It does not access H1, so Valgrind is silent. Copying a dangling pointer is not
a memory access to the freed block.

**Why it is not a leak:** H1 was freed exactly once. "All heap blocks were freed" is correct.
The bug is accessing memory after its lifetime, not failing to release it.

**Why output differs with and without Valgrind:**

- Native: `reading b[2]=-245853887`. glibc put the freed 20-byte chunk in the tcache and wrote its
  `next` pointer (bytes 0-7) and `key` (bytes 8-15) into the user area. `b[2]` reads the low half of `key`.
- Valgrind: `reading b[2]=22`. Valgrind replaces malloc/free and keeps freed blocks in a quarantine
  queue without reusing them, so the stale value is still there, and every access is flagged.

---

## 3. crash_example.c — NULL pointer dereference

    Invalid write of size 4
       at 0x10928A: main (crash_example.c:32)
     Address 0x0 is not stack'd, malloc'd or (recently) free'd

    Process terminating with default action of signal 11 (SIGSEGV)
     Access not within mapped region at address 0x0
       at 0x10928A: main (crash_example.c:32)

    HEAP SUMMARY:
        in use at exit: 4,096 bytes in 1 blocks
      total heap usage: 1 allocs, 0 frees, 4,096 bytes allocated
    still reachable: 4,096 bytes in 1 blocks

**Type:** invalid write of size 4 to address 0x0, which is a NULL pointer dereference.

**Object:** none. "not stack'd, malloc'd or (recently) free'd" means address 0 belongs to no stack
frame, no heap block, and no recently freed block. `nums` holds NULL because `allocate_numbers(0)`
returns NULL at line 10 (`if (n <= 0) return NULL;`) and the caller never checks it.

**Difference from aliasing_example:** there, the address was a real heap block whose lifetime had
ended (Valgrind names the block, its alloc site and free site). Here, the address never referred to
any object, so Valgrind cannot name one.

**"still reachable: 4,096 bytes":** this is the stdout buffer allocated by the first `printf`. The
process is killed by SIGSEGV before `exit()` flushes and frees it. It is a side effect of the crash,
not a bug in the program. No `malloc` from the program itself ran (n=0 returns before line 12).

Full causal chain: see `crash_report.md`.

---

## 4. stack_example.c — clean

    All heap blocks were freed -- no leaks are possible
    ERROR SUMMARY: 0 errors from 0 contexts

Every local (`marker`, `local_int`, `local_buf`, `p_local`) is accessed only while its frame is alive,
and no stack address escapes its frame. Memcheck does not check stack buffer overflows inside a
frame anyway, but none exist here (`local_buf[16]`, only indices 0 and 1 are written).

---

## 5. AI explanations checked against the code

### AI error 1 — "aliasing_example leaks 20 bytes because `b` still points to the block"

**AI claim:** since `b` still holds the address after `free(a)`, the block is "still referenced"
and is reported as a leak.

**Why it is wrong:** a leak is allocated memory with no reachable pointer at exit. H1 was freed at
line 38, so it is not allocated at exit. A dangling pointer to freed memory does not keep the block
alive. Valgrind confirms: "All heap blocks were freed -- no leaks are possible". The real errors are
3 use-after-free accesses.

### AI error 2 — "heap_example: 16 bytes indirectly lost (the Person) plus 6 bytes"

**AI claim:** Alice's `Person` struct is also leaked, and `name` is "indirectly lost" through it.

**Why it is wrong:** `person_free_partial` does call `free(p)`, so P1 (16 bytes) is freed. Only N1
(6 bytes) remains. Because the block that held the pointer to N1 was freed, not leaked, N1 is
"definitely lost", not "indirectly lost". Valgrind shows exactly one record: 6 bytes definitely lost.

### AI error 3 — "the 4,096 bytes still reachable in crash_example are a leak in allocate_numbers"

**Why it is wrong:** `allocate_numbers(0)` returns at line 10 before `malloc` at line 12 ever runs.
The 4096-byte block is libc's stdout buffer, allocated by `printf` and not freed because SIGSEGV
killed the process before the normal exit path.

### AI error 4 — "the `printf` on line 40 is also a use-after-free"

**Why it is wrong:** line 40 prints the value of `b` (an address), it does not dereference it.
Only reads/writes **through** the pointer touch the freed block. Valgrind reports lines 42, 44, 45
only, which confirms this.
