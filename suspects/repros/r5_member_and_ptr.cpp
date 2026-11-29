// r5: other receiver shapes: *this, this->, pointer, function-returned reference
struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
};
struct Leaf : Root {
  bool via_this() const { return this->empty_(); }
  bool via_star_this() const { return (*this).empty_(); }
  bool via_implicit() const { return empty_(); }
};
Leaf g;
Leaf const &get() { return g; }

int main() {
  Leaf l;
  Leaf const *p = &l;
  bool a = l.via_this() && l.via_star_this() && l.via_implicit();
  bool b = p->empty_();
  bool c = get().empty_();   // receiver is a function call result (side effects)
  return (a && b && c) ? 0 : 1;
}
