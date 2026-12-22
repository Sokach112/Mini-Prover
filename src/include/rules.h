#ifndef MINI_PROVER_RULES_H
#define MINI_PROVER_RULES_H

#include <stdbool.h>

/*
 * The Processor of Davis, Logemann & Loveland (1962).
 *
 *   DELETE    delete all occurrences of a literal
 *   ELIMINATE delete all clauses that contain a literal
 *   unit      a one-literal clause assigns its literal to true
 *   pure      an atom with occurrences of only one polarity is set so
 *             that those occurrences are true
 *   splitting Rule III*: F is inconsistent iff both branches are
 *             inconsistent
 *
 * rules_consistent() expects a GROUND clause set in the clause pool.
 * It returns true for "consistent" and false for "inconsistent".  It
 * leaves the clause pool exactly as it found it.
 */

void rules_reset(void);
bool rules_consistent(void);

/* The two primitive operations, exposed so their effect can be tested. */
void delete_literal_occurrences(int atom_id, bool neg);
void eliminate_clauses_with(int atom_id, bool neg);

#endif /* MINI_PROVER_RULES_H */
