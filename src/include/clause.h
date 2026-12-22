#ifndef MINI_PROVER_CLAUSE_H
#define MINI_PROVER_CLAUSE_H

#include <stdbool.h>

#include "atom.h"

#define CLAUSE_MAX_LITS 16
#define CLAUSE_MAX 8192

typedef struct Clause {
    Lit lits[CLAUSE_MAX_LITS];
    int len;
    bool alive;
} Clause;

/*
 * Clause pool used by the Processor.  add_clause() normalises the literal
 * list (removes duplicates, drops tautologies) and returns the new id, or
 * -1 if the clause was a tautology and therefore not stored.
 *
 * Deletion during proof search keeps the live literals packed at the front
 * of lits[] and keeps len equal to their number.
 */
void clause_pool_init(void);
int add_clause(const Lit *lits, int n);
Clause *get_clause(int clause_id);
int clause_pool_count(void);
bool clause_is_unit(const Clause *c);
void clause_print(const Clause *c);

/*
 * A Matrix is the CNF matrix before instantiation: an ordered list of
 * clause templates.  Variables are ordinary TERM_VAR terms.
 */
typedef struct Matrix {
    Clause *items;
    int count;
    int capacity;
} Matrix;

void matrix_init(Matrix *m);
void matrix_free(Matrix *m);
int matrix_add(Matrix *m, const Lit *lits, int n);

/* Normalise into out[]; returns the new length, or -1 for a tautology. */
int clause_normalize(const Lit *in, int n, Lit *out);

#endif /* MINI_PROVER_CLAUSE_H */
