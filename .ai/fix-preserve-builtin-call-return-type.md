# Fix: Preserve Non-Empty Call Return Types When Callee Declares `void ()`

Date: 2026-12-28
Branch: `fix/preserve-builtin-call-return-type` (branched from `ai-working` at `e8ed6f04cd`)
Reproducer: `suspects/repro_bitcast_nil_builtin.cpp`

## Symptom

Running `./test.sh` (HPX `bug.cpp`) crashed with `SIGSEGV` inside
`[PROGRESS] Generating GOTO Program`:

- `goto_convertt::convert_return` (`src/goto-programs/goto_convert.cpp:2515`)
- `migrate_expr` (`src/util/irep/migrate.cpp:2848`)
- `migrate_expr` (`bitcast`, `src/util/irep/migrate.cpp:1681`)
- `bitcast2t::bitcast2t` (`src/irep2/irep2_expr.h:845`)
- `irep_container<type2t>::operator->()` (`src/irep2/irep2.h:238`)

At the crash site, `bitcast` had target type `vector<signedbv<64>, 1>`
(`__m64`) and operand `0: nil` (migrated to `from_ = 0x0`), originating
at `/esbmc-vfs/clang/include/mmintrin.h:422` in `_mm_adds_pi8`:

```cpp
return (__m64)__builtin_elementwise_add_sat((__v8qs)__m1, (__v8qs)__m2);
```

## Root Cause

1. Clang declares custom-typechecked builtins such as
   `__builtin_elementwise_add_sat` with a placeholder `void ()` function
   type while Sema computes the real return type per `CallExpr`
   (`__v8qs`, i.e., `signed char vector [8]`).
2. `clang_c_convertert` already preserves that per-call type on
   `CallExpr` (`src/clang-c-frontend/clang_c_convert.cpp:2865-2872`),
   and `convert_bit_cast` wraps the call in `bitcast<__m64>(call)`.
3. In C mode, `clang_c_adjust::align_se_function_call_return_type` is a
   no-op, so `repro_bitcast_nil_builtin.cpp` compiled as C verified
   cleanly.
4. In C++ mode, `clang_cpp_adjust::align_se_function_call_return_type`
   (`src/clang-cpp-frontend/clang_cpp_adjust_expr.cpp:392`) overwrote
   `call.type()` with the callee symbol's `void` (`typet::t_empty`)
   return type.
5. `goto_convertt::remove_function_call`
   (`src/goto-programs/goto_sideeffects.cpp:2445`) saw
   `expr.type().id() == "empty"` and replaced the call expression with
   `nil`, leaving `bitcast<__m64>(nil)` for `migrate_expr`.
6. The same clobber also caused `--dont-care-about-missing-extensions`
   to emit a `nondet` of `empty` type, throwing `symbolic_type_excp` in
   `src/clang-c-frontend/clang_c_adjust_expr.cpp:2077`.

## Fix

Skipped overwriting `expr.type()` when the callee symbol's return type
is `typet::t_empty` (`void`) and the call expression itself carries a
non-nil, non-empty type:

- `src/clang-cpp-frontend/clang_cpp_adjust_expr.cpp`
  (`clang_cpp_adjust::align_se_function_call_return_type`)
- `src/clang-cpp-frontend/clang_cpp_adjust_irep2.cpp`
  (`clang_cpp_adjust_irep2::align_call_return_type`)

No new irep fields or builtin name lists were added, so all
custom-typechecked Clang builtins declared as `void ()` keep their
Sema-computed call types.

## Verification

- `suspects/repro_bitcast_nil_builtin.cpp` (`--no-library --std=c++20`):
  - Before fix: `SIGSEGV` (exit 139) in `bitcast2t::bitcast2t`.
  - After fix: `VERIFICATION SUCCESSFUL` (exit 0).
- `suspects/repro_bitcast_nil_builtin.cpp` with
  `--dont-care-about-missing-extensions`:
  - Before fix: `uncaught exception [N6type2t18symbolic_type_excpE]` (exit 70).
  - After fix: `VERIFICATION SUCCESSFUL` (exit 0).
- `suspects/sufflevector.cpp` (`--no-library --std=c++20`):
  `VERIFICATION SUCCESSFUL` (exit 0).
- `ctest --test-dir build/latest -j8 -R "regression/esbmc/github_(7905|821)|regression/esbmc-cpp/cpp/github_7905"`:
  14/14 passed (14.62s).
- Note: `--clang-cpp-irep2-adjust-only` got past `_mm_adds_pi8` and
  aborted later on `__ESBMC_shufflevector` (`_mm_unpackhi_pi8`), because
  the `__ESBMC_shufflevector` guard from `e8ed6f04cd` only exists in
  legacy `clang_cpp_adjust_expr.cpp` and not yet in
  `clang_cpp_adjust_irep2.cpp` (separate pre-existing issue).
- Note: `build/latest` is built with `ENABLE_Z3=ON`, `ENABLE_BITWUZLA=OFF`,
  so Bitwuzla validation was not run in this environment.
