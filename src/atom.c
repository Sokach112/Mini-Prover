#include "atom.h"

#include <stdint.h>
#include <string.h>

#include "util.h"

#define ATOM_HASH_SIZE 8192 /* a power of two, at least twice ATOM_MAX */

static Atom atom_pool[ATOM_MAX];
static int atom_pool_count = 0;
static int atom_hash[ATOM_HASH_SIZE]; /* stores atom_id + 1, 0 means empty */

static uint64_t mix(uint64_t h, const void *data, size_t len)
{
    const unsigned char *bytes = data;
    for (size_t i = 0; i < len; i++) {
        h ^= bytes[i];
        h *= UINT64_C(1099511628211);
    }
    return h;
}

static uint64_t hash_term(uint64_t h, const Term *t)
{
    int kind = (int)t->kind;
    h = mix(h, &kind, sizeof(kind));
    h = mix(h, t->name, strlen(t->name));
    h = mix(h, &t->arity, sizeof(t->arity));
    for (int i = 0; i < t->arity; i++) {
        h = hash_term(h, t->args[i]);
    }
    return h;
}

static uint64_t hash_atom(const Atom *a)
{
    uint64_t h = UINT64_C(1469598103934665603);
    h = mix(h, a->pred, strlen(a->pred));
    h = mix(h, &a->arity, sizeof(a->arity));
    for (int i = 0; i < a->arity; i++) {
        h = hash_term(h, a->args[i]);
    }
    return h;
}

static bool atom_equal(const Atom *a, const Atom *b)
{
    if (a->arity != b->arity || strcmp(a->pred, b->pred) != 0) {
        return false;
    }
    for (int i = 0; i < a->arity; i++) {
        if (!term_equal(a->args[i], b->args[i])) {
            return false;
        }
    }
    return true;
}

void atom_pool_init(void)
{
    for (int i = 0; i < atom_pool_count; i++) {
        for (int k = 0; k < atom_pool[i].arity; k++) {
            term_free(atom_pool[i].args[k]);
        }
    }
    atom_pool_count = 0;
    memset(atom_hash, 0, sizeof(atom_hash));
}

int intern_atom(const Atom *a)
{
    if (a->arity < 0 || a->arity > TERM_MAX_ARITY) {
        fatal("atom arity is outside 0..TERM_MAX_ARITY");
    }
    if (strlen(a->pred) >= ATOM_PRED_MAX) {
        fatal("predicate name has more than 31 characters");
    }

    size_t slot = (size_t)(hash_atom(a) & (ATOM_HASH_SIZE - 1));
    while (atom_hash[slot] != 0) {
        int id = atom_hash[slot] - 1;
        if (atom_equal(&atom_pool[id], a)) {
            return id;
        }
        slot = (slot + 1) & (ATOM_HASH_SIZE - 1);
    }

    if (atom_pool_count >= ATOM_MAX) {
        fatal("atom pool exhausted (ATOM_MAX reached)");
    }

    int id = atom_pool_count++;
    Atom *dst = &atom_pool[id];
    memset(dst, 0, sizeof(*dst));
    strcpy(dst->pred, a->pred);
    dst->arity = a->arity;
    for (int i = 0; i < a->arity; i++) {
        dst->args[i] = term_copy(a->args[i]);
    }
    atom_hash[slot] = id + 1;
    return id;
}

const Atom *get_atom(int atom_id)
{
    if (atom_id < 0 || atom_id >= atom_pool_count) {
        fatal("get_atom: invalid atom id");
    }
    return &atom_pool[atom_id];
}

int atom_count(void)
{
    return atom_pool_count;
}

bool lit_equal(Lit a, Lit b)
{
    return a.atom_id == b.atom_id && a.neg == b.neg;
}

bool lit_complement(Lit a, Lit b)
{
    return a.atom_id == b.atom_id && a.neg != b.neg;
}

Lit lit_negate(Lit a)
{
    Lit r = { a.atom_id, !a.neg };
    return r;
}

void atom_print(FILE *out, const Atom *a)
{
    fputs(a->pred, out);
    if (a->arity > 0) {
        fputc('(', out);
        for (int i = 0; i < a->arity; i++) {
            if (i > 0) {
                fputs(", ", out);
            }
            term_print(out, a->args[i]);
        }
        fputc(')', out);
    }
}

void lit_print(FILE *out, Lit l)
{
    if (l.neg) {
        fputs("~", out);
    }
    atom_print(out, get_atom(l.atom_id));
}
