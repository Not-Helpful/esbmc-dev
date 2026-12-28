# Actionable Plan & Guide: Two-Phase Struct Worklist & VFT Mirroring

This guide turns the diagnosis of the partially edited `ai-working`
branch (commits `88a3f8cf06`, `d0f63f45a1`, `03cecbeee2` over
`upstream/master`) into a concrete, step-by-step set of code changes.

> **Do not edit source code until you've decided on the items in
> [Design Choices Before Starting](#design-choices-before-starting).**

---

## Context Recap

1. **Where the worklist lives:**
   - Queue state: `pending_record_methodst`,
     `std::deque<pending_record_methodst> pending_record_methods`,
     `unsigned record_conversion_depth` in
     `src/clang-c-frontend/clang_c_convert.cpp:489-496`.
   - Producer: `clang_c_convertert::convert_struct`
     (`src/clang-c-frontend/clang_c_convert.cpp:498-530`).
   - Driver/consumer: `clang_c_convertert::get_struct_union_class`
     (`src/clang-c-frontend/clang_c_convert.cpp:532-636`).
   - Partial VFT hooks:
     `src/clang-cpp-frontend/clang_cpp_convert.cpp:629-634` and
     `src/clang-cpp-frontend/clang_cpp_convert_vft.cpp:48-67`,
     `302-346`, `416-421`.

2. **Why the worklist exists:**
   - Single-pass recursion kept `irept::a_incomplete` set until methods
     finished. Cyclic method-body → record references
     (`suspects/repro_stored_incomplete.cpp`,
     `suspects/repros/r7_crtp.cpp`,
     `suspects/repros/r8_cyclic_proxy.cpp`, `stdexec::__any`) observed
     incomplete structs missing fields or `@base@` subobjects.
   - Phase 1 (`convert_struct`) completes and publishes structural
     layout (fields, `@base@` subobjects, layout attributes) and pushes
     `{rd_def, id}` onto `pending_record_methods`. Phase 2 (outermost
     `get_struct_union_class` only) drains the FIFO queue calling
     `get_struct_union_class_methods_decls`.

3. **Why VFT must mirror the phases:**
   - `get_struct_class_virtual_methods` previously mixed five concerns
     inside Phase 2: (1) virtual method bodies, (2) creating
     `virtual_table::tag-X` + inserting `@vtable_pointer` (layout), (3)
     adding vtable type slots, (4) override thunks, and (5)
     `virtual_table::tag-X@Y` variable symbols.
   - Adding `@vtable_pointer` in Phase 2 mutates an already-published
     struct after `flatten_virtual_bases`
     (`clang_cpp_convert.cpp:4193`), `typeid`
     (`clang_cpp_convert.cpp:1733`), `destructor_binding`
     (`clang_cpp_destructor_call.cpp:27`), ctor/dtor `needs_vptr_init`
     (`clang_cpp_convert.cpp:3953`), and `gen_vptr_initializations`
     (`clang_cpp_adjust_code_gen.cpp:134`) expect it.
   - Earlier-queued methods in `pending_record_methods` that emit
     virtual calls (`get_vft_binding_expr_vtable_ptr`,
     `get_vft_binding_expr_function` in
     `clang_cpp_convert_bind.cpp:150-196`) need the callee's vtable type
     and slots to exist already.
   - The single converter-wide `has_vptr_component` bool
     (`clang_cpp_convert.h:504`, `clang_cpp_convert_vft.cpp:373`,
     `clang_cpp_convert.cpp:769`) leaks across interleaved records once
     `add_vptr` moves into Phase 1.

4. **Critical Clang predicate distinction (`isDynamicClass()` vs
   `has_own_virtual_method`):**

   | Class shape | `isPolymorphic()` | `isDynamicClass()` | Gets its own `virtual_table::tag-X` + `X::@vtable_pointer` in ESBMC? |
   | --- | :---: | :---: | :---: |
   | Declares a new `virtual` method | `true` | `true` | **Yes** |
   | Overrides a base `virtual` method (incl. implicit overriding dtor) | `true` | `true` | **Yes** |
   | Inherits a virtual base, no virtuals of its own | `false` | `true` | **No** (no vtable var built) |
   | Inherits virtuals from a base, declares/overrides none | `true` | `true` | **No** (reuses base's `@vtable_pointer`) |

   Using `cxxrd->isDynamicClass()` creates an orphan
   `tag-D::@vtable_pointer` with no `virtual_table::tag-D@D` variable,
   tripping `assert(vtable_var_symb)` in `gen_vptr_init_rhs`
   (`src/clang-cpp-frontend/clang_cpp_adjust_code_gen.cpp:181`).

---

## Design Choices Before Starting

- **Branch hygiene:** `ai-working` also carries unrelated `sync` edits
  (build scripts, logs, `debug_module.h`, `fix_incompletes`,
  `clang_c_adjust_expr.cpp`, `get_APValue_expr`). Either isolate these
  changes on a clean branch from `upstream/master` or keep changes
  strictly scoped to the 5 converter files below.
- **Two-stage vs. three-stage Phase 2:** Start with Steps 1–5 (minimal
  fix: Phase 1 `add_vtable` with `has_own_virtual_method` + queue/flag
  cleanup). Run the repros. Only add **Step 6 (Phase 2a / 2b split)** if
  a cyclic repro like `r8_cyclic_proxy.cpp` or `stdexec::__any` still
  fails because a method body converted early references a vtable *slot*
  on a record still waiting in `pending_record_methods`.

---

## Step-by-Step Actionable Changes

### Step 1 — Clean up `clang_c_convert.h`
**File:** `src/clang-c-frontend/clang_c_convert.h`

- **Remove** the unimplemented, mismatched declaration at lines 242–244:
  ```cpp
  bool add_vtable(
    const clang::RecordDecl &cxxrd,
    struct_typet &type);
  ```
- **Move** the worklist state from file-scope globals in
  `clang_c_convert.cpp` into `protected:` members on
  `clang_c_convertert` (so multiple converter instances never share
  stale state):
  ```cpp
  struct pending_record_methodst
  {
    const clang::RecordDecl *rd;
    std::string id;
  };
  std::deque<pending_record_methodst> pending_record_methods;
  unsigned record_conversion_depth = 0;
  ```
  (Include `<deque>` in `clang_c_convert.h` if you move the member
  there.)

---

### Step 2 — Fix worklist error handling in `clang_c_convert.cpp`
**File:** `src/clang-c-frontend/clang_c_convert.cpp`

- Remove the file-scope globals at lines 489–496 once moved onto
  `clang_c_convertert`.
- In `get_struct_union_class` (lines 603–607), **clear the queue** when
  `struct_error` aborts at the outermost call so a failed conversion
  cannot leave dangling `RecordDecl *` entries for later calls:
  ```cpp
  // If structural conversion failed, discard pending methods.
  if (struct_error)
  {
    pending_record_methods.clear();
    --record_conversion_depth;
    return true;
  }
  ```
- Optional hardening: write a small RAII guard (or ensure every early
  return decrements `record_conversion_depth`), and double-check that
  `sym` in Phase 2 (`lines 624-630`) is only used while the symbol table
  remains node-based (or re-fetch via `context.find_symbol(pending.id)`
  if you want to be explicit).
- Once verified, delete the commented-out copy of the old
  `get_struct_union_class` (`lines 345-487`).

---

### Step 3 — Fix the Phase 1 `add_vtable` trigger in `clang_cpp_convert.cpp`
**File:** `src/clang-cpp-frontend/clang_cpp_convert.cpp`

- Add a small helper matching `get_struct_class_virtual_methods`:
  ```cpp
  static bool has_own_virtual_method(const clang::CXXRecordDecl &cxxrd)
  {
    return std::any_of(
      cxxrd.methods().begin(),
      cxxrd.methods().end(),
      [](const clang::CXXMethodDecl *md) { return md->isVirtual(); });
  }
  ```
  Note: if `Base` has `virtual ~Base()`, Clang's implicitly declared
  overriding `~Derived()` *is* present in `Derived.methods()` with
  `isVirtual() == true`, so this stays consistent with
  `get_struct_class_virtual_methods`.
- Replace lines 629–634 in `get_struct_union_class_fields`:
  ```cpp
  // Before:
  if (cxxrd->isDynamicClass())
  {
    add_vtable(*cxxrd, to_struct_type(type));
  }

  // After:
  if (!rd.isUnion() && has_own_virtual_method(*cxxrd))
  {
    if (add_vtable(*cxxrd, to_struct_type(type)))
      return true;
  }
  ```
  Also check the return value! Currently `add_vtable`'s return value is
  silently ignored at line 631.
- **Stop relying on `has_vptr_component`:**
  - Remove `has_vptr_component = false;` at `clang_cpp_convert.cpp:769`.
  - In ctor/dtor handling (`clang_cpp_convert.cpp:3946-3957`), always
    inspect `class_symb`'s components for `is_vtptr` directly instead of
    checking `has_vptr_component` first:
    ```cpp
    bool needs_vptr_init = false;
    const symbolt *class_symb = context.find_symbol(parent_class_id);
    if (class_symb && class_symb->get_type().is_struct())
      for (const auto &c :
           to_struct_type(class_symb->get_type()).components())
        if (c.get_bool("is_vtptr"))
        {
          needs_vptr_init = true;
          break;
        }
    ```
  - Note: double-check the timing if a derived class's ctor is converted
    during Phase 2: because `add_vptr` ran in Phase 1, `class_symb`
    already contains `is_vtptr` (and base subobjects already contain
    theirs).

---

### Step 4 — Clean up `clang_cpp_convert.h`
**File:** `src/clang-cpp-frontend/clang_cpp_convert.h`

- Remove the `bool has_vptr_component = false;` member (line 504).
- Consolidate the duplicated `add_vtable_type_symbol` overloads (lines
  552–555) into a single signature:
  ```cpp
  symbolt *add_vtable_type_symbol(
    struct_typet &type,
    const locationt &location);
  ```
  (Pass `type.location()` from `add_vtable` and `comp.location()` from
  `get_struct_class_virtual_methods`, or just use `type.location()`
  everywhere once Phase 1 always creates the symbol first.)
- Keep `bool add_vtable(const clang::CXXRecordDecl &rd, struct_typet
  &type);` (line 720).

---

### Step 5 — Clean up and tighten `clang_cpp_convert_vft.cpp`
**File:** `src/clang-cpp-frontend/clang_cpp_convert_vft.cpp`

1. **`add_vtable` (lines 48–67):**
   - Remove `DBM_PRINT("TEST")`, `DBM_PRINT("TEST2")`,
     `DBM_PRINT("TEST3: " ...)`, and `vtable_type_symbol->dump()`.
   - Check `if (vtable_type_symbol == nullptr) return true;` cleanly
     (currently dereferenced by
     `DBM_PRINT("TEST3: " << vtable_type_symbol->name)` *before* the
     null check!).
   - Keep the guard `if (!vtable_type_symbol) { ... add_vptr(type); }`
     so re-entry is idempotent.
2. **`add_vtable_type_symbol` (lines 255–346):**
   - Merge the two near-identical implementations into the single
     function declared in Step 4.
3. **`add_vptr` (lines 348–374):**
   - Remove `has_vptr_component = true;` (line 373).
   - Guard against duplicate `is_vtptr` components if `add_vptr` can
     ever be reached twice without `check_vtable_type_symbol_existence`
     catching it.
4. **`add_vtable_type_entry` (lines 376–429) &
   `get_struct_class_virtual_methods` (lines 69–144):**
   - Address the `NOTE` at lines 119–121: instead of letting
     `add_vtable_type_entry` silently drop a duplicate slot *after*
     `get_decl(*md, comp)` and before `add_thunk_method`, decide up
     front whether the slot/method is already registered (e.g., check
     `vt.member_names` or `type.methods()` before calling `get_decl` /
     `add_thunk_method`), then remove the `// NEW` early-return
     workaround in `add_vtable_type_entry` (or turn it into an assertion
     once prevented at the caller).
   - Note: `add_vtable` runs in Phase 1, so
     `get_struct_class_virtual_methods` should still keep its
     `if (!vtable_type_symbol)` fallback only if there is any code path
     that bypasses `get_struct_union_class_fields` — otherwise assert
     `vtable_type_symbol` exists.

---

### Step 6 (If Needed After Testing) — Split Phase 2 into 2a (Vtable Slots) and 2b (Bodies, Thunks, Vtable Vars)

If running the repros after Steps 1–5 still fails because an
**earlier-queued** method body in `pending_record_methods` emits a
virtual call to a **later-queued** class whose vtable *slot*
(`virtual_table::tag-B::method_id`) hasn't been added yet (check
`r8_cyclic_proxy.cpp` and `stdexec::__any`):

1. **In `clang_c_convert.h` / `clang_c_convert.cpp`:**
   - Add a second virtual hook:
     ```cpp
     virtual bool get_struct_union_class_virtual_decls(
       const clang::RecordDecl &,
       typet &)
     {
       return false;
     }
     ```
   - Maintain two deques (or one deque for 2a feeding a second deque for
     2b):
     ```cpp
     while (!pending_virtual_decls.empty() ||
            !pending_record_methods.empty())
     {
       while (!pending_virtual_decls.empty())
       {
         auto pending = std::move(pending_virtual_decls.front());
         pending_virtual_decls.pop_front();
         // Run Phase 2a: declare virtual methods, add vtable slots,
         // call pre_register_inherited_vtables.
         // Enqueue pending into pending_record_methods for Phase 2b.
       }

       if (!pending_record_methods.empty())
       {
         auto pending = std::move(pending_record_methods.front());
         pending_record_methods.pop_front();
         // Run Phase 2b: convert method bodies, generate thunks,
         // call setup_vtable_struct_variables.
         // Any newly discovered records go through Phase 1 ->
         // pending_virtual_decls, so the outer loop drains their
         // slots before continuing Phase 2b.
       }
     }
     ```
2. **In `clang_cpp_convert_vft.cpp`:**
   - **Phase 2a (`get_struct_union_class_virtual_decls`):**
     - Call `pre_register_inherited_vtables(*cxxrd)`.
     - For each `md` in `cxxrd.methods()` where `md->isVirtual()`:
       - Do **not** call full `get_decl(*md, comp)` (that converts the
         method body!).
       - Build just the method symbol declaration and `componentt`
         signature via the existing declaration path
         (`get_method_declaration` / `get_function_type` helpers — check
         `clang_cpp_convert.cpp` to reuse existing helpers rather than
         duplicating signature logic).
       - Call `annotate_virtual_overriding_methods(*md, comp)`.
       - Call `add_vtable_type_entry(type, comp, vtable_type_symbol)` to
         publish the slot.
       - Push `comp` into `type.methods()`.
   - **Phase 2b (`get_struct_class_virtual_methods`):**
     - For each `md` in `cxxrd.methods()` where `md->isVirtual()`:
       - Convert the method body (skip re-adding duplicate
         `type.methods()` / vtable slots).
       - Generate override thunks (`get_overriden_methods` +
         `add_thunk_method`).
     - Call `setup_vtable_struct_variables(cxxrd, type)`.

> **Why the nested `while` inside the outer `while` matters:** If
> converting a method body in Phase 2b triggers Phase 1 for a brand-new
> class `Z`, `Z` gets queued into `pending_virtual_decls`. The outer
> loop drains `Z`'s Phase 2a slots before popping the next Phase 2b
> item, guaranteeing slots are always populated before bodies that might
> call them.

---

## Verification Plan

### 1. Build
```sh
ninja -C build
```
(Validate with both Bitwuzla and Z3 configurations per
`docs/agents/regression-tests.md` before finalizing a PR.)

### 2. Targeted Repros
```sh
(cd suspects/repros && ./run.sh ../../build/src/esbmc/esbmc)
./build/src/esbmc/esbmc suspects/repro_stored_incomplete.cpp \
  --no-abstracted-cpp-includes --no-library
```
Specifically check:
- `r6_all_together.cpp` and `r7_crtp.cpp` — inheriting-only classes
  (`Movable<Root>`, `Leaf`) must **not** trip `assert(vtable_var_symb)`
  in `gen_vptr_init_rhs`.
- `r8_cyclic_proxy.cpp` — tells you immediately whether Steps 1–5
  suffice or whether Step 6 (Phase 2a/2b split) is required.
- `repro_stored_incomplete.cpp` — confirms no embedded
  `incomplete_struct` survives.

### 3. Regression & Unit Tests (10-minute cap)
```sh
timeout 10m ctest --test-dir build -j$(nproc) -L "esbmc-cpp" \
  --output-on-failure
timeout 10m ctest --test-dir build -j$(nproc) -LE regression \
  --timeout 60 --output-on-failure
```
Pay special attention to:
- `regression/esbmc-cpp/bug_fixes/github_2323_2` (re-entrant record
  conversion)
- `regression/esbmc-cpp/cpp/github_6310_typeid_dynamic` and `_fail`
  (polymorphic `typeid` reading `@rtti_name`)
- `dynamic_cast`, multiple/virtual inheritance, and destructor tests.

### 4. Style & Complexity Checks (before committing/PR)
- Run `clang-format` on modified C++ files.
- Run `python3 scripts/complexity/ccn_report.py --gate` against the
  merge base.
