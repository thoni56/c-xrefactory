#ifndef COMMONS_H_INCLUDED
#define COMMONS_H_INCLUDED

#include <stdlib.h>

#include "position.h"


enum {
    ERR_ST, /* standard, no pre-prepared message*/
    ERR_CANT_OPEN,
    ERR_CANT_OPEN_FOR_READ,
    ERR_CANT_OPEN_FOR_WRITE,
    ERR_NO_MEMORY,
    ERR_INTERNAL,
    ERR_INTERNAL_CHECK,
};

typedef enum result {
    RESULT_OK,
    RESULT_NOT_FOUND,
    RESULT_ERR
} Result;


#define InternalCheck(expr) {\
    if (!(expr)) internalCheckFail(#expr, __FILE__, __LINE__);\
}

#undef assert
#define assert(expr) InternalCheck(expr)

extern void initCwd(void);
extern void reInitCwd(char *dffname);

extern void silenceMessages(void);
extern void resumeMessages(void);
extern void parsingMessage(int code, char *message);
extern void parsingMessageAt(Position position, int code, char *message);
extern void announceAnalysing(char *fileName);
extern void warningMessage(int code, char *message);
extern void errorMessage(int code, char *message);
#define FATAL_ERROR(code, message, exitCode) fatalError(code, message, EXIT_FAILURE, __FILE__, __LINE__);
extern void fatalError(int code, char *message, int exitCode, char *file, int line);
extern void internalCheckFail(char *expr, char *file, int line);

extern char *create_temporary_filename(void);
extern void copyFileFromTo(char *src, char *dest);
extern int extractPathInto(char *source, char *dest); /* Return length of path */
extern char *normalizeFileName_static(char *name, char *relativeto);


extern void openOutputFile(char *outfile);
extern void closeOutputFile(void);

#endif
