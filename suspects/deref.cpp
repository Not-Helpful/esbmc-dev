// vptr_shapes.cpp: not a repro. Small cases of "virtual call through a base-class method",
// to compare what a well-formed vptr member expr looks like for each receiver shape.
// Each case is its own function so the dumps are easy to tell apart.

struct Root {
  virtual bool f() const { return true; }  // declared only here, never overridden
  virtual int g() { return 0; }            // overridden in Leaf
};

struct Leaf : Root {
  int g() override { return 1; }
};

struct Leaf2 : Leaf {};

// 1. receiver is the root class itself: owner == receiver type
bool case1_root_ref(Root const &r) { return r.f(); }

// 2. receiver is a derived class, method declared only in Root: needs one base hop
bool case2_leaf_ref(Leaf const &l) { return l.f(); }

// 3. two levels down: needs two base hops
bool case3_leaf2_ref(Leaf2 const &l) { return l.f(); }

// 4. same as 2 but through a pointer
bool case4_leaf_ptr(Leaf const *l) { return l->f(); }

// 5. method overridden in Leaf, called on a Leaf receiver: the method's declaring class is Leaf
int case5_leaf_override(Leaf &l) { return l.g(); }

// 6. same method, called on a Root receiver
int case6_root_override(Root &r) { return r.g(); }

// 7. the shape of the stdexec crash: a template taking _Ty const &, instantiated with a derived type
struct call_f {
  template <class T> bool operator()(T const &a) const { return a.f(); }
};
bool case7_template_leaf(Leaf const &l) { return call_f{}(l); }

int main() {
  Leaf l;
  Leaf2 l2;
  Root r;
  int s = 0;
  s += case1_root_ref(r);
  s += case2_leaf_ref(l);
  s += case3_leaf2_ref(l2);
  s += case4_leaf_ptr(&l);
  s += case5_leaf_override(l);
  s += case6_root_override(r);
  s += case7_template_leaf(l);
  return s == 0;
}
