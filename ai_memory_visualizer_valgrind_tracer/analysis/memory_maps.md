# Memory Maps

## 1. stack_example.c

Stack grows downward. `&marker` drops by 0x30 (48 bytes) per recursion level:
d0=...ec64, d1=...ec34, d2=...ec04, d3=...ebd4.

Max depth (live frames):

    [main]
    [walk_stack d=0] marker=0   (...ec64)  suspended line 26
    [walk_stack d=1] marker=10  (...ec34)  suspended line 26
    [walk_stack d=2] marker=20  (...ec04)  suspended line 26
    [walk_stack d=3] marker=30  (...ebd4)  running
    [dump_frame d=3] local_int=103 (...eb84), local_buf="D" (...eb90), p_local=...eb84 -> local_int

- `local_int`, `local_buf`, `p_local`: stack, live only during one `dump_frame` call.
- `marker`: stack, one separate object per `walk_stack` frame, dies when that call returns.
- `"enter"`/`"exit"`: string literals, read-only data, static lifetime.
- `p_local` aliases `local_int` in the same frame: safe, never escapes.
- No heap used. Valgrind: 0 errors.

## 2. aliasing_example.c

    a = make_numbers(5):  a -> H1 (heap, 20 B) = 0 11 22 33 44   owner: a
    b = a:                a, b -> H1   (only the address is copied)   alias: b
    free(a):              a, b still = 0x...2b0 -> H1 FREED  (both dangling)
    b[2] read  (line 42): invalid read 4, 8 bytes inside freed block of 20
    b[3]=1234  (line 44): invalid write 4, 12 bytes inside freed block
    b[3] read  (line 45): invalid read 4

- `arr` in `make_numbers` is stack and dies at return; H1 survives (heap).
- Native run printed `b[2]=-245853887`: glibc tcache stored its `next` pointer
  (bytes 0-7) and `key` (bytes 8-15) inside the freed block.
- Under Valgrind it printed `22`: Valgrind does not reuse freed blocks.
- `b[3]=1234` overwrites the tcache key, which corrupts allocator metadata.
- No leak: 1 malloc, 1 free.
- GCC 12+ with `-Werror` refuses to compile it (`-Werror=use-after-free`).
- Fix: do not use `b` after `free(a)`; set both `a = NULL; b = NULL;`.

## 3. heap_example.c

    alice -> P1 {name -> N1 "Alice\0" 6 B, age 30}
    bob   -> P2 {name -> N2 "Bob\0"   4 B, age 41}

`person_free_partial(alice)` frees P1 only, so N1 becomes unreachable.
Valgrind: 6 bytes definitely lost (heap_example.c:21).

## 4. AI mistakes corrected

1. **AI:** "after free, b[2] still prints 22." **Wrong:** the native run printed
   -245853887 because glibc reuses the freed bytes. Reading freed memory is undefined behaviour.
2. **AI:** "free(a) sets a to NULL." **Wrong:** C passes by value, so `free` cannot change `a`.
   Both `a` and `b` stay dangling.
3. **AI:** "dump_frame stays on the stack during recursion." **Wrong:** it returns
   before the recursive call. `walk_stack d+1` reuses its memory (the stride is 0x30, one frame).
4. **AI:** "same address at exit = same local_int." **Wrong:** a new call creates a new object
   at the same address.
