typedef void fn_t(int a);
fn_t f;

void f(int a) {
}

void caller(void) {
    f(1);
}
