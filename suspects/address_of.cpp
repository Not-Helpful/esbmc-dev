int g(int x){return x;}
int main(){ int (*fp)(int) = g; int (*q)(int) = &*fp; return q(0); }
