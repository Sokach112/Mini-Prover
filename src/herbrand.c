#include "herbrand.h"

#include <string.h>

#include "atom.h"
#include "util.h"

typedef struct Symbol {
    char name[TERM_MAX_NAME];
    int arity;
} Symbol;

typedef struct SymbolList {
    Symbol *items;
    int count;
    int capacity;
} SymbolList;

struct Herbrand {
    Term **terms;
    int count;
    int max_terms;
    bool truncated;
};

static void symbol_list_add(SymbolList *list, const char *name, int arity)
{
    for (int i = 0; i < list->count; i++) {
        if (list->items[i].arity == arity &&
            strcmp(list->items[i].name, name) == 0) {
            return;
        }
    }
    if (list->count == list->capacity) {
        list->capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        list->items = xrealloc(list->items,
                               (size_t)list->capacity * sizeof(*list->items));
    }
    Symbol *s = &list->items[list->count++];
    memset(s, 0, sizeof(*s));
    strcpy(s->name, name);
    s->arity = arity;
}

static void collect_term_symbols(const Term *t, SymbolList *list)
{
    if (t->kind == TERM_CONST) {
        symbol_list_add(list, t->name, 0);
    } else if (t->kind == TERM_FUNC) {
        symbol_list_add(list, t->name, t->arity);
        for (int i = 0; i < t->arity; i++) {
            collect_term_symbols(t->args[i], list);
        }
    }
}

static bool add_term(Herbrand *h, Term *t)
{
    for (int i = 0; i < h->count; i++) {
        if (term_equal(h->terms[i], t)) {
            term_free(t);
            return false;
        }
    }
    if (h->count >= h->max_terms) {
        h->truncated = true;
        term_free(t);
        return false;
    }
    h->terms[h->count++] = t;
    return true;
}

/*
 * Build every f(t1,...,tk) with t1,...,tk drawn from the first available
 * terms.  "available" is frozen at the start of the round (round_size).
 */
static void enumerate_applications(Herbrand *h,
                                   const Symbol *sym,
                                   int depth,
                                   const Term **args,
                                   int round_size,
                                   bool *changed)
{
    if (h->count >= h->max_terms) {
        return;
    }
    if (depth == sym->arity) {
        Term *t = term_func(sym->name, sym->arity, args);
        if (add_term(h, t)) {
            *changed = true;
        }
        return;
    }
    for (int i = 0; i < round_size && h->count < h->max_terms; i++) {
        args[depth] = h->terms[i];
        enumerate_applications(h, sym, depth + 1, args, round_size, changed);
    }
}

Herbrand *herbrand_create(const Matrix *matrix, int max_terms)
{
    if (max_terms < 1) {
        max_terms = 1;
    }

    SymbolList symbols = { NULL, 0, 0 };
    for (int c = 0; c < matrix->count; c++) {
        const Clause *cl = &matrix->items[c];
        for (int i = 0; i < cl->len; i++) {
            const Atom *a = get_atom(cl->lits[i].atom_id);
            for (int k = 0; k < a->arity; k++) {
                collect_term_symbols(a->args[k], &symbols);
            }
        }
    }

    Herbrand *h = xcalloc(1, sizeof(*h));
    h->terms = xmalloc((size_t)max_terms * sizeof(*h->terms));
    h->max_terms = max_terms;
    h->count = 0;
    h->truncated = false;

    int constant_count = 0;
    for (int i = 0; i < symbols.count; i++) {
        if (symbols.items[i].arity == 0) {
            constant_count++;
            add_term(h, term_const(symbols.items[i].name));
        }
    }
    if (constant_count == 0) {
        /* A non-empty Herbrand universe is needed whenever variables occur. */
        add_term(h, term_const("$c0"));
    }

    bool changed = true;
    while (changed && h->count < h->max_terms) {
        changed = false;
        int round_size = h->count;
        for (int i = 0; i < symbols.count && h->count < h->max_terms; i++) {
            const Symbol *sym = &symbols.items[i];
            if (sym->arity == 0) {
                continue;
            }
            const Term *args[TERM_MAX_ARITY];
            enumerate_applications(h, sym, 0, args, round_size, &changed);
        }
    }
    if (h->count >= h->max_terms) {
        h->truncated = true;
    }

    free(symbols.items);
    return h;
}

void herbrand_free(Herbrand *h)
{
    if (h == NULL) {
        return;
    }
    for (int i = 0; i < h->count; i++) {
        term_free(h->terms[i]);
    }
    free(h->terms);
    free(h);
}

int herbrand_size(const Herbrand *h)
{
    return h->count;
}

const Term *herbrand_term(const Herbrand *h, int index)
{
    return h->terms[index];
}

bool herbrand_truncated(const Herbrand *h)
{
    return h->truncated;
}

int clause_variable_names(const Clause *clause, const char **names, int max_names)
{
    int count = 0;
    for (int i = 0; i < clause->len; i++) {
        const Atom *a = get_atom(clause->lits[i].atom_id);
        for (int k = 0; k < a->arity; k++) {
            count = term_collect_vars(a->args[k], names, count, max_names);
        }
    }
    return count;
}
