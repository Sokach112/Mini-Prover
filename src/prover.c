#include "prover.h"

#include <stdbool.h>
#include <stdlib.h>

#include "atom.h"
#include "clause.h"
#include "herbrand.h"
#include "parser.h"
#include "rules.h"
#include "tables.h"
#include "util.h"

/*
 * How many ground terms we are willing to generate.  Small enough that
 * instance enumeration stays visibly finite, large enough for the examples.
 */
#define PROVER_MAX_TERMS 64

void prover_reset(void)
{
    clause_pool_init();
    rules_reset();
    tables_init();
}

/* ------------------------------------------------------------------ */
/* Ground instantiation                                                 */
/* ------------------------------------------------------------------ */

/*
 * Turn a clause template into a ground clause.  vars[] lists the template's
 * variables; the value of vars[i] is values[i].  Returns the new clause id,
 * or -1 if the instance is a tautology and add_clause dropped it.
 */
static int instantiate_clause(const Clause *tmpl,
                              const char *const *vars,
                              int nvars,
                              const Term *const *values)
{
    Lit lits[CLAUSE_MAX_LITS];
    for (int i = 0; i < tmpl->len; i++) {
        const Atom *a = get_atom(tmpl->lits[i].atom_id);
        Term *args[TERM_MAX_ARITY];
        for (int k = 0; k < a->arity; k++) {
            args[k] = term_subst_many(a->args[k], vars, values, nvars);
        }
        Atom ground;
        ground = *a; /* copies predicate name and arity */
        for (int k = 0; k < a->arity; k++) {
            ground.args[k] = args[k];
        }
        int id = intern_atom(&ground);
        for (int k = 0; k < a->arity; k++) {
            term_free(args[k]);
        }
        lits[i].atom_id = id;
        lits[i].neg = tmpl->lits[i].neg;
    }
    return add_clause(lits, tmpl->len);
}

/* ------------------------------------------------------------------ */
/* Instance enumeration                                                 */
/* ------------------------------------------------------------------ */

typedef struct InstanceSearch {
    Herbrand *herbrand;
    int max_instances;
    int tried;
    int indices[HERBRAND_MAX_VARS];
    bool proved;
    bool out_of_memory;
} InstanceSearch;

static bool search_exhausted(const InstanceSearch *s)
{
    return s->proved || s->out_of_memory || s->tried >= s->max_instances;
}

static void search_try_instance(InstanceSearch *s,
                                const Clause *tmpl,
                                const char *const *vars,
                                int nvars)
{
    if (s->tried >= s->max_instances) {
        return;
    }
    s->tried++;

    /* Avoid crashing in a fixed-size pool: report the limit instead. */
    if (clause_pool_count() + 1 >= CLAUSE_MAX ||
        atom_count() + 32 >= ATOM_MAX ||
        conj_count + tmpl->len >= CONJ_MAX) {
        s->out_of_memory = true;
        return;
    }

    const Term *values[HERBRAND_MAX_VARS];
    for (int i = 0; i < nvars; i++) {
        values[i] = herbrand_term(s->herbrand, s->indices[i]);
    }

    int cid = instantiate_clause(tmpl, vars, nvars, values);
    if (cid < 0) {
        return; /* tautology: it cannot help a refutation */
    }

    /* Add the instance to the current clause set and run the Processor. */
    if (!rules_consistent()) {
        s->proved = true;
    }
}

/*
 * Enumerate tuples (i_0,...,i_{k-1}) over {0,...,level} whose maximum is
 * exactly level.  This visits every tuple once, in increasing "norm".
 */
static void enumerate_tuples(InstanceSearch *s,
                             const Clause *tmpl,
                             const char *const *vars,
                             int nvars,
                             int depth,
                             int level,
                             bool used_level)
{
    if (search_exhausted(s)) {
        return;
    }
    if (depth == nvars) {
        if (used_level) {
            search_try_instance(s, tmpl, vars, nvars);
        }
        return;
    }
    for (int i = 0; i <= level; i++) {
        s->indices[depth] = i;
        enumerate_tuples(s, tmpl, vars, nvars, depth + 1, level,
                         used_level || i == level);
        if (search_exhausted(s)) {
            return;
        }
    }
}

/*
 * The QFL-Generator / Processor loop: add ground instances in increasing
 * term-norm order and call the Processor after every instance.  As soon as
 * the current finite set of quantifier-free lines is inconsistent, the
 * original formula has been proved.
 */
Result prove(const Formula *f, int max_instances)
{
    if (f == NULL) {
        return PROVER_ERROR;
    }

    Matrix matrix;
    matrix_init(&matrix);

    Formula *negated = formula_negate(f);
    Formula *nnf = formula_nnf(negated);
    Formula *skolem = formula_skolemize(nnf);
    Formula *quantifier_free = formula_drop_universals(skolem);
    int added = formula_to_matrix(quantifier_free, &matrix);
    formula_free(negated);
    formula_free(nnf);
    formula_free(skolem);
    formula_free(quantifier_free);

    if (added < 0) {
        matrix_free(&matrix);
        return PROVER_ERROR;
    }

    clause_pool_init();
    rules_reset();
    tables_init();

    Herbrand *herbrand = herbrand_create(&matrix, PROVER_MAX_TERMS);

    InstanceSearch search;
    search.herbrand = herbrand;
    search.max_instances = max_instances;
    search.tried = 0;
    search.proved = false;
    search.out_of_memory = false;

    int nterms = herbrand_size(herbrand);
    for (int level = 0; level < nterms && !search_exhausted(&search); level++) {
        for (int t = 0; t < matrix.count && !search_exhausted(&search); t++) {
            const Clause *tmpl = &matrix.items[t];
            const char *vars[HERBRAND_MAX_VARS];
            int nvars = clause_variable_names(tmpl, vars, HERBRAND_MAX_VARS);
            if (nvars == 0) {
                if (level == 0) {
                    search_try_instance(&search, tmpl, vars, 0);
                }
            } else {
                enumerate_tuples(&search, tmpl, vars, nvars, 0, level, false);
            }
        }
    }

    bool truncated = herbrand_truncated(herbrand);
    herbrand_free(herbrand);
    matrix_free(&matrix);

    if (search.proved) {
        return PROVED;
    }
    if (search.tried >= max_instances) {
        return UNKNOWN;
    }
    if (search.out_of_memory || truncated) {
        return OUT_OF_MEMORY;
    }
    return UNKNOWN;
}
