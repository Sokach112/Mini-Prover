#ifndef MINI_PROVER_PARSER_H
#define MINI_PROVER_PARSER_H

#include <stdbool.h>

#include "atom.h"
#include "clause.h"

/*
 * Small first-order formulas, parsed from an ASCII syntax:
 *
 *   formula  ::= iff
 *   iff      ::= imp ( "<->" imp )*
 *   imp      ::= or ( "->" imp )?
 *   or       ::= and ( ("|" | "\/") and )*
 *   and      ::= unary ( ("&" | "/\") unary )*
 *   unary    ::= ("~" | "!") unary
 *              | ("forall" | "exists") IDENT ["."] formula
 *              | IDENT [ "(" term { "," term } ")" ]
 *              | "(" formula ")"
 *   term     ::= IDENT [ "(" term { "," term } ")" ]
 *
 * A quantifier takes as its body the complete formula to its right; use
 * parentheses to delimit it.  An identifier that is not bound by an
 * enclosing quantifier is a constant.  Bound variables are renamed to
 * unique internal names while parsing, which makes Skolemization simple.
 */

typedef enum FormulaKind {
    FORM_ATOM,
    FORM_NOT,
    FORM_AND,
    FORM_OR,
    FORM_IMP,
    FORM_IFF,
    FORM_FORALL,
    FORM_EXISTS
} FormulaKind;

typedef struct Formula {
    FormulaKind kind;
    int atom_id;                 /* FORM_ATOM                             */
    char var[TERM_MAX_NAME];     /* FORM_FORALL / FORM_EXISTS             */
    struct Formula *left;
    struct Formula *right;       /* only for binary connectives           */
} Formula;

/* Returns NULL (and prints a diagnostic) on a syntax error. */
Formula *parse_formula(const char *text);
void formula_free(Formula *f);
Formula *formula_negate(const Formula *f);

/*
 * The preprocessing pipeline:
 *   formula_nnf               push all negations to the atoms
 *   formula_skolemize         eliminate existentials (NNF input)
 *   formula_drop_universals   drop the remaining foralls
 *   formula_to_matrix         Tseitin CNF of a quantifier-free NNF formula
 *
 * Each function returns a new formula and leaves its argument untouched.
 */
Formula *formula_nnf(const Formula *f);
Formula *formula_skolemize(const Formula *f);
Formula *formula_drop_universals(const Formula *f);
int formula_to_matrix(const Formula *f, Matrix *out);

#endif /* MINI_PROVER_PARSER_H */
