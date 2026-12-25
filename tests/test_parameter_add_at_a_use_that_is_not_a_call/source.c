void f(int a) {
}

void caller(void) {
    f(1);
    void (*pointer)(int) = f;
}
