# Stretch / Deferred Issues

Notes on issues spotted while working on this branch that are out of
scope for the current worklist/VFT task.

## 1. Z3 sort mismatch on `std::type_info::__impl` (`github_6310_typeid_dynamic`, `_fail`)
- **Symptom:**
  ```text
  ERROR: Z3 error Sort mismatch at argument #2 for function (declare-fun |struct_type_class std::type_info|
               (struct_type_pointer_struct struct_type_pointer_struct)
               |struct_type_class std::type_info|) supplied sort is (_ BitVec 64) encountered
  ```
- **Cause:** Pre-existing upstream bug in
  `src/clang-cpp-frontend/clang_cpp_convert.cpp:1804` (commit
  `9951dde6cc`) and line `1808`:
  - `gen_typecast(ns, vtable_read, pointer_type());`
  - `gen_zero(pointer_type())`
  - `pointer_type()` (`src/util/lang/c_types.cpp:289-292`) returns
    `unsignedbv_typet(config.ansi_c.pointer_width())`
    (`unsigned long int`), **not** `void *`
    (`pointer_typet(empty_typet())`).
  - `std::type_info::__impl` is declared as `const void *__impl`
    (`src/cpp/library/typeinfo:35`).
  - Under Bitwuzla both lower to `(_ BitVec 64)` so it hides; under Z3
    (the default in `build/latest`, which has no Bitwuzla),
    `struct_type_pointer_struct` rejects `(_ BitVec 64)`.
- **Possible fix:** Cast/zero-init with `pointer_typet(empty_typet())`
  (or the `__impl` component's actual type) and re-test
  `regression/esbmc-cpp/cpp/github_6310_typeid_dynamic*` under Z3 and
  Bitwuzla.

## 2. Lambda `@closure_id` tests failing (`github_7528`, `github_7499_lambda_in_function_template*`)
- **Cause:** A pre-existing `sync` commit (`fb0d6a9c5b`) commented out
  the lambda `@closure_id` suffix block in
  `src/clang-cpp-frontend/clang_cpp_convert.cpp` around lines 364–370.
- **Note:** Left untouched during the worklist/VFT work. Re-evaluate
  whether block A should be restored or replaced.

## 3. HPX `bug.cpp` runtime in `Generating GOTO Program`
- **Status:** `./test.sh` cleared `[PROGRESS] Converting` completely
  (past the `stdexec::__any` / vtable crashes), then hit the 10-minute
  cap inside `[PROGRESS] Generating GOTO Program`.
- **Note:** Not yet re-run on the final binary after moving `add_vtable`
  to the end of `get_struct_union_class_fields`. Separate
  performance/scalability question if HPX GOTO generation is too slow.

## 4. Cleanup leftovers on `ai-working`
- Commented-out copy of original `get_struct_union_class` in
  `src/clang-c-frontend/clang_c_convert.cpp:345-487`.
- Unrelated `sync` changes/debug files (`debug_module.h`,
  `fix_incompletes` stub, `DBM_PRINT` calls, root logs/scripts) if
  preparing an upstream PR later.
- Note: `regression/esbmc-cpp/cpp/ch14_2`, `ch14_5`, `ch14_6`, `ch20_2`,
  `github_6984_datetime` failed during the partial C++ regression run
  before the `add_vtable` reorder; not re-checked afterwards.
