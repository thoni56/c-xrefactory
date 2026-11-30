#ifdef PASS1
struct a { int x; };
typedef struct a S;
#else
struct b { int x; };
typedef struct b S;
#endif

int f(S *p) { return p->x; }
