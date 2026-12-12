# Crash Report: crash_example
 
## 1. Description of the crash
 
- **Program:** `programs/crash_example.c`, built with the provided Makefile
  (`-Wall -Wextra -Werror -pedantic -std=gnu89 -g`).
- **Observed behavior:** the program prints its first two lines, then is
  killed by the operating system with signal 11 (SIGSEGV):
 
```
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
Segmentation fault (core dumped)
```
 
- **Exit status:** 139 (128 + 11, signal SIGSEGV).
- **Valgrind report:**
 
```
Invalid write of size 4
   at main (crash_example.c:32)
 Address 0x0 is not stack'd, malloc'd or (recently) free'd
 
Process terminating with default action of signal 11 (SIGSEGV)
 Access not within mapped region at address 0x0
   at main (crash_example.c:32)
 
HEAP SUMMARY:
    in use at exit: 4,096 bytes in 1 blocks
  total heap usage: 1 allocs, 0 frees, 4,096 bytes allocated
```
 
- **Faulting instruction:** line 32, `nums[0] = 42;`, a write of 4 bytes
  (one `int`) at address `0x0`.
- The line `nums[0]=...` (line 34) is never printed: the program dies before.
 
## 2. Root cause analysis
 
### 2.1 Causal chain from the code to the invalid access
 
1. **Line 25:** `int n = 0;` - the requested size is 0.
2. **Line 30:** `nums = allocate_numbers(n);` calls the function with `n = 0`.
3. **Lines 9-10:** `if (n <= 0) return NULL;` - because `n` is 0, the
   function returns `NULL` immediately. `malloc` at line 12 is **never
   called**.
4. **Back in main (line 30):** `nums` receives `NULL` (address `0x0`).
5. **Line 31:** missing step - `main` never checks whether `nums` is `NULL`.
6. **Line 32:** `nums[0] = 42;` is the same as `*(nums + 0) = 42;`, so the
   CPU tries to write 4 bytes at address `0x0`.
7. Address `0x0` belongs to no mapped memory region. The processor raises a
   page fault, and the kernel sends SIGSEGV to the process, which terminates.
 
**Root cause:** the return value of `allocate_numbers` is used without
checking it for `NULL`. The function's contract says it returns `NULL` for
`n <= 0` (and when `malloc` fails), and `main` ignores that contract.
 
### 2.2 Category of undefined behavior
 
**NULL pointer dereference** (writing through a null pointer). In C,
dereferencing a null pointer is undefined behavior. The segmentation fault
is not the bug itself: it is the visible effect of this undefined behavior.
 
### 2.3 Stack, heap, or both?
 
| Element | Memory | Explanation |
|---------|--------|-------------|
| `nums` (the pointer variable) | stack (frame of `main`) | it exists and is valid, it simply holds the value `NULL` |
| `n` | stack (frame of `main`) | holds 0 |
| the array that `nums` should point to | **does not exist** | `malloc` was never called, nothing was allocated on the heap |
| address `0x0` | neither stack nor heap | unmapped memory |
 
The invalid access is **neither a stack nor a heap access**: the pointer is
on the stack, but the address it contains points to no object at all.
Valgrind confirms it: "Address 0x0 is not stack'd, malloc'd or (recently)
free'd". The only heap allocation (`1 allocs`, 4,096 bytes) is the stdout
buffer created by the first `printf`, not the array.
 
## 3. Why the memory access is invalid
 
- A valid write needs an address inside a living object: a variable on the
  stack, a block returned by `malloc`, or a global. `NULL` is by definition
  the address that points to **no object**.
- On Linux, the lowest pages of the address space (starting at `0x0`) are
  never mapped, precisely so that NULL dereferences are caught.
- Any access to `0x0` therefore triggers a fault every time.
 
**Why the crash is deterministic:** `n` is hard-coded to 0, so
`allocate_numbers` always returns `NULL`, and address `0x0` is always
unmapped. The same input always leads to the same invalid write at the same
line. This conclusion comes from reading the code, not from running it again.
 
**Side effect on the output:** the stdout buffer is still "in use at exit"
(4,096 bytes, still reachable), because the process is killed and the normal
exit, which flushes and frees the buffer, never happens. When the output is
redirected to a file or a pipe, the two printed lines can even be lost.
 
## 4. AI suggestions and critical evaluation
 
AI tool used: Claude. Prompt: "Here is a C program that crashes with a
segmentation fault. Propose possible causes and possible fixes."
 
### 4.1 Possible causes proposed by the AI
 
| # | AI proposal | Verdict | Reason |
|---|-------------|---------|--------|
| 1 | "`malloc` failed because there was not enough memory, so it returned NULL." | **Incorrect** | `malloc` is never called: the function returns at line 10 because `n <= 0`. Valgrind shows only 1 allocation (the 4,096-byte stdout buffer), not a 0-byte array. |
| 2 | "The crash may come from a stack overflow." | **Incorrect / speculative** | There is no recursion and no large local array. The faulting address is `0x0`, not an address near the stack limit. Valgrind prints a generic stack overflow hint for every SIGSEGV, but it also says the access is "not stack'd". |
| 3 | "`nums` is used without being initialized." | **Incorrect** | `nums` is initialized to `NULL` at line 24 and receives the return value at line 30. Its value is known: `NULL`. |
| 4 | "`nums[0]` writes past the end of a 0-sized heap array (buffer overflow)." | **Partially incorrect** | There is no array at all, not even a 0-sized one. The write is not out of bounds of an object: there is no object. |
| 5 | "`allocate_numbers(0)` returns NULL and `main` dereferences it at line 32." | **Correct** | Matches the code (lines 9-10, 30, 32) and Valgrind (invalid write of size 4 at address `0x0`, line 32). |
 
### 4.2 Possible fixes proposed by the AI
 
| # | AI proposal | Verdict | Reason |
|---|-------------|---------|--------|
| A | "Check the return value: `if (nums == NULL)` print an error and return 1." | **Correct** | Fixes the root cause: the contract of `allocate_numbers` is respected. |
| B | "Change `n = 0` to `n = 1`." | **Misleading** | It hides the symptom for this input only. Any caller passing 0, or a real `malloc` failure, would still crash. |
| C | "Remove the `if (n <= 0)` check and call `malloc(0)`." | **Incorrect** | `malloc(0)` returns either `NULL` or a pointer to a block of size 0. In both cases `nums[0] = 42` stays undefined behavior (NULL dereference or heap overflow). |
| D | "Use `calloc` instead of `malloc`." | **Irrelevant** | The allocation function is never reached. `calloc` only changes initialization. |
 
## 5. Suggested fix (optional, clearly labeled)
 
**SUGGESTED FIX - not applied, the code was not modified:**
 
```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    printf("  allocation failed or invalid size\n");
    return (1);
}
nums[0] = 42;
```
 
The rule behind it: a function that can return `NULL` must have its return
value checked before any dereference.
 
