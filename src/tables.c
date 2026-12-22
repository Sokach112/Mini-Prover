#include "tables.h"

#include <assert.h>
#include <string.h>

#include "clause.h"
#include "util.h"

ConjEntry conj_tab[CONJ_MAX];
int conj_count = 0;
FormulaEntry formula_tab[ATOM_MAX];
ReadyItem ready_list[READY_MAX];
int ready_top = 0;
TapeRecord tape_stack[TAPE_MAX];
int tape_top = 0;
bool inconsistent = false;

static int formula_head = -1;

bool ready_contains(int atom_id, bool neg)
{
    for (int i = 0; i < ready_top; i++) {
        if (ready_list[i].atom_id == atom_id && ready_list[i].neg == neg) {
            return true;
        }
    }
    return false;
}

void push_ready(int atom_id, bool neg, int reason)
{
    if (ready_contains(atom_id, !neg)) {
        /* p and ~p are both ready: the clause set is inconsistent. */
        inconsistent = true;
        return;
    }
    if (ready_contains(atom_id, neg)) {
        return;
    }
    if (ready_top >= READY_MAX) {
        fatal("ready list exhausted (READY_MAX reached)");
    }
    ready_list[ready_top++] = (ReadyItem){ atom_id, neg, reason };
}

void tape_push(TapeRecord record)
{
    if (tape_top >= TAPE_MAX) {
        fatal("tape stack exhausted (TAPE_MAX reached)");
    }
    tape_stack[tape_top++] = record;
}

TapeRecord tape_pop(void)
{
    assert(tape_top > 0);
    return tape_stack[--tape_top];
}

bool tape_empty(void)
{
    return tape_top == 0;
}

static int occurrence_head_change(int atom_id, bool neg, int new_head)
{
    FormulaEntry *f = &formula_tab[atom_id];
    int old;
    if (neg) {
        old = f->neg_head;
        f->neg_head = new_head;
    } else {
        old = f->pos_head;
        f->pos_head = new_head;
    }
    return old;
}

void tables_rebuild(void)
{
    conj_count = 0;
    ready_top = 0;
    inconsistent = false;
    formula_head = -1;

    for (int a = 0; a < atom_count(); a++) {
        FormulaEntry *f = &formula_tab[a];
        f->pos_head = f->neg_head = -1;
        f->pos_cnt = f->neg_cnt = 0;
        f->total = 0;
        f->prev_atom = f->next_atom = -1;
    }

    for (int cid = 0; cid < clause_pool_count(); cid++) {
        Clause *c = get_clause(cid);
        if (!c->alive) {
            continue;
        }
        if (c->len == 0) {
            inconsistent = true;
            continue;
        }

        int previous_entry = -1;
        for (int k = 0; k < c->len; k++) {
            if (conj_count >= CONJ_MAX) {
                fatal("conjunction table exhausted (CONJ_MAX reached)");
            }
            Lit lit = c->lits[k];
            int idx = conj_count++;
            ConjEntry *e = &conj_tab[idx];
            e->lit = lit;
            e->clause_id = cid;
            e->alive = true;
            e->next_in_clause = -1;
            e->next_same = occurrence_head_change(lit.atom_id, lit.neg, idx);

            FormulaEntry *f = &formula_tab[lit.atom_id];
            if (lit.neg) {
                f->neg_cnt++;
            } else {
                f->pos_cnt++;
            }
            f->total++;

            if (previous_entry >= 0) {
                conj_tab[previous_entry].next_in_clause = idx;
            }
            previous_entry = idx;
        }

        if (c->len == 1) {
            push_ready(c->lits[0].atom_id, c->lits[0].neg, READY_UNIT);
        }
    }

    /* Pure literals: an atom whose live occurrences have just one polarity. */
    for (int a = 0; a < atom_count(); a++) {
        FormulaEntry *f = &formula_tab[a];
        if (f->pos_cnt > 0 && f->neg_cnt == 0) {
            push_ready(a, false, READY_PURE);
        } else if (f->neg_cnt > 0 && f->pos_cnt == 0) {
            push_ready(a, true, READY_PURE);
        }
    }

    /* Build the doubly linked list of atoms that still occur. */
    int last = -1;
    for (int a = 0; a < atom_count(); a++) {
        FormulaEntry *f = &formula_tab[a];
        if (f->total == 0) {
            continue;
        }
        f->prev_atom = last;
        if (last >= 0) {
            formula_tab[last].next_atom = a;
        } else {
            formula_head = a;
        }
        last = a;
    }
    if (last >= 0) {
        formula_tab[last].next_atom = -1;
    }
}

void tables_init(void)
{
    tape_top = 0;
    memset(tape_stack, 0, sizeof(tape_stack));
    tables_rebuild();
}

int tables_pick_split_atom(void)
{
    int best = -1;
    long best_score = -1;
    for (int a = formula_head; a >= 0; a = formula_tab[a].next_atom) {
        FormulaEntry *f = &formula_tab[a];
        /* Prefer a frequent, balanced atom: it tends to produce short clauses. */
        long score = (long)f->pos_cnt * (long)f->neg_cnt * 1024L + f->total;
        if (score > best_score) {
            best_score = score;
            best = a;
        }
    }
    return best;
}

int tables_formula_pos_cnt(int atom_id)
{
    return formula_tab[atom_id].pos_cnt;
}

int tables_formula_neg_cnt(int atom_id)
{
    return formula_tab[atom_id].neg_cnt;
}
