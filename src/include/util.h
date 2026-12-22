#ifndef MINI_PROVER_UTIL_H
#define MINI_PROVER_UTIL_H

#include <stdio.h>
#include <stdlib.h>

static inline void *xmalloc(size_t size)
{
    void *p = malloc(size ? size : 1);
    if (p == NULL) {
        fputs("mini_prover: out of memory\n", stderr);
        exit(1);
    }
    return p;
}

static inline void *xcalloc(size_t count, size_t size)
{
    void *p = calloc(count ? count : 1, size ? size : 1);
    if (p == NULL) {
        fputs("mini_prover: out of memory\n", stderr);
        exit(1);
    }
    return p;
}

static inline void *xrealloc(void *ptr, size_t size)
{
    void *p = realloc(ptr, size ? size : 1);
    if (p == NULL) {
        fputs("mini_prover: out of memory\n", stderr);
        exit(1);
    }
    return p;
}

/* A hard limit of the fixed-size classroom data structures was reached. */
static inline void fatal(const char *message)
{
    fprintf(stderr, "mini_prover: %s\n", message);
    exit(1);
}

#endif /* MINI_PROVER_UTIL_H */
