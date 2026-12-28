# Review Walkthrough — Two-Phase Struct Worklist & VFT Mirroring

Date: 2026-12-28  
Branch: `ai-working` (no branch switch, uncommitted edits on top of
`03cecbeee2`)  
Companion docs: `.ai/worklist-vft-plan.md`, `.ai/backlog.md`

---

## Big Picture

This branch had already started splitting record conversion into two
phases:
- **Phase 1 (`convert_struct` / `get_struct_union_class_fields`):**
  build bases, fields, layout attributes, clear `a_incomplete`, publish
  the record, and push `{rd_def, id}` onto `pending_record_methods`.
- **Phase 2 (outermost `get_struct_union_class`):** drain
  `pending_record_methods` FIFO, running
  `get_struct_union_class_methods_decls` for each record.

These edits finish aligning the VFT (virtual table) code and worklist
state with those two phases, fixing two concrete bugs found during
verification.

**Diff stat:** 5 files changed, 79 insertions(+), 121 deletions(-).  
No unrelated `sync` commits or files were modified.

---

## File-by-File Changes

### 1. `src/clang-c-frontend/clang_c_convert.h`
- Added `#include <deque>`.
- Removed the unimplemented, mismatched base-class declaration `bool
  add_vtable(const clang::RecordDecl &cxxrd, struct_typet
  &type);` (the real definition lives on `clang_cpp_convertert` taking
  `const clang::CXXRecordDecl &`).
- Moved `pending_record_methodst`, `pending_record_methods`, and
  `record_conversion_depth` from file-scope globals into `protected:`
  members on `clang_c_convertert` so multiple converter instances cannot
  share stale queue state.

### 2. `src/clang-c-frontend/clang_c_convert.cpp`
- Removed the file-scope globals (`pending_record_methodst`,
  `pending_record_methods`, `record_conversion_depth`).
- In `get_struct_union_class`, restored
  `pending_record_methods.clear();` inside `if (struct_error)` at the
  outermost call so failed structural conversions do not leave dangling
  `RecordDecl *` entries in the queue.

### 3. `src/clang-cpp-frontend/clang_cpp_convert.h`
- Removed `bool has_vptr_component = false;` — a single converter-wide
  boolean breaks when `add_vptr` runs in Phase 1 across multiple records
  before Phase 2 converts their constructors/destructors.
- Collapsed the two duplicated `add_vtable_type_symbol` overloads into:
  ```cpp
  symbolt *
  add_vtable_type_symbol(struct_typet &type, const locationt &location);
  ```

### 4. `src/clang-cpp-frontend/clang_cpp_convert.cpp`
1. **Replaced `cxxrd->isDynamicClass()` with
   `has_own_virtual_method(*cxxrd)`** (`lines 620-626`, `674-681`):
   - `has_own_virtual_method` checks
     `std::any_of(cxxrd.methods().begin(), cxxrd.methods().end(),
     md->isVirtual())`.
   - Matches ESBMC's actual vtable ownership model (inheriting-only
     classes reuse their base's `@vtable_pointer`; classes with a
     virtual base and no own virtuals have no vtable variable). Avoids
     orphan `tag-D::@vtable_pointer` fields that trip
     `assert(vtable_var_symb)` in `gen_vptr_init_rhs`
     (`clang_cpp_adjust_code_gen.cpp:181`).
   - Note: an implicitly declared overriding virtual destructor *does*
     appear in `cxxrd.methods()` with `isVirtual() == true`, so it stays
     consistent with `get_struct_class_virtual_methods`.
   - Guarded with `!rd.isUnion()` and now checks `add_vtable`'s return
     value.
2. **Moved `add_vtable` to the *end* of
   `get_struct_union_class_fields`** (`lines 672-681`):
   - *Bug caught by `cast_base_to_derived`:* calling `add_vtable` at the
     top (before bases and fields) put `@vtable_pointer` at offset 0
     ahead of `@base@Base`, causing `delete basePtr` on an upcasted
     `Derived *` to fail with `free` at non-zero offset (and shifting
     fields ahead of positional initializers).
   - Appending `@vtable_pointer` after bases and fields matches
     `upstream/master` component ordering.
3. **Moved base-method copying from Phase 1 into Phase 2**
   (`lines 709-724`, removed from `get_base_components_methods`):
   - *Bug caught by `r8_cyclic_proxy.cpp`:* when `Derived` and `Base`
     converted in the same worklist batch, `get_base_components_methods`
     (Phase 1) copied `base_type.methods()` while it was still empty.
     `Equal<Root>` missed `iface_base<Equal, Root>::slice_to_`, causing
     `add_vtable_variable_symbols` to abort with
     `No virtual table slot ... slice_to_`.
   - Copying `st.find("bases").get_sub()` methods at the start of
     `get_struct_union_class_methods_decls` (Phase 2, right before
     `get_struct_class_virtual_methods`) ensures bases already have
     their methods populated.
4. **Dropped `has_vptr_component` shortcut in ctor/dtor handling**
   (`lines 799`, `3974-3984`):
   - Removed `has_vptr_component = false;` and always inspects
     `class_symb`'s components for `is_vtptr` directly (always present
     by Phase 2 because `add_vptr` ran in Phase 1).

### 5. `src/clang-cpp-frontend/clang_cpp_convert_vft.cpp`
- Cleaned up `add_vtable`: removed `DBM_PRINT("TEST...")` and
  `vtable_type_symbol->dump()`, fixed dereferencing `vtable_type_symbol`
  before the null check, and passed `type.location()` to the unified
  `add_vtable_type_symbol`.
- Moved duplicate-slot detection out of `add_vtable_type_entry` up into
  `get_struct_class_virtual_methods` (checks `vt.member_names` for
  `vt_name + "::" + md_id` *before* calling `get_decl` and
  `add_thunk_method`), so duplicates never cascade into thunk creation.
- Merged the two duplicate `add_vtable_type_symbol` implementations.
- Removed `has_vptr_component = true;` from `add_vptr`.
- Removed the `// NEW` early-return workaround from
  `add_vtable_type_entry`.

---

## Verification Results

| Check | Result |
| --- | --- |
| `ninja -C build/latest esbmc` | Passed |
| `suspects/repros/run.sh` (`r1`–`r8`) | **8/8 `ok`** (`r8_cyclic_proxy.cpp` fixed by Phase 2 base-method copy) |
| `suspects/repro_stored_incomplete.cpp` | `VERIFICATION SUCCESSFUL` |
| `regression/esbmc-cpp/cpp/cast_base_to_derived` & `_fail` | **2/2 Passed** (fixed by moving `add_vtable` to end of `get_struct_union_class_fields`) |
| `ctest -L "esbmc-cpp/(inheritance\|polymorphism\|destructors\|bug_fixes)"` | **386/386 Passed** (177.15s) |
| `./test.sh` (HPX `bug.cpp`, run *before* final `add_vtable` reorder) | Cleared `[PROGRESS] Converting` completely (past `stdexec::__any` / vtable crashes); hit 10m cap inside `[PROGRESS] Generating GOTO Program` |

Deferred/unrelated issues (including the `github_6310_typeid_dynamic*`
Z3 `pointer_type()` bug and the commented-out lambda `@closure_id`
tests) are logged in `.ai/backlog.md`.

---

## Suggested Review Checklist for Tomorrow

1. Run `git diff` to inspect all 5 modified files.
2. Double-check the stale comment above `needs_vptr_init` in
   `src/clang-cpp-frontend/clang_cpp_convert.cpp` around line 3971 — it
   still mentions `has_vptr_component`, which was removed.
3. Verify `has_own_virtual_method` with any virtual-inheritance edge
   cases you care about in HPX.
4. Decide whether to re-run `./test.sh` on the final reordered binary
   (and whether to keep or drop the Step 6 Phase 2a/2b idea — it was
   **not** needed after moving base-method copying to Phase 2).
5. Decide whether to remove the commented-out original
   `get_struct_union_class` (`clang_c_convert.cpp:345-487`) before
   committing.
