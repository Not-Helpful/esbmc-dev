// r2: class-template chain several levels deep (like __icopyable<__imovable<__iroot>>)
struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
};
template <class B> struct Movable : B {};
template <class B> struct Copyable : B {};
template <class B> struct Equal : B {};

struct empty_t {
  template <class T> bool operator()(T const &a) const noexcept { return a.empty_(); }
};

int main() {
  Equal<Copyable<Movable<Root>>> l;
  return empty_t{}(l) ? 0 : 1;
}
