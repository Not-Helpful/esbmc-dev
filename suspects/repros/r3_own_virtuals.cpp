// r3: derived class template declares its OWN virtuals (not in Root) and overrides the dtor
struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
};
template <class Tag, class Base, int N, int A> struct iface_base : Base {
  virtual void slice_to_(int) {}
  virtual void indirect_bind_(int) {}
  ~iface_base() override = default;
};

struct empty_t {
  template <class T> bool operator()(T const &a) const noexcept { return a.empty_(); }
};

int main() {
  iface_base<int, Root, 24, 8> l;
  return empty_t{}(l) ? 0 : 1;
}
