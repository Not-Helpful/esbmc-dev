typedef long long v1di __attribute__((vector_size(8)));
typedef long long v2di __attribute__((vector_size(16)));
typedef short v8hi __attribute__((vector_size(16)));
int main() {
  v2di w = {5, 6};
  v1di lo = __builtin_shufflevector(w, w, 0);          // 1 lane, goes first
  v1di a = {1}, b = {2};
  v8hi r = (v8hi)__builtin_shufflevector(a, b, 0, 1);  // should be 2 lanes
}
