#ifndef MINI_PROVER_ATOM_H
#define MINI_PROVER_ATOM_H

#include <stdbool.h>
#include <stdio.h>

#include "term.h"

#define ATOM_MAX 4096
#define ATOM_PRED_MAX 32

typedef struct Atom {
    char pred[ATOM_PRED_MAX];
    int arity;
    Term *args[TERM_MAX_ARITY];
} Atom;

/*
 * A literal.  Atoms live in a global pool; a literal only stores the
 * atom's index and its polarity.  Two literals are equal iff both fields
 * agree, and complementary iff only the polarity differs.
 */
typedef struct Lit {
    int atom_id;
    bool neg;
} Lit;

void atom_pool_init(void);
int intern_atom(const Atom *a);
const Atom *get_atom(int atom_id);
int atom_count(void);

bool lit_equal(Lit a, Lit b);
bool lit_complement(Lit a, Lit b);
Lit lit_negate(Lit a);

void atom_print(FILE *out, const Atom *a);
void lit_print(FILE *out, Lit l);

#endif /* MINI_PROVER_ATOM_H */
