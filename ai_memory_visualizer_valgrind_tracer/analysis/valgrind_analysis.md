# Valgrind Analysis
 
## 1. Method
 
1. Compiled the programs with the provided Makefile
   (`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`). The `-g` flag lets
   Valgrind show file names and line numbers.
2. Ran Valgrind on `heap_example` and `aliasing_example` with:
 
```
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./heap_example
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./aliasing_example
```
 
   - `--leak-check=full`: details every leak and where the block was allocated.
   - `--show-leak-kinds=all`: shows all kinds of leaks (definitely, indirectly,
     possibly lost, still reachable).
   - `--track-origins=yes`: for uninitialized values, shows where they come from.
3. Used an AI tool to interpret the reports, only as a starting point.
4. Checked every AI explanation against the source code and the memory maps
   from Task 1 (`memory_maps.md`).
 
## 2. Summary of reported issues
 
| Program | Valgrind message | Classification | Memory object | Line |
|---------|------------------|----------------|---------------|------|
| heap_example | 6 bytes definitely lost | memory leak due to lost ownership | name string "Alice" (heap) | allocated line 21 |
| aliasing_example | Invalid read of size 4 | use-after-free (read) | `b[2]` in the freed 20-byte block | 42 |
| aliasing_example | Invalid write of size 4 | use-after-free (write) | `b[3]` in the freed 20-byte block | 44 |
| aliasing_example | Invalid read of size 4 | use-after-free (read) | `b[3]` in the freed 20-byte block | 45 |
| both | (none) | no use of uninitialized memory reported | - | - |
 
## 3. heap_example
 
### 3.1 Valgrind report (extract)
 
```
heap_example: allocations and a deliberate leak
HEAP SUMMARY:
    in use at exit: 6 bytes in 1 blocks
  total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated
 
6 bytes in 1 blocks are definitely lost in loss record 1 of 1
   at malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
   by person_new (heap_example.c:21)
   by main (heap_example.c:51)
 
LEAK SUMMARY:
   definitely lost: 6 bytes in 1 blocks
   indirectly lost: 0 bytes in 0 blocks
     possibly lost: 0 bytes in 0 blocks
   still reachable: 0 bytes in 0 blocks
ERROR SUMMARY: 1 errors from 1 contexts
```
 
### 3.2 The 5 heap allocations
 
| # | Allocation | Size | Freed? |
|---|------------|------|--------|
| 1 | stdout buffer (first `printf`, line 49) | 4,096 bytes | yes, at exit |
| 2 | `Person` struct for Alice (line 14) | 16 bytes | yes, by `person_free_partial` (line 41) |
| 3 | name "Alice" (line 21) | 6 bytes | **no** |
| 4 | `Person` struct for Bob (line 14) | 16 bytes | yes, `free(bob)` (line 67) |
| 5 | name "Bob" (line 21) | 4 bytes | yes, `free(bob->name)` (line 66) |
 
Total: 4,096 + 16 + 6 + 16 + 4 = 4,138 bytes, which matches
`total heap usage: 5 allocs, 4 frees, 4,138 bytes allocated`.
The `Person` struct is 16 bytes on 64-bit: an 8-byte pointer (`name`),
a 4-byte `int` (`age`) and 4 bytes of padding.
 
### 3.3 Issue: memory leak due to lost ownership
 
- **Type of error:** memory leak, "definitely lost".
- **Memory object:** the 6-byte heap block holding "Alice" (5 letters +
  `'\0'`), allocated by `malloc(len + 1)` at line 21 in `person_new`, called
  from line 51 (`alice = person_new("Alice", 30)`).
- **Ownership:** the only pointer to this block is `alice->name`, stored
  inside the `Person` struct, itself on the heap.
- **What goes wrong:** at line 69, `person_free_partial(alice)` only calls
  `free(p)` (line 41). It frees the struct but not `p->name`. Once the struct
  is freed, the field `name` no longer exists, so the last pointer to "Alice"
  is lost.
- **Why "definitely lost":** at exit, no pointer anywhere in memory (stack,
  globals or heap) points to this block. It can never be freed.
- **Why Bob does not leak:** lines 66 and 67 free `bob->name` first, then
  `bob`. Freeing the inside before the outside keeps ownership until the end.
- **Fix (not required):** in `person_free_partial`, call `free(p->name)`
  before `free(p)`.
 
## 4. aliasing_example
 
### 4.1 Valgrind report (extract)
 
```
==531== Invalid read of size 4
==531==    at 0x1092F5: main (aliasing_example.c:42)
==531==  Address 0x4a8c488 is 8 bytes inside a block of size 20 free'd
==531==    at 0x484B27F: free (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==531==    by 0x1092D1: main (aliasing_example.c:38)
==531==  Block was alloc'd at
==531==    at 0x4848899: malloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==531==    by 0x1091E4: make_numbers (aliasing_example.c:12)
==531==    by 0x109272: main (aliasing_example.c:30)
  reading b[2]=22
==531== Invalid write of size 4
==531==    at 0x109315: main (aliasing_example.c:44)
==531==  Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
==531== Invalid read of size 4
==531==    at 0x109323: main (aliasing_example.c:45)
==531==  Address 0x4a8c48c is 12 bytes inside a block of size 20 free'd
 
==534==   total heap usage: 2 allocs, 2 frees, 4,116 bytes allocated
==534== ERROR SUMMARY: 3 errors from 3 contexts (suppressed: 0 from 0)
```
 
### 4.2 Context (from memory_maps.md)
 
- `make_numbers` allocates a 20-byte block (5 `int`) at line 12.
- `b = a;` (line 34): `a` and `b` are aliases of the same heap block.
- `free(a);` (line 38): the block's lifetime ends, but `a` and `b` keep the
  old address. `b` is a dangling pointer.
 
### 4.3 Issue 1: Invalid read of size 4 (line 42)
 
- **Type of error:** use-after-free (read).
- **Memory object:** `b[2]`, 4 bytes (`int`) at offset 8 (2 x 4) inside the
  20-byte block. Valgrind: "8 bytes inside a block of size 20 free'd".
- **Lifetime violation:** the block was freed at line 38 through the alias
  `a`. Line 42 reads it through `b`, after its lifetime ended.
 
### 4.4 Issue 2: Invalid write of size 4 (line 44)
 
- **Type of error:** use-after-free (write).
- **Memory object:** `b[3]`, offset 12 (3 x 4). Valgrind: "12 bytes inside a
  block of size 20 free'd".
- **Lifetime violation:** `b[3] = 1234` writes into memory that belongs to the
  allocator again. A write is more dangerous than a read: it can corrupt the
  allocator's data or another object that reuses the block.
 
### 4.5 Issue 3: Invalid read of size 4 (line 45)
 
- **Type of error:** use-after-free (read).
- **Memory object:** `b[3]` again, offset 12.
- **Cause:** `printf("  wrote b[3]=%d\n", b[3])` reads the value back to print
  it, so the freed block is read a second time.
 
### 4.6 No leak
 
`2 allocs, 2 frees`: the 20-byte block was freed (line 38) and the stdout
buffer is freed at exit. The bug is not a leak but an access after free.
 
## 5. Use of uninitialized memory
 
Both programs were run with `--track-origins=yes`, and Valgrind reported no
"Conditional jump or move depends on uninitialised value" and no "Use of
uninitialised value". In `heap_example` and `aliasing_example`, every heap
byte is written before being read (the loops fill the arrays and copy the
name with its `'\0'`).
 
## 6. AI corrections
 
### AI correction 1: number of Valgrind errors
 
**AI claim:** "Lorsqu'il voit b[2], il détecte Invalid read of size 4. Puis
b[3] = 1234, il détecte Invalid write of size 4." (two errors).
 
**Evidence:** `ERROR SUMMARY: 3 errors from 3 contexts`, with an invalid read
at line 42, an invalid write at line 44 and an invalid read at line 45.
 
**Why it was wrong:** the AI forgot that line 45,
`printf("  wrote b[3]=%d\n", b[3])`, reads the freed block again.
 
**Correction:** there are three use-after-free accesses: read of `b[2]`,
write of `b[3]`, read of `b[3]`.
 
### AI correction 2: value read after free
 
**AI claim:** "On retrouve encore l'ancienne valeur : 22. C'est fréquent."
 
**Evidence:** normal run: `reading b[2]=-1530648385`. Under Valgrind:
`reading b[2]=22`.
 
**Why it was wrong:** the AI presented 22 as the usual result. 22 only
appears under Valgrind, because Valgrind does not reuse freed blocks right
away. In a normal run, the allocator reused the freed bytes and the value was
overwritten.
 
**Correction:** the value read after `free` is undefined behavior and
depends on the allocator. Valgrind changes this behavior, so the output under
Valgrind must not be taken as the normal behavior of the program.
 
### AI correction 3: "Tas (vide)" before malloc
 
**AI claim:** the heap is empty ("TAS (vide)") until the `malloc` in
`make_numbers`.
 
**Evidence:** `total heap usage: 2 allocs, 2 frees, 4,116 bytes allocated`.
4,116 = 4,096 (stdout buffer) + 20 (the array).
 
**Why it was wrong:** the AI ignored the heap allocation made by the C
library during the first `printf` (line 28).
 
**Correction:** the program makes 2 heap allocations, and the first one
(4,096 bytes) comes from `printf`, before `make_numbers` is called.
 
