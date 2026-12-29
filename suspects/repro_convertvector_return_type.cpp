// Reproduces assertion failure in bitcast2t::bitcast2t:
//   Assertion `type->get_width() == from_->type->get_width()' failed.
//
// Two __builtin_convertvector calls share the single symbol
// `c:@F@__ESBMC_convertvector`, whose stored type comes from the first call
// (here 128-bit `v4sf (v4si)`). align_se_function_call_return_type overwrote
// the second call's 256-bit return type (`v16hi`) with `v4sf` (128 bits), so
// the outer bitcast to 256-bit `v4di` fails the width assertion.
typedef int v4si __attribute__((vector_size(16)));
typedef float v4sf __attribute__((vector_size(16)));
typedef signed char v16qi __attribute__((vector_size(16)));
typedef short v16hi __attribute__((vector_size(32)));
typedef long long v4di __attribute__((vector_size(32)));

int main()
{
  v4si a = {1, 2, 3, 4};
  v4sf f = __builtin_convertvector(a, v4sf);
  v16qi b = {0};
  v4di r = (v4di)__builtin_convertvector(b, v16hi);
  (void)f;
  (void)r;
  return 0;
}
