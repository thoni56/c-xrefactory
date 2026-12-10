extern void use(unsigned long long value);

void caller(void) {
    unsigned long long firstValueWithALongName = 1;
    unsigned long long secondValueWithALongName = 2;
    unsigned long long thirdValueWithALongName = 3;
    use(firstValueWithALongName + secondValueWithALongName + thirdValueWithALongName);
}
