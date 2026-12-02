int compute(int a) {
    int r = 0;
#ifdef DEBUG
    r = 1;
#endif
    r = a * 2;
    return r;
}
