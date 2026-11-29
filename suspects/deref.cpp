// r8: shaped like __interface_base<I,...> / __value_proxy_root<I>:
// a virtual in the interface base takes a Proxy<I>& parameter; Proxy<I>'s body calls the CPO on I<Root>.
struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
};
struct empty_t {
  template <class T> bool operator()(T const &a) const noexcept { return a.empty_(); }
};

template <template <class> class I> struct Proxy;

template <template <class> class I, class Base> struct iface_base : Base {
  virtual void slice_to_(Proxy<I> &) {}
};

template <class B> struct Equal : iface_base<Equal, B> {};

template <template <class> class I> struct Proxy {
  I<Root> *p = nullptr;
  bool call() const { return empty_t{}(*p); }
};

int main() {
  Equal<Root> e;
  Proxy<Equal> px;
  px.p = &e;
  return px.call() ? 0 : 1;
}

