#ifndef LSP_H_INCLUDED
#define LSP_H_INCLUDED

#include <stdio.h>
#include <stdbool.h>

#include "argumentsvector.h"


extern bool wantLspServer(ArgumentsVector args);
extern int lspServer(FILE *input);

#endif
