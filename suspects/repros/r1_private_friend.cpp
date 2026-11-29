// r1: private virtuals in the root + friend functor (access via friend, like __iroot / __empty_t)
struct Root {
  virtual ~Root() = default;
private:
  virtual bool empty_() const noexcept { return true; }
  friend struct empty_t;
};
struct Leaf : Root {};

struct empty_t {
  template <class T> bool operator()(T const &a) const noexcept { return a.empty_(); }
};

int main() {
  Leaf l;
  return empty_t{}(l) ? 0 : 1;
}
