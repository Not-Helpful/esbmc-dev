struct C { int n = 1; int h() { auto i = [this](auto) { return n; }; return i(0); } };
int main()
{
  C c;
  c.h();
}

// #include <cassert>
// int main() { int n = 1; auto i = [n](auto) { return n; }; n = 2; assert(i(0) == 1); }
