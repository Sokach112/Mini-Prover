/*
 * The group-theory example discussed in Davis, Logemann & Loveland (1962).
 *
 * P(x,y,z) reads "x * y = z".  The seven clauses below are the (largely
 * unit) clause set obtained after negating the conclusion that a left
 * inverse is also a right inverse.  Unit propagation closes them.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "atom.h"
#include "clause.h"
#include "rules.h"
#include "tables.h"
#include "term.h"

static int failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static int P(Term *x, Term *y, Term *z)
{
    Atom a;
    memset(&a, 0, sizeof(a));
    strcpy(a.pred, "P");
    a.arity = 3;
    a.args[0] = x;
    a.args[1] = y;
    a.args[2] = z;
    int id = intern_atom(&a);
    term_free(x);
    term_free(y);
    term_free(z);
    return id;
}

/*
 * Build the seven clauses.  The last clause is the negated conclusion:
 * without it the set is consistent.
 */
static void setup_group(bool with_negated_conclusion)
{
    atom_pool_init();
    clause_pool_init();
    rules_reset();

    Term *s = term_const("s");
    Term *e = term_const("e");
    Term *Is = term_func("I", 1, (const Term *const[]){ s });
    Term *IIs = term_func("I", 1, (const Term *const[]){ Is });

    /* P1 = P(I(I(s)), I(s), e), P2 = P(e, s, s), P3 = P(I(s), s, e),
       P4 = P(I(I(s)), e, s), P5 = P(e, I(s), I(s)), P7 = P(s, I(s), e) */
    int p1 = P(term_copy(IIs), term_copy(Is), term_copy(e));
    int p2 = P(term_copy(e), term_copy(s), term_copy(s));
    int p3 = P(term_copy(Is), term_copy(s), term_copy(e));
    int p4 = P(term_copy(IIs), term_copy(e), term_copy(s));
    int p5 = P(term_copy(e), term_copy(Is), term_copy(Is));
    int p7 = P(term_copy(s), term_copy(Is), term_copy(e));

    CHECK(add_clause((Lit[]){ { p1, false } }, 1) >= 0);
    CHECK(add_clause((Lit[]){ { p2, false } }, 1) >= 0);
    CHECK(add_clause((Lit[]){ { p3, false } }, 1) >= 0);
    CHECK(add_clause((Lit[]){ { p1, true }, { p2, true }, { p3, true }, { p4, false } }, 4) >= 0);
    CHECK(add_clause((Lit[]){ { p5, false } }, 1) >= 0);
    CHECK(add_clause((Lit[]){ { p5, true }, { p1, true }, { p4, true }, { p7, false } }, 4) >= 0);
    if (with_negated_conclusion) {
        CHECK(add_clause((Lit[]){ { p7, true } }, 1) >= 0);
    }

    term_free(s);
    term_free(e);
    term_free(Is);
    term_free(IIs);

    tables_init();
}

int main(void)
{
    /* The full seven-clause set is inconsistent: a proof is found. */
    setup_group(true);
    CHECK(!rules_consistent());

    /* The Processor restores the clause set it was given. */
    bool restored = true;
    for (int cid = 0; cid < clause_pool_count(); cid++) {
        restored = restored && get_clause(cid)->alive;
    }
    CHECK(restored);
    CHECK(tape_empty());

    /* Dropping the negated conclusion leaves a consistent set. */
    setup_group(false);
    CHECK(rules_consistent());

    if (failures != 0) {
        fprintf(stderr, "test-group: %d failure(s)\n", failures);
        return 1;
    }
    puts("test-group: ok");
    return 0;
}
