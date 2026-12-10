#include "shared.h"

int f(void) {
    int local = shared;
    return local;
}
