struct Root
{
};

struct Leaf : Root
{

};

int main()
{
  Root r;
  Leaf l;
  Root *r_ptr = &l; // Upcasting (DerivedToBase pointer conversion)
  Root &r_ref = l;  // Upcasting (DerivedToBase reference conversion)
}
