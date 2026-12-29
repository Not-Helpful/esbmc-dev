// Reproduces SIGSEGV in bitcast2t::bitcast2t during GOTO conversion:
// clang_cpp_adjust::align_se_function_call_return_type overwrites the
// vector return type of Clang's custom-typechecked builtin
// __builtin_elementwise_add_sat (declared as `void ()`) with `empty`.
// remove_function_call then replaces the call with `nil`, leaving
// `bitcast<__m64>(nil)` for migrate_expr.
#include <mmintrin.h>

int main()
{
  __m64 a = {0}, b = {0};
  __m64 c = _mm_adds_pi8(a, b);
  (void)c;
  return 0;
}
