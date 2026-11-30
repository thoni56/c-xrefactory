#define MACRO(x, y) x##y

int ab, ac;

void f(void) {
    MACRO(a, b) = 1;
    MACRO(a, c) = 2;
}
