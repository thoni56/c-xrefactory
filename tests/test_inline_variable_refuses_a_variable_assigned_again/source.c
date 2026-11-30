int confirm(int n);

int okToAnalyse(int n) {
    int ok = confirm(n);
    if (n < 10)
        ok = 1;
    return ok;
}
