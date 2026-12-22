#include "clause.h"

#include <stdio.h>
#include <string.h>

#include "util.h"

static Clause clause_pool[CLAUSE_MAX];
static int clause_pool_size = 0;

void clause_pool_init(void)
{
    clause_pool_size = 0;
}

int clause_normalize(const Lit *in, int n, Lit *out)
{
    if (n < 0 || n > CLAUSE_MAX_LITS) {
        fatal("clause has more than CLAUSE_MAX_LITS literals");
    }
    int m = 0;
    for (int i = 0; i < n; i++) {
        bool duplicate = false;
        for (int j = 0; j < m; j++) {
            if (lit_complement(in[i], out[j])) {
                return -1; /* tautology: always satisfied */
            }
            if (lit_equal(in[i], out[j])) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            out[m++] = in[i];
        }
    }
    return m;
}

int add_clause(const Lit *lits, int n)
{
    Lit norm[CLAUSE_MAX_LITS];
    int m = clause_normalize(lits, n, norm);
    if (m < 0) {
        return -1;
    }
    if (clause_pool_size >= CLAUSE_MAX) {
        fatal("clause pool exhausted (CLAUSE_MAX reached)");
    }
    int id = clause_pool_size++;
    Clause *c = &clause_pool[id];
    c->len = m;
    c->alive = true;
    for (int i = 0; i < m; i++) {
        c->lits[i] = norm[i];
    }
    return id;
}

Clause *get_clause(int clause_id)
{
    if (clause_id < 0 || clause_id >= clause_pool_size) {
        fatal("get_clause: invalid clause id");
    }
    return &clause_pool[clause_id];
}

int clause_pool_count(void)
{
    return clause_pool_size;
}

bool clause_is_unit(const Clause *c)
{
    return c->len == 1;
}

void clause_print(const Clause *c)
{
    if (c->len == 0) {
        fputs("<empty>", stdout);
        return;
    }
    for (int i = 0; i < c->len; i++) {
        if (i > 0) {
            fputs(" | ", stdout);
        }
        lit_print(stdout, c->lits[i]);
    }
}

void matrix_init(Matrix *m)
{
    m->items = NULL;
    m->count = 0;
    m->capacity = 0;
}

void matrix_free(Matrix *m)
{
    free(m->items);
    m->items = NULL;
    m->count = 0;
    m->capacity = 0;
}

int matrix_add(Matrix *m, const Lit *lits, int n)
{
    Lit norm[CLAUSE_MAX_LITS];
    int len = clause_normalize(lits, n, norm);
    if (len < 0) {
        return -1;
    }
    if (m->count == m->capacity) {
        m->capacity = m->capacity == 0 ? 16 : m->capacity * 2;
        m->items = xrealloc(m->items, (size_t)m->capacity * sizeof(*m->items));
    }
    Clause *c = &m->items[m->count];
    c->len = len;
    c->alive = true;
    for (int i = 0; i < len; i++) {
        c->lits[i] = norm[i];
    }
    return m->count++;
}
