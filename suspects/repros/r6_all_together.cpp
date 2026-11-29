// r6: everything at once, shaped like stdexec::__any
struct type_index { int id; };
inline type_index g_type{0};

struct Root {
  virtual ~Root() = default;
  virtual void delete_() noexcept {}
private:
  virtual bool empty_() const noexcept { return true; }
  virtual void reset_() noexcept {}
  virtual type_index const &type_() const noexcept { return g_type; }
  virtual const void *data_() const noexcept { return nullptr; }
  friend struct empty_t;
  friend struct reset_t;
  friend struct type_t;
  friend struct data_t;
};

template <class B> struct Movable : B {};
template <class B> struct Copyable : B {};
template <class B> struct Equal : B {};
template <class Tag, class Base, int N, int A> struct iface_base : Base {
  virtual void slice_to_(int) {}
  virtual void indirect_bind_(int) {}
  ~iface_base() override = default;
};

struct empty_t {
  template <class T>
  [[nodiscard]] constexpr bool operator()(T const &a) const noexcept { return a.empty_(); }
};
struct reset_t {
  template <class T> constexpr void operator()(T &a) const noexcept { a.reset_(); }
};
struct type_t {
  template <class T>
  [[nodiscard]] constexpr type_index const &operator()(T const &a) const noexcept { return a.type_(); }
};
struct data_t {
  template <class T> [[nodiscard]] constexpr auto *operator()(T &a) const noexcept { return a.data_(); }
};

template <class T> int use(T &x) {
  reset_t{}(x);
  int r = 0;
  if (!empty_t{}(x)) r |= 1;
  if (type_t{}(x).id != 0) r |= 2;
  if (data_t{}(x) != nullptr) r |= 4;
  return r;
}

int main() {
  Root a;
  Movable<Root> b;
  Copyable<Movable<Root>> c;
  Equal<Copyable<Movable<Root>>> d;
  iface_base<int, Root, 24, 8> e;
  return use(a) | use(b) | use(c) | use(d) | use(e);
}
