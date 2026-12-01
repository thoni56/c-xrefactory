int count(char *s);

int closers(void) {
    int n = count(")");
    return n;
}
