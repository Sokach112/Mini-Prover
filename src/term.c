#include "term.h"

#include <string.h>

#include "util.h"

static void copy_name(char dst[TERM_MAX_NAME], const char *src)
{
    if (strlen(src) >= TERM_MAX_NAME) {
        fatal("term name has more than 31 characters");
    }
    strcpy(dst, src);
}

Term *term_const(const char *name)
{
    Term *t = xcalloc(1, sizeof(*t));
    t->kind = TERM_CONST;
    copy_name(t->name, name);
    t->arity = 0;
    return t;
}

Term *term_var(const char *name)
{
    Term *t = xcalloc(1, sizeof(*t));
    t->kind = TERM_VAR;
    copy_name(t->name, name);
    t->arity = 0;
    return t;
}

Term *term_func(const char *name, int arity, const Term *const *args)
{
    if (arity < 1 || arity > TERM_MAX_ARITY) {
        fatal("function arity is outside 1..TERM_MAX_ARITY");
    }
    Term *t = xcalloc(1, sizeof(*t));
    t->kind = TERM_FUNC;
    copy_name(t->name, name);
    t->arity = arity;
    for (int i = 0; i < arity; i++) {
        t->args[i] = term_copy(args[i]);
    }
    return t;
}

Term *term_copy(const Term *t)
{
    if (t->kind == TERM_FUNC) {
        return term_func(t->name, t->arity, (const Term *const *)t->args);
    }
    if (t->kind == TERM_VAR) {
        return term_var(t->name);
    }
    return term_const(t->name);
}

void term_free(Term *t)
{
    if (t == NULL) {
        return;
    }
    for (int i = 0; i < t->arity; i++) {
        term_free(t->args[i]);
    }
    free(t);
}

bool term_equal(const Term *a, const Term *b)
{
    if (a->kind != b->kind || a->arity != b->arity ||
        strcmp(a->name, b->name) != 0) {
        return false;
    }
    for (int i = 0; i < a->arity; i++) {
        if (!term_equal(a->args[i], b->args[i])) {
            return false;
        }
    }
    return true;
}

bool term_is_ground(const Term *t)
{
    if (t->kind == TERM_VAR) {
        return false;
    }
    for (int i = 0; i < t->arity; i++) {
        if (!term_is_ground(t->args[i])) {
            return false;
        }
    }
    return true;
}

static const Term *find_value(const char *name,
                              const char *const *vars,
                              const Term *const *values,
                              int count)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(name, vars[i]) == 0) {
            return values[i];
        }
    }
    return NULL;
}

Term *term_subst_many(const Term *t,
                      const char *const *vars,
                      const Term *const *values,
                      int count)
{
    if (t->kind == TERM_VAR) {
        const Term *v = find_value(t->name, vars, values, count);
        return term_copy(v != NULL ? v : t);
    }
    if (t->kind == TERM_CONST) {
        return term_const(t->name);
    }
    Term *args[TERM_MAX_ARITY];
    for (int i = 0; i < t->arity; i++) {
        args[i] = term_subst_many(t->args[i], vars, values, count);
    }
    Term *r = term_func(t->name, t->arity, (const Term *const *)args);
    for (int i = 0; i < t->arity; i++) {
        term_free(args[i]);
    }
    return r;
}

Term *term_subst(const Term *t, const char *var, const Term *value)
{
    const char *vars[1] = { var };
    const Term *values[1] = { value };
    return term_subst_many(t, vars, values, 1);
}

static int collect_rec(const Term *t, const char **names, int count, int max_names)
{
    if (t->kind == TERM_VAR) {
        for (int i = 0; i < count; i++) {
            if (strcmp(names[i], t->name) == 0) {
                return count;
            }
        }
        if (count >= max_names) {
            fatal("too many distinct variables in one clause");
        }
        names[count++] = t->name;
        return count;
    }
    for (int i = 0; i < t->arity; i++) {
        count = collect_rec(t->args[i], names, count, max_names);
    }
    return count;
}

int term_collect_vars(const Term *t, const char **names, int count, int max_names)
{
    return collect_rec(t, names, count, max_names);
}

void term_print(FILE *out, const Term *t)
{
    if (t->kind == TERM_VAR || t->kind == TERM_CONST) {
        fputs(t->name, out);
        return;
    }
    fprintf(out, "%s(", t->name);
    for (int i = 0; i < t->arity; i++) {
        if (i > 0) {
            fputs(",", out);
        }
        term_print(out, t->args[i]);
    }
    fputc(')', out);
}
