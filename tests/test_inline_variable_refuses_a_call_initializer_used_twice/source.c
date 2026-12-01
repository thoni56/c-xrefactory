int next(int *it);

int pair(int *it, int a[]) {
    int n = next(it);
    a[n] = n;
    return 0;
}
