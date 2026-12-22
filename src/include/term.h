#ifndef MINI_PROVER_TERM_H
#define MINI_PROVER_TERM_H

#include <stdbool.h>
#include <stdio.h>

#define TERM_MAX_NAME 32
#define TERM_MAX_ARITY 4

typedef enum { TERM_CONST, TERM_VAR, TERM_FUNC } TermKind;

typedef struct Term {
    TermKind kind;
    char name[TERM_MAX_NAME];
    int arity;
    struct Term *args[TERM_MAX_ARITY];
} Term;

/*
 * Every constructor returns a fresh, caller-owned tree and deep-copies its
 * arguments.  Free it with term_free().
 */
Term *term_const(const char *name);
Term *term_var(const char *name);
Term *term_func(const char *name, int arity, const Term *const *args);
Term *term_copy(const Term *t);
void term_free(Term *t);

bool term_equal(const Term *a, const Term *b);
bool term_is_ground(const Term *t);

/* Replace variables; unbound variables are copied unchanged. */
Term *term_subst(const Term *t, const char *var, const Term *value);
Term *term_subst_many(const Term *t,
                      const char *const *vars,
                      const Term *const *values,
                      int count);

/*
 * Append the names of variables in t that are not already in names[0..count)
 * to names, and return the new count.  max_names is the capacity of names.
 */
int term_collect_vars(const Term *t, const char **names, int count, int max_names);

void term_print(FILE *out, const Term *t);

#endif /* MINI_PROVER_TERM_H */
