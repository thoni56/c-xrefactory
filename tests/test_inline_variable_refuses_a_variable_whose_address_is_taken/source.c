int confirm(int n);
void adjust(int *value);

int okToAnalyse(int n) {
    int ok = confirm(n);
    adjust(&ok);
    return ok;
}
