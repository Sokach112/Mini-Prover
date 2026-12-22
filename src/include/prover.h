#ifndef MINI_PROVER_PROVER_H
#define MINI_PROVER_PROVER_H

#include "parser.h"

/*
 * Top-level result of trying to prove a first-order formula.
 *
 *   PROVED          a finite inconsistency among Herbrand instances was found
 *   UNKNOWN         the instance budget ran out before a proof was found
 *   OUT_OF_MEMORY   a fixed table / the Herbrand universe hit its cap
 *   PROVER_ERROR    the formula could not be preprocessed (e.g. not NNF)
 *
 * The function is a semi-decision procedure: UNKNOWN does not mean the
 * formula is invalid.
 */
typedef enum Result {
    PROVED,
    UNKNOWN,
    OUT_OF_MEMORY,
    PROVER_ERROR
} Result;

/*
 * Prove validity of f by refuting its negation:
 * negate -> NNF -> Skolemize -> drop universals -> CNF -> Herbrand
 * instances -> Processor consistency test.
 *
 * max_instances bounds the number of ground clause instances generated.
 * The global atom pool is persistent; clause-level state is reset here.
 */
Result prove(const Formula *f, int max_instances);

/* Restore the proof-search state (not the atom pool).  Mostly for tests. */
void prover_reset(void);

#endif /* MINI_PROVER_PROVER_H */
