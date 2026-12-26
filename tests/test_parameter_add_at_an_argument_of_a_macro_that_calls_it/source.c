#define CALL(function) function(0)

void f(int a) {
}

void caller(void) {
    f(1);
    CALL(f);
}
