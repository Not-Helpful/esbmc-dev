struct Root {
  virtual bool f() const { return true; }  // declared only here, never overridden
  virtual int g() { return 0; }            // overridden in Leaf
};

struct Leaf : Root {
  int g() override { return 1; }
};

int main() {
  Leaf l;
  Root r;
  int s = 0;
  int x = l.g();
  int y = r.g();
  return s == 0;
}
