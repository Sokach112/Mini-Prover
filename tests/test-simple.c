/*
 * End-to-end tests for the formula front end, Herbrand generator and the
 * Processor: valid formulas must yield PROVED, invalid ones must not.
 */

#include <stdio.h>

#include "parser.h"
#include "prover.h"

static int failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static void expect_proved(const char *text, int max_instances)
{
    Formula *f = parse_formula(text);
    if (f == NULL) {
        fprintf(stderr, "FAIL: could not parse: %s\n", text);
        failures++;
        return;
    }
    Result got = prove(f, max_instances);
    if (got != PROVED) {
        fprintf(stderr, "FAIL: expected PROVED (got %d) for: %s\n", (int)got, text);
        failures++;
    }
    formula_free(f);
}

static void expect_exactly(const char *text, Result expected, int max_instances)
{
    Formula *f = parse_formula(text);
    if (f == NULL) {
        fprintf(stderr, "FAIL: could not parse: %s\n", text);
        failures++;
        return;
    }
    Result got = prove(f, max_instances);
    if (got != expected) {
        fprintf(stderr, "FAIL: expected result %d (got %d) for: %s\n",
                (int)expected, (int)got, text);
        failures++;
    }
    formula_free(f);
}

static void expect_not_proved(const char *text, int max_instances)
{
    Formula *f = parse_formula(text);
    if (f == NULL) {
        fprintf(stderr, "FAIL: could not parse: %s\n", text);
        failures++;
        return;
    }
    Result got = prove(f, max_instances);
    if (got == PROVED) {
        fprintf(stderr, "FAIL: invalid formula was reported PROVED: %s\n", text);
        failures++;
    }
    formula_free(f);
}

int main(void)
{
    /* Pure first-order tautologies. */
    expect_proved("forall x. (P(x) -> P(x))", 100);
    expect_proved("(forall x. P(x)) -> (exists y. P(y))", 100);
    expect_proved("forall x. (P(x) & Q(x)) -> exists y. P(y)", 100);
    expect_proved("exists x. (P(x) -> forall y. P(y))", 100);

    /* A proof that needs an instance built from the function symbol f. */
    expect_proved("(forall x. (P(x) -> P(f(x)))) -> (P(a) -> P(f(f(a))))", 200);

    /* Propositional cases: unit propagation, pure literals and splitting. */
    expect_proved("P | ~P", 100);
    expect_proved("(P | Q) & (~P | Q) -> Q", 100);
    expect_proved("(P -> Q) | (Q -> P)", 100);
    expect_proved("((P -> Q) -> P) -> P", 100);
    expect_proved("((P -> Q) & (Q -> R)) -> (P -> R)", 100);

    /* These are not valid; the bounded search must not claim a proof. */
    expect_exactly("P & ~P", UNKNOWN, 200);
    expect_exactly("(exists x. P(x)) -> forall y. P(y)", UNKNOWN, 200);
    expect_not_proved("forall x. (P(x) -> P(f(x)))", 200);

    if (failures != 0) {
        fprintf(stderr, "test-simple: %d failure(s)\n", failures);
        return 1;
    }
    puts("test-simple: ok");
    return 0;
}
