---
scope:
  - "**/*.c"
  - "**/*.h"
---
Memory must be freed by the allocator family that allocated it. Mixing families is a bug even where it happens to work today. The families are:

1. `nmMalloc()` with `nmFree()`.
2. `nmSysMalloc()`, `nmSysRealloc()`, and `nmSysStrdup()` with `nmSysFree()`.
3. libc `malloc()`, `calloc()`, `realloc()`, `strdup()`, and `strndup()` with `free()`.

A realloc function only accepts memory from its own family.

Memory returned by a library is freed with the function that library documents (e.g. `xmlFree()` for libxml2, `free()` for `readline()`), never with `nmFree()` or `nmSysFree()`. Memory a library still owns is not freed at all.

Trace each freed pointer back to its allocation, across functions and files when it crosses them. Flag:
- A free from a different family, including through wrappers. For example, `xsNew()` allocates with `nmMalloc()` and `xsFree()` releases it, so `nmSysFree()` on an `xsNew()` result is a mix.
- An allocator passed as a callback, such as `xaClear(&arr, nmSysFree, NULL)`, whose items come from another family.
- A field guarded by an "allocated" flag (e.g. `StrAlloc`, `Alloc`) that some site fills from a different family than the one its free uses.

Report mixes in lines the PR adds or modifies. Also report a pre-existing free or allocation in unchanged lines when the PR changes the other side of its pair.

Good:
```c
pXString sql = xsNew();
...
xsFree(sql);
```

Bad (nmMalloc() memory freed with nmSysFree()):
```c
pXString sql = xsNew();
...
nmSysFree(sql);
```
