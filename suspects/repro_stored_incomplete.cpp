struct C;
struct B{};
struct A
{
public:
  C *c;
  B b;
};

struct C
{
public:
  void func()
  {
    A a;
  } 
};

int main()
{
  C c;
}
