#include "parser.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "util.h"

/* ------------------------------------------------------------------ */
/* Lexer                                                               */
/* ------------------------------------------------------------------ */

typedef enum TokenKind {
    TK_EOF,
    TK_IDENT,
    TK_LPAREN,
    TK_RPAREN,
    TK_COMMA,
    TK_DOT,
    TK_NOT,
    TK_AND,
    TK_OR,
    TK_IMP,
    TK_IFF,
    TK_FORALL,
    TK_EXISTS,
    TK_BAD
} TokenKind;

typedef struct Token {
    TokenKind kind;
    char text[TERM_MAX_NAME];
    size_t pos;
} Token;

#define PARSER_MAX_SCOPE 128

typedef struct Bound {
    char source[TERM_MAX_NAME];
    char internal[TERM_MAX_NAME];
} Bound;

typedef struct Parser {
    const char *input;
    size_t pos;
    Token tok;
    Bound bound[PARSER_MAX_SCOPE];
    int bound_count;
    int var_counter;
    bool failed;
    char error[256];
} Parser;

static void syntax_error(Parser *p, const char *fmt, ...)
{
    if (p->failed) {
        return;
    }
    p->failed = true;
    int used = snprintf(p->error, sizeof(p->error), "at byte %zu: ", p->tok.pos);
    if (used < 0) {
        used = 0;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p->error + used, sizeof(p->error) - (size_t)used, fmt, ap);
    va_end(ap);
}

static void advance(Parser *p)
{
    while (isspace((unsigned char)p->input[p->pos])) {
        p->pos++;
    }
    Token *t = &p->tok;
    t->pos = p->pos;
    t->text[0] = '\0';
    const char *s = p->input + p->pos;
    unsigned char c = (unsigned char)s[0];

    if (c == '\0') {
        t->kind = TK_EOF;
        return;
    }
    if (strncmp(s, "<->", 3) == 0) {
        p->pos += 3;
        t->kind = TK_IFF;
        return;
    }
    if (strncmp(s, "->", 2) == 0) {
        p->pos += 2;
        t->kind = TK_IMP;
        return;
    }
    if (strncmp(s, "/\\", 2) == 0) {
        p->pos += 2;
        t->kind = TK_AND;
        return;
    }
    if (strncmp(s, "\\/", 2) == 0) {
        p->pos += 2;
        t->kind = TK_OR;
        return;
    }
    if (c == '(') { p->pos++; t->kind = TK_LPAREN; return; }
    if (c == ')') { p->pos++; t->kind = TK_RPAREN; return; }
    if (c == ',') { p->pos++; t->kind = TK_COMMA; return; }
    if (c == '.') { p->pos++; t->kind = TK_DOT; return; }
    if (c == '~' || c == '!') { p->pos++; t->kind = TK_NOT; return; }
    if (c == '&') { p->pos++; t->kind = TK_AND; return; }
    if (c == '|') { p->pos++; t->kind = TK_OR; return; }

    if (isalpha(c) || c == '_') {
        size_t start = p->pos;
        while (isalnum((unsigned char)p->input[p->pos]) ||
               p->input[p->pos] == '_') {
            p->pos++;
        }
        size_t len = p->pos - start;
        if (len >= TERM_MAX_NAME) {
            syntax_error(p, "identifier is longer than 31 characters");
            t->kind = TK_BAD;
            return;
        }
        memcpy(t->text, s, len);
        t->text[len] = '\0';
        if (strcmp(t->text, "forall") == 0) {
            t->kind = TK_FORALL;
        } else if (strcmp(t->text, "exists") == 0) {
            t->kind = TK_EXISTS;
        } else {
            t->kind = TK_IDENT;
        }
        return;
    }

    syntax_error(p, "unexpected character '%c'", c);
    t->kind = TK_BAD;
    p->pos++;
}

/* ------------------------------------------------------------------ */
/* Formula construction                                                */
/* ------------------------------------------------------------------ */

static Formula *new_formula(FormulaKind kind)
{
    Formula *f = xcalloc(1, sizeof(*f));
    f->kind = kind;
    f->atom_id = -1;
    return f;
}

static Formula *new_atom(int atom_id)
{
    Formula *f = new_formula(FORM_ATOM);
    f->atom_id = atom_id;
    return f;
}

static Formula *new_unary(FormulaKind kind, Formula *child)
{
    Formula *f = new_formula(kind);
    f->left = child;
    return f;
}

static Formula *new_binary(FormulaKind kind, Formula *left, Formula *right)
{
    Formula *f = new_formula(kind);
    f->left = left;
    f->right = right;
    return f;
}

static Formula *new_quantifier(FormulaKind kind, const char *var, Formula *body)
{
    Formula *f = new_formula(kind);
    strcpy(f->var, var);
    f->left = body;
    return f;
}

void formula_free(Formula *f)
{
    if (f == NULL) {
        return;
    }
    formula_free(f->left);
    formula_free(f->right);
    free(f);
}

static Formula *formula_copy(const Formula *f)
{
    switch (f->kind) {
    case FORM_ATOM:
        return new_atom(f->atom_id);
    case FORM_NOT:
        return new_unary(FORM_NOT, formula_copy(f->left));
    case FORM_FORALL:
    case FORM_EXISTS:
        return new_quantifier(f->kind, f->var, formula_copy(f->left));
    default:
        return new_binary(f->kind, formula_copy(f->left), formula_copy(f->right));
    }
}

Formula *formula_negate(const Formula *f)
{
    return new_unary(FORM_NOT, formula_copy(f));
}

/* ------------------------------------------------------------------ */
/* Recursive-descent parser                                            */
/* ------------------------------------------------------------------ */

static const char *lookup_bound(const Parser *p, const char *source)
{
    for (int i = p->bound_count - 1; i >= 0; i--) {
        if (strcmp(p->bound[i].source, source) == 0) {
            return p->bound[i].internal;
        }
    }
    return NULL;
}

static Term *parse_term(Parser *p)
{
    if (p->tok.kind != TK_IDENT) {
        syntax_error(p, "expected a term");
        return NULL;
    }
    char name[TERM_MAX_NAME];
    strcpy(name, p->tok.text);
    advance(p);

    const char *internal = lookup_bound(p, name);
    if (p->tok.kind != TK_LPAREN) {
        return internal != NULL ? term_var(internal) : term_const(name);
    }
    if (internal != NULL) {
        syntax_error(p, "bound variable '%s' used as a function", name);
        return NULL;
    }

    advance(p); /* '(' */
    Term *args[TERM_MAX_ARITY];
    int n = 0;
    if (p->tok.kind != TK_RPAREN) {
        for (;;) {
            if (n >= TERM_MAX_ARITY) {
                syntax_error(p, "function has more than %d arguments", TERM_MAX_ARITY);
                for (int i = 0; i < n; i++) {
                    term_free(args[i]);
                }
                return NULL;
            }
            Term *arg = parse_term(p);
            if (arg == NULL) {
                for (int i = 0; i < n; i++) {
                    term_free(args[i]);
                }
                return NULL;
            }
            args[n++] = arg;
            if (p->tok.kind != TK_COMMA) {
                break;
            }
            advance(p);
        }
    }
    if (p->tok.kind != TK_RPAREN) {
        syntax_error(p, "expected ')' after term arguments");
        for (int i = 0; i < n; i++) {
            term_free(args[i]);
        }
        return NULL;
    }
    advance(p);
    if (n == 0) {
        return term_const(name);
    }
    Term *result = term_func(name, n, (const Term *const *)args);
    for (int i = 0; i < n; i++) {
        term_free(args[i]);
    }
    return result;
}

static Formula *parse_iff(Parser *p);

static Formula *parse_primary(Parser *p)
{
    if (p->tok.kind == TK_LPAREN) {
        advance(p);
        Formula *f = parse_iff(p);
        if (f == NULL) {
            return NULL;
        }
        if (p->tok.kind != TK_RPAREN) {
            syntax_error(p, "expected ')'");
            formula_free(f);
            return NULL;
        }
        advance(p);
        return f;
    }
    if (p->tok.kind != TK_IDENT) {
        syntax_error(p, "expected an atomic formula");
        return NULL;
    }

    Atom a;
    memset(&a, 0, sizeof(a));
    strcpy(a.pred, p->tok.text);
    advance(p);

    if (p->tok.kind == TK_LPAREN) {
        advance(p);
        if (p->tok.kind != TK_RPAREN) {
            for (;;) {
                if (a.arity >= TERM_MAX_ARITY) {
                    syntax_error(p, "predicate has more than %d arguments", TERM_MAX_ARITY);
                    for (int i = 0; i < a.arity; i++) {
                        term_free(a.args[i]);
                    }
                    return NULL;
                }
                Term *arg = parse_term(p);
                if (arg == NULL) {
                    for (int i = 0; i < a.arity; i++) {
                        term_free(a.args[i]);
                    }
                    return NULL;
                }
                a.args[a.arity++] = arg;
                if (p->tok.kind != TK_COMMA) {
                    break;
                }
                advance(p);
            }
        }
        if (p->tok.kind != TK_RPAREN) {
            syntax_error(p, "expected ')' after atom arguments");
            for (int i = 0; i < a.arity; i++) {
                term_free(a.args[i]);
            }
            return NULL;
        }
        advance(p);
    }

    int atom_id = intern_atom(&a);
    for (int i = 0; i < a.arity; i++) {
        term_free(a.args[i]);
    }
    return new_atom(atom_id);
}

static Formula *parse_unary(Parser *p)
{
    if (p->tok.kind == TK_NOT) {
        advance(p);
        Formula *child = parse_unary(p);
        if (child == NULL) {
            return NULL;
        }
        return new_unary(FORM_NOT, child);
    }

    if (p->tok.kind == TK_FORALL || p->tok.kind == TK_EXISTS) {
        FormulaKind kind = p->tok.kind == TK_FORALL ? FORM_FORALL : FORM_EXISTS;
        advance(p);
        if (p->tok.kind != TK_IDENT) {
            syntax_error(p, "expected a variable after a quantifier");
            return NULL;
        }
        char source[TERM_MAX_NAME];
        strcpy(source, p->tok.text);
        advance(p);
        if (p->tok.kind == TK_DOT) {
            advance(p); /* the dot is optional */
        }
        if (p->bound_count >= PARSER_MAX_SCOPE) {
            syntax_error(p, "quantifier nesting is too deep");
            return NULL;
        }

        Bound *b = &p->bound[p->bound_count++];
        strcpy(b->source, source);
        snprintf(b->internal, sizeof(b->internal), "$x%d", p->var_counter++);

        Formula *body = parse_iff(p);
        p->bound_count--;
        if (body == NULL) {
            return NULL;
        }
        return new_quantifier(kind, b->internal, body);
    }

    return parse_primary(p);
}

static Formula *parse_and(Parser *p)
{
    Formula *left = parse_unary(p);
    if (left == NULL) {
        return NULL;
    }
    while (p->tok.kind == TK_AND) {
        advance(p);
        Formula *right = parse_unary(p);
        if (right == NULL) {
            formula_free(left);
            return NULL;
        }
        left = new_binary(FORM_AND, left, right);
    }
    return left;
}

static Formula *parse_or(Parser *p)
{
    Formula *left = parse_and(p);
    if (left == NULL) {
        return NULL;
    }
    while (p->tok.kind == TK_OR) {
        advance(p);
        Formula *right = parse_and(p);
        if (right == NULL) {
            formula_free(left);
            return NULL;
        }
        left = new_binary(FORM_OR, left, right);
    }
    return left;
}

static Formula *parse_imp(Parser *p)
{
    Formula *left = parse_or(p);
    if (left == NULL) {
        return NULL;
    }
    if (p->tok.kind == TK_IMP) {
        advance(p);
        Formula *right = parse_imp(p); /* right associative */
        if (right == NULL) {
            formula_free(left);
            return NULL;
        }
        return new_binary(FORM_IMP, left, right);
    }
    return left;
}

static Formula *parse_iff(Parser *p)
{
    Formula *left = parse_imp(p);
    if (left == NULL) {
        return NULL;
    }
    while (p->tok.kind == TK_IFF) {
        advance(p);
        Formula *right = parse_imp(p);
        if (right == NULL) {
            formula_free(left);
            return NULL;
        }
        left = new_binary(FORM_IFF, left, right);
    }
    return left;
}

Formula *parse_formula(const char *text)
{
    Parser p;
    memset(&p, 0, sizeof(p));
    p.input = text;

    advance(&p);
    Formula *f = parse_iff(&p);
    if (f == NULL) {
        fprintf(stderr, "parse error %s\n", p.error);
        return NULL;
    }
    if (p.tok.kind != TK_EOF) {
        syntax_error(&p, "unexpected trailing input");
        fprintf(stderr, "parse error %s\n", p.error);
        formula_free(f);
        return NULL;
    }
    return f;
}

/* ------------------------------------------------------------------ */
/* Negation normal form                                                */
/* ------------------------------------------------------------------ */

/*
 * Build an NNF copy of f.  neg==true means "build the NNF of ~f".
 * Implications and biconditionals are removed here; negations are pushed
 * through quantifiers and connectives until they meet an atom.
 */
static Formula *nnf(const Formula *f, bool neg)
{
    switch (f->kind) {
    case FORM_ATOM: {
        Formula *a = new_atom(f->atom_id);
        return neg ? new_unary(FORM_NOT, a) : a;
    }
    case FORM_NOT:
        return nnf(f->left, !neg);
    case FORM_AND:
    case FORM_OR: {
        bool is_and = (f->kind == FORM_AND) != neg; /* AND stays AND if not negated */
        Formula *l = nnf(f->left, neg);
        Formula *r = nnf(f->right, neg);
        return new_binary(is_and ? FORM_AND : FORM_OR, l, r);
    }
    case FORM_IMP: {
        /* a -> b  ==  ~a | b */
        Formula *l = nnf(f->left, !neg);
        Formula *r = nnf(f->right, neg);
        return new_binary(!neg ? FORM_OR : FORM_AND, l, r);
    }
    case FORM_IFF: {
        Formula *af = nnf(f->left, false);
        Formula *bf = nnf(f->right, false);
        Formula *at = nnf(f->left, true);
        Formula *bt = nnf(f->right, true);
        if (!neg) {
            return new_binary(FORM_OR,
                              new_binary(FORM_AND, af, bf),
                              new_binary(FORM_AND, at, bt));
        }
        return new_binary(FORM_OR,
                          new_binary(FORM_AND, af, bt),
                          new_binary(FORM_AND, at, bf));
    }
    case FORM_FORALL:
    case FORM_EXISTS: {
        bool is_forall = (f->kind == FORM_FORALL) != neg;
        Formula *body = nnf(f->left, neg);
        return new_quantifier(is_forall ? FORM_FORALL : FORM_EXISTS, f->var, body);
    }
    }
    fatal("nnf: unknown formula kind");
    return NULL;
}

Formula *formula_nnf(const Formula *f)
{
    return nnf(f, false);
}

/* ------------------------------------------------------------------ */
/* Skolemization and dropping universals                               */
/* ------------------------------------------------------------------ */

static int atom_substitute(int atom_id, const char *var, const Term *value)
{
    const Atom *a = get_atom(atom_id);
    Term *args[TERM_MAX_ARITY];
    for (int i = 0; i < a->arity; i++) {
        args[i] = term_subst(a->args[i], var, value);
    }
    Atom b;
    memset(&b, 0, sizeof(b));
    strcpy(b.pred, a->pred);
    b.arity = a->arity;
    for (int i = 0; i < a->arity; i++) {
        b.args[i] = args[i];
    }
    int id = intern_atom(&b);
    for (int i = 0; i < a->arity; i++) {
        term_free(args[i]);
    }
    return id;
}

static Formula *formula_substitute_var(const Formula *f, const char *var,
                                       const Term *value)
{
    switch (f->kind) {
    case FORM_ATOM:
        return new_atom(atom_substitute(f->atom_id, var, value));
    case FORM_NOT:
        return new_unary(FORM_NOT,
                         formula_substitute_var(f->left, var, value));
    case FORM_AND:
    case FORM_OR:
    case FORM_IMP:
    case FORM_IFF:
        return new_binary(f->kind,
                          formula_substitute_var(f->left, var, value),
                          formula_substitute_var(f->right, var, value));
    case FORM_FORALL:
    case FORM_EXISTS:
        return new_quantifier(f->kind, f->var,
                              formula_substitute_var(f->left, var, value));
    }
    fatal("formula_substitute_var: unknown formula kind");
    return NULL;
}

static Formula *skolemize_rec(const Formula *f,
                              const char **universals,
                              int depth,
                              int *counter)
{
    switch (f->kind) {
    case FORM_ATOM:
        return new_atom(f->atom_id);
    case FORM_NOT:
        return new_unary(FORM_NOT, skolemize_rec(f->left, universals, depth, counter));
    case FORM_AND:
    case FORM_OR:
        return new_binary(f->kind,
                          skolemize_rec(f->left, universals, depth, counter),
                          skolemize_rec(f->right, universals, depth, counter));
    case FORM_FORALL: {
        if (depth >= PARSER_MAX_SCOPE) {
            fatal("too many nested universal quantifiers");
        }
        universals[depth] = f->var;
        Formula *body = skolemize_rec(f->left, universals, depth + 1, counter);
        return new_quantifier(FORM_FORALL, f->var, body);
    }
    case FORM_EXISTS: {
        if (depth > TERM_MAX_ARITY) {
            fatal("Skolem function would have more than TERM_MAX_ARITY arguments");
        }
        char name[TERM_MAX_NAME];
        snprintf(name, sizeof(name), "$sk%d", (*counter)++);

        Term *value;
        if (depth == 0) {
            value = term_const(name);
        } else {
            Term *args[TERM_MAX_ARITY];
            for (int i = 0; i < depth; i++) {
                args[i] = term_var(universals[i]);
            }
            value = term_func(name, depth, (const Term *const *)args);
            for (int i = 0; i < depth; i++) {
                term_free(args[i]);
            }
        }

        Formula *substituted = formula_substitute_var(f->left, f->var, value);
        term_free(value);
        Formula *result = skolemize_rec(substituted, universals, depth, counter);
        formula_free(substituted);
        return result;
    }
    default:
        fatal("formula_skolemize: formula must be in negation normal form");
    }
    return NULL;
}

Formula *formula_skolemize(const Formula *f)
{
    const char *universals[PARSER_MAX_SCOPE];
    int counter = 0;
    return skolemize_rec(f, universals, 0, &counter);
}

static Formula *drop_universals_rec(const Formula *f)
{
    switch (f->kind) {
    case FORM_ATOM:
        return new_atom(f->atom_id);
    case FORM_NOT:
        return new_unary(FORM_NOT, drop_universals_rec(f->left));
    case FORM_AND:
    case FORM_OR:
        return new_binary(f->kind,
                          drop_universals_rec(f->left),
                          drop_universals_rec(f->right));
    case FORM_FORALL:
        return drop_universals_rec(f->left);
    case FORM_EXISTS:
        fatal("formula_drop_universals: existential left in formula");
        return NULL;
    default:
        fatal("formula_drop_universals: formula must be quantifier-free NNF");
    }
    return NULL;
}

Formula *formula_drop_universals(const Formula *f)
{
    return drop_universals_rec(f);
}

/* ------------------------------------------------------------------ */
/* Tseitin CNF                                                         */
/* ------------------------------------------------------------------ */

typedef struct CnfContext {
    Matrix *out;
    int aux_counter;
    bool ok;
} CnfContext;

static Lit encode_formula(const Formula *f, CnfContext *ctx);

static int fresh_aux_atom(CnfContext *ctx)
{
    char name[ATOM_PRED_MAX];
    snprintf(name, sizeof(name), "$T%d", ctx->aux_counter++);
    Atom a;
    memset(&a, 0, sizeof(a));
    strcpy(a.pred, name);
    a.arity = 0;
    return intern_atom(&a);
}

static void cnf_add(CnfContext *ctx, const Lit *lits, int n)
{
    /* matrix_add returns -1 for a tautology, which is exactly what we want:
       a tautologous clause can simply be dropped from the CNF. */
    (void)matrix_add(ctx->out, lits, n);
}

/*
 * Return a literal equivalent to f and, for a compound node, add the
 * Tseitin clauses defining a fresh atom t <-> f.
 */
static Lit encode_formula(const Formula *f, CnfContext *ctx)
{
    Lit bad = { 0, false };
    switch (f->kind) {
    case FORM_ATOM:
        return (Lit){ f->atom_id, false };
    case FORM_NOT:
        if (f->left->kind != FORM_ATOM) {
            ctx->ok = false;
            return bad;
        }
        return (Lit){ f->left->atom_id, true };
    case FORM_AND: {
        Lit a = encode_formula(f->left, ctx);
        Lit b = encode_formula(f->right, ctx);
        if (!ctx->ok) {
            return bad;
        }
        int t = fresh_aux_atom(ctx);
        Lit T = { t, false };
        Lit nT = lit_negate(T);
        Lit c1[2] = { nT, a };
        Lit c2[2] = { nT, b };
        Lit c3[3] = { T, lit_negate(a), lit_negate(b) };
        cnf_add(ctx, c1, 2);
        cnf_add(ctx, c2, 2);
        cnf_add(ctx, c3, 3);
        return T;
    }
    case FORM_OR: {
        Lit a = encode_formula(f->left, ctx);
        Lit b = encode_formula(f->right, ctx);
        if (!ctx->ok) {
            return bad;
        }
        int t = fresh_aux_atom(ctx);
        Lit T = { t, false };
        Lit nT = lit_negate(T);
        Lit c1[2] = { T, lit_negate(a) };
        Lit c2[2] = { T, lit_negate(b) };
        Lit c3[3] = { nT, a, b };
        cnf_add(ctx, c1, 2);
        cnf_add(ctx, c2, 2);
        cnf_add(ctx, c3, 3);
        return T;
    }
    default:
        /* Implications, biconditionals and quantifiers must already be gone. */
        ctx->ok = false;
        return bad;
    }
}

int formula_to_matrix(const Formula *f, Matrix *out)
{
    int before = out->count;
    CnfContext ctx = { out, 0, true };
    Lit root = encode_formula(f, &ctx);
    if (!ctx.ok) {
        return -1;
    }
    Lit unit[1] = { root };
    cnf_add(&ctx, unit, 1);
    return out->count - before;
}
