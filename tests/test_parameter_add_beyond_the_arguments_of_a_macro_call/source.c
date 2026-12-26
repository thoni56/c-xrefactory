#define M(a, b) ((a) + (b))

int caller(void) {
    return M(1, 2) + M(1);
}
