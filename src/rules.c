#include "rules.h"

#include <assert.h>
#include <stdlib.h>

#include "clause.h"
#include "tables.h"
#include "util.h"

/*
 * Branching and simplification mutate the single clause pool.  Before a
 * clause is changed we save a copy of it in an undo log.  Undoing to a mark
 * rewinds the log and rebuilds the occurrence tables.
 */
typedef struct UndoEntry {
    int clause_id;
    Clause before;
} UndoEntry;

static UndoEntry *undo_log = NULL;
static size_t undo_len = 0;
static size_t undo_cap = 0;

void rules_reset(void)
{
    free(undo_log);
    undo_log = NULL;
    undo_len = 0;
    undo_cap = 0;
}

static void undo_save(int clause_id)
{
    if (undo_len == undo_cap) {
        undo_cap = undo_cap == 0 ? 64 : undo_cap * 2;
        undo_log = xrealloc(undo_log, undo_cap * sizeof(*undo_log));
    }
    undo_log[undo_len].clause_id = clause_id;
    undo_log[undo_len].before = *get_clause(clause_id);
    undo_len++;
}

static void undo_restore(size_t mark)
{
    while (undo_len > mark) {
        undo_len--;
        *get_clause(undo_log[undo_len].clause_id) = undo_log[undo_len].before;
    }
    tables_rebuild();
}

void delete_literal_occurrences(int atom_id, bool neg)
{
    for (int cid = 0; cid < clause_pool_count(); cid++) {
        Clause *c = get_clause(cid);
        if (!c->alive) {
            continue;
        }
        for (int i = 0; i < c->len; i++) {
            if (c->lits[i].atom_id == atom_id && c->lits[i].neg == neg) {
                undo_save(cid);
                for (int j = i; j + 1 < c->len; j++) {
                    c->lits[j] = c->lits[j + 1];
                }
                c->len--;
                break; /* normalised clauses have no duplicate literals */
            }
        }
    }
    tables_rebuild();
}

void eliminate_clauses_with(int atom_id, bool neg)
{
    for (int cid = 0; cid < clause_pool_count(); cid++) {
        Clause *c = get_clause(cid);
        if (!c->alive) {
            continue;
        }
        for (int i = 0; i < c->len; i++) {
            if (c->lits[i].atom_id == atom_id && c->lits[i].neg == neg) {
                undo_save(cid);
                c->alive = false;
                break;
            }
        }
    }
    tables_rebuild();
}

/*
 * Assign a literal to true: delete occurrences of its complement, then
 * eliminate every clause that contains the literal.  This is the common
 * body of the unit-clause and pure-literal rules.
 */
static void assign_literal(Lit lit)
{
    delete_literal_occurrences(lit.atom_id, !lit.neg);
    eliminate_clauses_with(lit.atom_id, lit.neg);
}

/*
 * Fire unit and pure-literal rules until the ready list is empty.  Returns
 * false as soon as the tables prove the clause set inconsistent.
 */
static bool simplify(void)
{
    while (ready_top > 0) {
        if (inconsistent) {
            return false;
        }
        ReadyItem item = ready_list[--ready_top];
        Lit lit = { item.atom_id, item.neg };
        assign_literal(lit);
    }
    return !inconsistent;
}

/*
 * Davis-Putnam-Loveland-Logemann style refutation with the paper's rules.
 * Returns true when a consistent branch was found.
 *
 * The deferred branch is stored on the tape, as in the original machine.
 * Clauses are never added here: splitting is implemented by assigning a
 * literal, which only needs DELETE and ELIMINATE.
 */
static bool refute(void)
{
    if (!simplify()) {
        return false;
    }

    int atom = tables_pick_split_atom();
    if (atom < 0) {
        return true; /* no active clauses left: consistent */
    }

    size_t mark = undo_len;
    tape_push((TapeRecord){ atom, true, mark });

    /* First branch: p is true. */
    assign_literal((Lit){ atom, false });
    bool first_consistent = refute();
    undo_restore(mark);

    if (first_consistent) {
        (void)tape_pop(); /* discard the deferred branch */
        return true;
    }

    /* Last branch written is the first read: p is false (~p is true). */
    TapeRecord deferred = tape_pop();
    assert(deferred.split_atom == atom);
    assert(deferred.pending_neg);
    assert(deferred.snapshot == mark);

    assign_literal((Lit){ atom, true });
    bool second_consistent = refute();
    undo_restore(mark);
    return second_consistent;
}

bool rules_consistent(void)
{
    tables_rebuild();
    size_t mark = undo_len;
    bool result = refute();
    undo_restore(mark);
    assert(tape_empty());
    return result;
}
