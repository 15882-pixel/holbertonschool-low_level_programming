# Memory Maps
 
## 1. Method
 
1. Compiled the programs with the provided Makefile
   (`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`).
2. Ran each program normally and saved the output.
3. Asked an AI tool for a step-by-step memory map of each program.
4. Checked every AI claim against the real output (and Valgrind when needed).
5. Corrected the wrong, vague or missing parts.
 
## 2. stack_example
 
### 2.1 Real output (evidence)
 
```
stack_example: recursion and stack frames
[enter] depth=0
  &local_int=0x7ffe84f901e4  p_local=0x7ffe84f901e4  local_int=100
  local_buf=0x7ffe84f901f0  local_buf[0]=A
  &marker=0x7ffe84f90234  marker=0
[enter] depth=1
  &local_int=0x7ffe84f901b4  p_local=0x7ffe84f901b4  local_int=101
  local_buf=0x7ffe84f901c0  local_buf[0]=B
  &marker=0x7ffe84f90204  marker=10
[enter] depth=2
  &local_int=0x7ffe84f90184  p_local=0x7ffe84f90184  local_int=102
  local_buf=0x7ffe84f90190  local_buf[0]=C
  &marker=0x7ffe84f901d4  marker=20
[enter] depth=3
  &local_int=0x7ffe84f90154  p_local=0x7ffe84f90154  local_int=103
  local_buf=0x7ffe84f90160  local_buf[0]=D
  &marker=0x7ffe84f901a4  marker=30
[exit] depth=3
  &local_int=0x7ffe84f90154  p_local=0x7ffe84f90154  local_int=103
  local_buf=0x7ffe84f90160  local_buf[0]=D
  &marker=0x7ffe84f901a4  marker=30
[exit] depth=2
  &local_int=0x7ffe84f90184  p_local=0x7ffe84f90184  local_int=102
  local_buf=0x7ffe84f90190  local_buf[0]=C
  &marker=0x7ffe84f901d4  marker=20
[exit] depth=1
  &local_int=0x7ffe84f901b4  p_local=0x7ffe84f901b4  local_int=101
  local_buf=0x7ffe84f901c0  local_buf[0]=B
  &marker=0x7ffe84f90204  marker=10
[exit] depth=0
  &local_int=0x7ffe84f901e4  p_local=0x7ffe84f901e4  local_int=100
  local_buf=0x7ffe84f901f0  local_buf[0]=A
  &marker=0x7ffe84f90234  marker=0
```
 
Valgrind (heap summary):
 
```
==526==   total heap usage: 1 allocs, 1 frees, 4,096 bytes allocated
```
 
### 2.2 Step-by-step memory map
 
The stack grows toward lower addresses. The program's own code makes no
heap allocation.
 
**Step 1 - main calls walk_stack(0, 3)**
- New frame `walk_stack` depth 0: parameters `depth = 0`, `max_depth = 3`,
  local `marker = 0` at `0x7ffe84f90234`.
 
**Step 2 - walk_stack(0) calls dump_frame("enter", 0)**
- New frame `dump_frame`, 0x50 (80) bytes below `marker`:
  - `local_int = 100` at `0x7ffe84f901e4`
  - `p_local = 0x7ffe84f901e4`: alias of `&local_int` (stack to stack)
  - `local_buf` at `0x7ffe84f901f0` (16 bytes): `[0] = 'A'`,
    `[1] = '\0'`, `[2]` to `[15]` uninitialized
  - `label` points to the string literal "enter" (read-only data,
    neither stack nor heap)
- dump_frame returns: its frame is destroyed. `local_int`, `p_local`
  and `local_buf` no longer exist.
 
**Step 3 - recursion: walk_stack(1), (2), (3)**
 
| depth | &marker | marker | &local_int (enter) | difference |
|-------|---------|--------|--------------------|------------|
| 0 | 0x7ffe84f90234 | 0 | 0x7ffe84f901e4 | - |
| 1 | 0x7ffe84f90204 | 10 | 0x7ffe84f901b4 | -0x30 (48 bytes) |
| 2 | 0x7ffe84f901d4 | 20 | 0x7ffe84f90184 | -0x30 (48 bytes) |
| 3 | 0x7ffe84f901a4 | 30 | 0x7ffe84f90154 | -0x30 (48 bytes) |
 
Each walk_stack frame is 48 bytes below the previous one. At depth 3,
the four walk_stack frames exist at the same time.
 
Space reuse: `marker` of depth 1 (`0x7ffe84f90204`) is located in the
area used just before by `dump_frame("enter", 0)` (`local_buf` from
`0x7ffe84f901f0` to `0x7ffe84f901ff`). The destroyed frame was reused
by the next call.
 
**Step 4 - unwinding: exit 3, 2, 1, 0**
- Each walk_stack calls `dump_frame("exit", depth)`. This is a NEW call:
  its variables are created again at the same addresses as "enter"
  (example depth 3: `&local_int = 0x7ffe84f90154` both times), because
  the calling walk_stack frame is still at the same place.
- Then walk_stack returns and its frame is destroyed. Frames are
  destroyed in reverse order: 3, 2, 1, 0 (last in, first out).
 
### 2.3 Lifetimes
 
| Object | Memory | Lifetime |
|--------|--------|----------|
| `depth`, `max_depth`, `marker` (each level) | stack | from walk_stack entry to its return |
| `label`, `depth`, `local_int`, `local_buf`, `p_local` | stack | one call of dump_frame only |
| "enter", "exit" (string literals) | read-only data | whole program |
| stdout buffer (allocated by printf) | heap | first printf until program exit |
 
### 2.4 AI corrections
 
#### AI correction 1: heap usage
 
**AI claim:** "Heap : vide" (no heap allocation in stack_example).
 
**Evidence:** `valgrind ./stack_example` reports
`total heap usage: 1 allocs, 1 frees, 4,096 bytes allocated`.
 
**Why it was wrong:** the AI only looked for malloc in the source code.
printf allocates an output buffer on the heap the first time it is called.
 
**Correction:** the program's own code makes no heap allocation, but the
C library allocates one buffer for stdout, freed at exit.
 
#### AI correction 2: invented addresses
 
**AI claim:** "&marker = 0x7fff1000 (la valeur réelle importe peu)", then
depth 1 at 0x7fff0fc0 (a difference of 0x40 = 64 bytes).
 
**Evidence:** real output shows depth 0 at 0x7ffe84f90234 and depth 1 at
0x7ffe84f90204: a difference of 0x30 = 48 bytes, the same at every level.
 
**Why it was wrong:** the AI invented addresses instead of measuring them.
The frame size depends on the compiler and can only be known by running
the program.
 
**Correction:** each walk_stack frame is 48 bytes below the previous one.
 
#### AI correction 3: content of local_buf
 
**AI claim:** "local_buf = \"A\"".
 
**Evidence:** `local_buf` is declared as `char local_buf[16]`, and the code
only writes `local_buf[0] = 'A' + depth` and `local_buf[1] = '\0'`.
The output only prints `local_buf[0]` (A, B, C, D).
 
**Why it was wrong:** the AI described the array as if it contained only
the string "A". Local arrays are not initialized automatically in C.
 
**Correction:** `local_buf` is 16 bytes on the stack. Byte 0 is the letter,
byte 1 is `'\0'`, and bytes 2 to 15 are uninitialized (indeterminate values).
 
#### AI correction 4: missing parameters in the frames
 
**AI claim:** each walk_stack frame only contains "marker = 0",
"marker = 10", etc.
 
**Evidence:** `walk_stack(int depth, int max_depth)` and
`dump_frame(const char *label, int depth)` have parameters. Each call keeps
its own copy of them.
 
**Why it was wrong:** the AI only listed the local variables and forgot the
parameters, which are also part of each stack frame.
 
**Correction:** each walk_stack frame contains `depth`, `max_depth` and
`marker`. Each dump_frame frame contains `label`, `depth`, `local_int`,
`local_buf` and `p_local`. `label` is stored on the stack, but it points to
the string literal "enter" or "exit", stored in read-only data.
 
#### AI correction 5: reuse of stack space
 
**AI claim:** "Le compilateur réutilise souvent exactement la même zone
mémoire."
 
**Evidence:** `dump_frame("enter", 0)` puts `local_buf` from
`0x7ffe84f901f0` to `0x7ffe84f901ff`. Just after it returns,
`walk_stack(1)` puts its `marker` at `0x7ffe84f90204`, in the area that
was used by the dump_frame frame.
 
**Why it was wrong:** "souvent" is vague, and the AI only talked about
"enter" and "exit" of the same function. It did not show that the space
is reused by a different function.
 
**Correction:** when a function returns, its stack space is free and is
reused by the next call, whatever the function. Here it happens every
time: the "exit" call of dump_frame gets exactly the same addresses as the
"enter" call (for example `0x7ffe84f90154` at depth 3).
 
## 3. aliasing_example
 
### 3.1 Real output (evidence)
 
Normal run:
 
```
aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x5579089e32b0 b=0x5579089e32b0 a[2]=22 b[2]=22
  after free(a): b=0x5579089e32b0 (dangling)
  reading b[2]=-1530648385
  wrote b[3]=1234
```
 
Valgrind run (extract):
 
```
  a=0x4a8c480 b=0x4a8c480 a[2]=22 b[2]=22
  after free(a): b=0x4a8c480 (dangling)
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
 
### 3.2 Step-by-step memory map
 
**Step 1 - entry in main**
- Stack, frame `main`: `a = NULL`, `b = NULL`, `n = 5`.
- Heap: the first `printf` (line 28) allocates the stdout buffer.
 
**Step 2 - make_numbers(5) (line 30)**
- New frame `make_numbers`: parameter `n = 5`, `i = 0`, `arr = NULL`.
- `malloc(5 * sizeof(int))` (line 12) allocates a block of 20 bytes on the
  heap. `arr` (on the stack) holds its address.
- The loop fills the block: `[0] = 0`, `[1] = 11`, `[2] = 22`, `[3] = 33`,
  `[4] = 44`.
 
**Step 3 - return to main**
- The frame of `make_numbers` is destroyed: `arr`, `i` and `n` no longer
  exist.
- The heap block survives: its address is copied into `a`
  (`0x5579089e32b0` in the normal run, `0x4a8c480` under Valgrind).
- The heap addresses (`0x55...`) are far from the stack addresses seen in
  stack_example (`0x7ffe...`): two different memory regions.
 
**Step 4 - aliasing: `b = a;` (line 34)**
- `a` and `b` are two different variables on the stack, with the same
  value: both point to the same heap block. Output:
  `a=0x5579089e32b0 b=0x5579089e32b0 a[2]=22 b[2]=22`.
 
**Step 5 - `free(a);` (line 38)**
- The 20-byte block is returned to the allocator. Its lifetime ends here.
- `a` and `b` are NOT modified: the output shows `b=0x5579089e32b0` after
  the free. Both are now dangling pointers.
 
**Step 6 - use after free (lines 42, 44, 45)**
- Line 42 reads `b[2]` (8 bytes inside the freed block). Normal run:
  `-1530648385`. Under Valgrind: `22`. Valgrind: "Invalid read of size 4".
- Line 44 writes `b[3] = 1234` (12 bytes inside the freed block).
  Valgrind: "Invalid write of size 4".
- Line 45 reads `b[3]` again. Valgrind: "Invalid read of size 4".
- The program does not crash: the bug is silent without Valgrind.
 
### 3.3 Lifetimes
 
| Object | Memory | Lifetime |
|--------|--------|----------|
| `a`, `b`, `n` (main) | stack | whole `main` |
| `n`, `i`, `arr` (make_numbers) | stack | one call of `make_numbers` |
| 20-byte block | heap | from `malloc` (line 12) to `free(a)` (line 38) |
| stdout buffer (printf) | heap | first `printf` (line 28) until exit |
 
### 3.4 AI corrections
 
#### AI correction 6: heap is not empty at the start of main
 
**AI claim:** "TAS (vide)" at the entry of main and during the call to
make_numbers, before malloc.
 
**Evidence:** Valgrind reports
`total heap usage: 2 allocs, 2 frees, 4,116 bytes allocated`.
4,116 = 4,096 (stdout buffer) + 20 (the array).
 
**Why it was wrong:** the AI did not see that the `printf` at line 28 runs
before `make_numbers` and allocates a buffer on the heap.
 
**Correction:** before `malloc`, the heap already contains the 4,096-byte
stdout buffer. The program makes 2 heap allocations, not 1.
 
#### AI correction 7: value read after free
 
**AI claim:** "On retrouve encore l'ancienne valeur : 22. C'est fréquent."
 
**Evidence:** normal run: `reading b[2]=-1530648385`. Valgrind run:
`reading b[2]=22`.
 
**Why it was wrong:** the AI presented 22 as the usual result. On this
machine, in a normal run, the allocator reused the bytes of the freed block
and the old value was overwritten. 22 only appears under Valgrind, which
does not reuse freed blocks immediately.
 
**Correction:** the value read after `free` is undefined behavior: it
depends on the allocator and the environment. Here it was `-1530648385`
in a normal run and `22` under Valgrind.
 
#### AI correction 8: number of Valgrind errors
 
**AI claim:** Valgrind reports "Invalid read of size 4" and
"Invalid write of size 4" (two errors).
 
**Evidence:** `ERROR SUMMARY: 3 errors from 3 contexts`: invalid read at
line 42, invalid write at line 44, invalid read at line 45.
 
**Why it was wrong:** the AI forgot that `printf("wrote b[3]=%d", b[3])`
at line 45 reads the freed block again.
 
**Correction:** there are three invalid accesses: read of `b[2]`
(offset 8), write of `b[3]` (offset 12), read of `b[3]` (offset 12).
 
#### AI correction 9: invented heap address
 
**AI claim:** "malloc retourne 0x5000 (adresse fictive)".
 
**Evidence:** the real block is at `0x5579089e32b0` in a normal run and at
`0x4a8c480` under Valgrind.
 
**Why it was wrong:** the AI invented an address and did not show that heap
and stack are in different regions, nor that the address changes with the
environment.
 
**Correction:** heap addresses (`0x55...`) are far from stack addresses
(`0x7ffe...`), and the same block gets a different address under Valgrind.
 
## 4. Summary
 
| | Stack | Heap |
|---|---|---|
| Created by | function call | `malloc` (or the C library, like printf) |
| Freed by | function return (automatic) | `free` (manual) |
| In stack_example | all variables, 48 bytes per walk_stack frame | only the printf buffer |
| In aliasing_example | `a`, `b`, `n`, `arr`, `i` | 20-byte array and printf buffer |
| Typical bug | using the address of a local after return | use after free, memory leak |
 
## 5. Heap ownership

- **aliasing_example:** `make_numbers` allocates the 20-byte block but does
  not free it: it transfers ownership to its caller by returning the address.
  `main` becomes the owner through `a`, and `main` must free it exactly once.
  After `b = a;`, `b` is only an alias: it does not own a second block.
  `free(a)` ends the lifetime of the only block, so `b` becomes dangling at
  the same moment, even though its value does not change.
- **stack_example:** no heap memory is owned by the program's code. Stack
  variables are owned by their frame and become invalid as soon as the
  function returns: their address must never be used after the return.
- **stdout buffer:** owned by the C library, which frees it at normal exit.
