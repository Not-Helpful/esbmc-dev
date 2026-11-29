// r4: constexpr / noexcept / [[nodiscard]] / auto* return / non-const ref overloads
struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
  virtual void reset_() noexcept {}
  virtual const void *data_() const noexcept { return nullptr; }
};
struct Leaf : Root {};

struct empty_t {
  template <class T>
  [[nodiscard]] constexpr bool operator()(T const &a) const noexcept { return a.empty_(); }
};
struct reset_t {
  template <class T> constexpr void operator()(T &a) const noexcept { a.reset_(); }
};
struct data_t {
  template <class T> [[nodiscard]] constexpr auto *operator()(T const &a) const noexcept { return a.data_(); }
};

int main() {
  Leaf l;
  reset_t{}(l);
  bool e = empty_t{}(l);
  const void *d = data_t{}(l);
  return (e && d == nullptr) ? 0 : 1;
}
