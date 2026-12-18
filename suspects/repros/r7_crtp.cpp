// r7: base class template whose method body calls the CPO on the (still
// incomplete) derived class

struct Root {
  virtual ~Root() = default;
  virtual bool empty_() const noexcept { return true; }
};
struct empty_t {
  template <class T> bool operator()(T const &a) const noexcept { return a.empty_(); }
};
template <class D> struct Crtp : Root {
  bool check() const { return empty_t{}(static_cast<D const &>(*this)); }
};

struct Leaf : Crtp<Leaf> {};

int main() {
  Leaf l;
  return l.check() ? 0 : 1;
}

// struct Root {
//   virtual ~Root() = default;
//   virtual bool empty_() const noexcept { return true; }
// };

// struct empty_t {
//   bool operator()(Root const &a) const noexcept { return a.empty_(); }
// };

// struct Crtp : Root {
//   bool check() const { return empty_t{}((*this)); }
// };

// struct Leaf : Crtp {};

// int main() {
//   Leaf l;
//   return l.check() ? 0 : 1;
// }

// struct A
// {

// }; 

// template <typename T> struct C
// {
//   T t;
//   int num() {return 0;}
// };


// template <typename T>
// struct B
// {
//   int func()
//   {
//     return T{}.num();
//   }
//   int bnum() {return 1;}
// };



// int main()
// {
//   C<B<A>> c;
// }
