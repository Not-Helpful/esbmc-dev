# Fix: Preserve Per-Call Types for `__ESBMC_convertvector` (and `__ESBMC_shufflevector` in IREP2 Adjust)

Date: 2026-12-28
Branch: `fix/preserve-convertvector-call-type` (stacked on `fix/preserve-builtin-call-return-type` at `0c0019dfa6`)
Reproducer: `suspects/repro_convertvector_return_type.cpp`

## Symptom

After `0c0019dfa6` fixed the `_mm_adds_pi8` `SIGSEGV`, re-running the HPX
`bug.cpp` command progressed further inside `[PROGRESS] Generating GOTO
Program` and aborted (exit 134) at `src/irep2/irep2_expr.h:850`:

```text
esbmc: /home/helpful/.repos/esbmc-dev/src/irep2/irep2_expr.h:850:
  bitcast2t::bitcast2t(const type2tc &, const expr2tc &):
  Assertion `type->get_width() == from_->type->get_width()' failed.
```

The failing `bitcast2t` cast the return value of
`c:@F@__ESBMC_convertvector` (in `_mm256_cvtepi8_epi16`, `avx2intrin.h`)
to `vector<signedbv<64>, 4>` (256 bits), while the call expression's
type had been overwritten to `vector<floatbv<23, 8>, 4>` (128 bits).

## Root Cause

`clang_c_convertert` maps every `ConvertVectorExpr` and
`ShuffleVectorExpr` to a fake call against a single shared symbol name:

- `c:@F@__ESBMC_convertvector` (`src/clang-c-frontend/clang_c_convert.cpp:3166`)
- `c:@F@__ESBMC_shufflevector` (`src/clang-c-frontend/clang_c_convert.cpp:3197`)

When `clang_c_adjust::adjust_side_effect_function_call` sees the first
call, it inserts that single symbol into the context with that first
call's signature (in HPX, 128-bit `v4sf (v4si)`). On every subsequent
call, `clang_cpp_adjust::align_se_function_call_return_type` overwrote
the call's per-call return type with the shared symbol's return type.

Commit `e8ed6f04cd` already guarded `c:@F@__ESBMC_shufflevector` in
legacy `clang_cpp_adjust_expr.cpp`, but missed:

1. `c:@F@__ESBMC_convertvector` in `clang_cpp_adjust_expr.cpp`.
2. Both `c:@F@__ESBMC_shufflevector` and `c:@F@__ESBMC_convertvector` in
   `clang_cpp_adjust_irep2.cpp`.

## Fix

Skipped return-type alignment for both `c:@F@__ESBMC_shufflevector` and
`c:@F@__ESBMC_convertvector` using the existing `has_prefix(const
irep_idt &, std::string_view)` helper (no new includes or string
copies):

- `src/clang-cpp-frontend/clang_cpp_adjust_expr.cpp`
  (`clang_cpp_adjust::align_se_function_call_return_type`)
- `src/clang-cpp-frontend/clang_cpp_adjust_irep2.cpp`
  (`clang_cpp_adjust_irep2::align_call_return_type`)

## Verification

- `suspects/repro_convertvector_return_type.cpp` (`--no-library --std=c++20`):
  - Before fix: `Assertion 'type->get_width() == from_->type->get_width()' failed` (exit 134).
  - After fix: `VERIFICATION SUCCESSFUL` (exit 0).
- `suspects/repro_convertvector_return_type.cpp` with
  `--clang-cpp-irep2-adjust-only`: `VERIFICATION SUCCESSFUL` (exit 0).
- `suspects/repro_bitcast_nil_builtin.cpp` with
  `--clang-cpp-irep2-adjust-only`: `VERIFICATION SUCCESSFUL` (exit 0)
  (now fixed as well by adding the `__ESBMC_shufflevector` guard to
  `clang_cpp_adjust_irep2.cpp`).
- `suspects/repros/run.sh` (`r1`–`r8`): 8/8 `ok`.
- Previous `suspects/` repros (`repro_stored_incomplete.cpp`,
  `repro_bitcast_nil_builtin.cpp`, `repro_convertvector_return_type.cpp`,
  `sufflevector.cpp`, `address_of.cpp`, `blank_id_lambda.cpp`, all with
  `--no-library --std=c++20`): 6/6 `VERIFICATION SUCCESSFUL`.
- `ctest --test-dir build/latest -j8 -R "regression/esbmc/github_(7905|821)|regression/esbmc-cpp/cpp/github_7905|convertvector"`:
  18/18 passed (10.45s).
- `clang-format --dry-run --Werror` on both modified files: clean.
- Note: `build/latest` is built with `ENABLE_Z3=ON`, `ENABLE_BITWUZLA=OFF`,
  so Bitwuzla validation was not run in this environment.
