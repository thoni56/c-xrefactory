int f(int x);
static int first(char *path) {
    char dir[100];
    for (char *s = dir; s != 0; s = s + ) {
        *s = 0;
        if (dir[0] == 0 || dir[1] == 0)
            return 0;
        if (f(dir[2]))
            return 1;
    }
    return 0;
}

int second(char **list) {
    int own = 0;
    for (char **dir = list; dir != 0 && !own; dir = dir + 1)
        own = dir[0] != 0;
    return own;
}
