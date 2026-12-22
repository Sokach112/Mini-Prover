#ifndef MINI_PROVER_TABLES_H
#define MINI_PROVER_TABLES_H

#include <stdbool.h>
#include <stddef.h>

#include "atom.h"

/*
 * Data structures from Davis, Logemann & Loveland (1962), section 2.
 *
 *   conj_tab     one entry per literal occurrence of the live clauses
 *   formula_tab  per atom: two occurrence chains plus counts, and a
 *                doubly linked list of the atoms that still occur
 *   ready_list   literals whose atom is eligible for a unit / pure move
 *   tape_stack   LIFO storage for deferred splitting branches
 */

#define CONJ_MAX 65536
#define READY_MAX 8192
#define TAPE_MAX 4096

typedef struct ConjEntry {
    Lit lit;
    int clause_id;
    int next_same;      /* next occurrence of the same literal       */
    int next_in_clause; /* next literal of the same clause            */
    bool alive;
} ConjEntry;

typedef struct FormulaEntry {
    int pos_head, neg_head;
    int pos_cnt, neg_cnt;
    int total;                    /* pos_cnt + neg_cnt                  */
    int prev_atom, next_atom;      /* active-atom list                   */
} FormulaEntry;

typedef enum ReadyReason {
    READY_UNIT = 0,
    READY_PURE = 1
} ReadyReason;

typedef struct ReadyItem {
    int atom_id;
    bool neg;
    int reason;
} ReadyItem;

/*
 * A split leaves one branch on the tape.  snapshot is the position in the
 * Processor's undo log at the split, so restoring it rewinds every clause
 * change made while exploring a branch.
 */
typedef struct TapeRecord {
    int split_atom;
    bool pending_neg; /* the branch not yet processed: assign ~p true */
    size_t snapshot;
} TapeRecord;

extern ConjEntry conj_tab[CONJ_MAX];
extern int conj_count;
extern FormulaEntry formula_tab[ATOM_MAX];
extern ReadyItem ready_list[READY_MAX];
extern int ready_top;
extern TapeRecord tape_stack[TAPE_MAX];
extern int tape_top;
extern bool inconsistent;

/*
 * tables_init() resets the tables, the ready list, the tape and the
 * inconsistency flag, then builds everything from the clauses that are
 * currently in the clause pool.  tables_rebuild() does the rebuilding
 * part only (the tape is preserved).
 */
void tables_init(void);
void tables_rebuild(void);

bool ready_contains(int atom_id, bool neg);
void push_ready(int atom_id, bool neg, int reason);

void tape_push(TapeRecord record);
TapeRecord tape_pop(void);
bool tape_empty(void);

/*
 * Heuristic choice of the next atom to split on.  Returns -1 when no atom
 * occurs any more (the current clause set is then consistent).
 */
int tables_pick_split_atom(void);

int tables_formula_pos_cnt(int atom_id);
int tables_formula_neg_cnt(int atom_id);

#endif /* MINI_PROVER_TABLES_H */
