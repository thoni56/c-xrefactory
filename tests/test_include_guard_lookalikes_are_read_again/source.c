#define GLUE(a,b) a##b
#define VAR(prefix,n) GLUE(prefix,n)

#define PART 1
#include "after.h"
#include "before.h"
#include "else.h"
#include "undef.h"
#include "guard.h"
#undef PART

#undef UNDEF_H

#define PART 2
#include "after.h"
#include "before.h"
#include "else.h"
#include "undef.h"
#include "guard.h"
