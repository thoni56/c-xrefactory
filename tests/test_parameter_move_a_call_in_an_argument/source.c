int f(int a, int b) {
    return a;
}

void caller(void) {
    f(f(1, 2), 3);
}
