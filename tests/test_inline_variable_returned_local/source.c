int confirm(int n);

int okToAnalyse(int n) {
    if (n < 10)
        return 1;
    int ok = confirm(n);
    return ok;
}
