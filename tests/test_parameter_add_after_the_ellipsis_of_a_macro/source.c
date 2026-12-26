int printf(const char *format, ...);
#define LOG(fmt, ...) printf(fmt, __VA_ARGS__)

void caller(void) {
    LOG("%d %d", 1, 2);
}
