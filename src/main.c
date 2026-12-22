/*
 * mini_prover: a classroom implementation of the Davis-Logemann-Loveland
 * (1962) procedure.  See README.md for the formula syntax.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"
#include "prover.h"

static void usage(const char *program)
{
    fprintf(stderr,
            "usage: %s [--instances N] [--file FILE | FORMULA]\n"
            "  FORMULA uses ~ & | -> <-> forall exists, e.g.\n"
            "  '%s \"forall x. P(x) -> P(x)\"'\n"
            "  With no formula, a small built-in example is proved.\n",
            program, program);
}

static char *read_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        fprintf(stderr, "cannot open %s\n", path);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long size = ftell(fp);
    if (size < 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    char *buffer = malloc((size_t)size + 1);
    if (buffer == NULL) {
        fclose(fp);
        return NULL;
    }
    size_t got = fread(buffer, 1, (size_t)size, fp);
    buffer[got] = '\0';
    fclose(fp);
    return buffer;
}

int main(int argc, char **argv)
{
    int max_instances = 5000;
    const char *file = NULL;
    const char *formula_text = NULL;
    char *owned_text = NULL;

    int i = 1;
    while (i < argc && argv[i][0] == '-') {
        if (strcmp(argv[i], "--instances") == 0 && i + 1 < argc) {
            max_instances = atoi(argv[++i]);
            if (max_instances <= 0) {
                fprintf(stderr, "--instances needs a positive integer\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--file") == 0 && i + 1 < argc) {
            file = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        } else {
            usage(argv[0]);
            return 2;
        }
        i++;
    }

    if (file != NULL) {
        owned_text = read_file(file);
        if (owned_text == NULL) {
            return 2;
        }
        formula_text = owned_text;
    } else if (i < argc) {
        /* Join the remaining arguments, so an unquoted formula also works. */
        size_t total = 1;
        for (int j = i; j < argc; j++) {
            total += strlen(argv[j]) + 1;
        }
        owned_text = malloc(total);
        if (owned_text == NULL) {
            return 1;
        }
        owned_text[0] = '\0';
        for (int j = i; j < argc; j++) {
            if (j > i) {
                strcat(owned_text, " ");
            }
            strcat(owned_text, argv[j]);
        }
        formula_text = owned_text;
    } else {
        formula_text = "forall x. (P(x) -> P(x))";
        printf("No formula given; using the built-in example:\n  %s\n",
               formula_text);
    }

    Formula *formula = parse_formula(formula_text);
    free(owned_text);
    if (formula == NULL) {
        return 2;
    }

    Result result = prove(formula, max_instances);
    switch (result) {
    case PROVED:
        puts("PROVED: the negation is inconsistent, so the formula is valid.");
        break;
    case UNKNOWN:
        printf("UNKNOWN: no refutation within %d instances.\n", max_instances);
        break;
    case OUT_OF_MEMORY:
        puts("OUT_OF_MEMORY: a fixed table or the Herbrand universe is full.");
        break;
    case PROVER_ERROR:
        puts("PROVER_ERROR: the formula could not be preprocessed.");
        break;
    }
    formula_free(formula);
    return result == PROVED ? 0 : 1;
}
