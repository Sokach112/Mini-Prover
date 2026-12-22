# mini_prover

A small first-order theorem prover organised the way Davis, Logemann &
Loveland (1962), *A Machine Program for Theorem-Proving*, describe the
machine:

```
negate target -> NNF -> Skolemize -> CNF -> Herbrand instances -> Processor
                                                               (consistency test)
```

It is a teaching implementation, not a competitive automatic theorem prover.
The original single-file demo (`../mini-prover.c`) is kept for comparison.

## Files

```
mini_prover/
├── Makefile
├── README.md
├── src/
│   ├── include/        all headers (found via -Isrc/include)
│   │   ├── util.h      xmalloc/xcalloc helpers
│   │   ├── term.h      TERM_CONST / TERM_VAR / TERM_FUNC, equality, substitution
│   │   ├── atom.h      interned atom pool + Lit; equal / complementary literals
│   │   ├── clause.h    clause pool, Matrix, clause normalisation
│   │   ├── tables.h    conjunction table, formula table, ready list, tape stack
│   │   ├── rules.h     DELETE / ELIMINATE, unit/pure, splitting, undo log
│   │   ├── herbrand.h  Herbrand universe, n-tuple enumeration, instantiation
│   │   ├── parser.h    formula AST, parser, NNF, Skolemization, Tseitin CNF
│   │   └── prover.h    prove(): QFL-Generator <-> Processor loop
│   ├── term.c, atom.c, clause.c, tables.c, rules.c,
│   │   herbrand.c, parser.c, prover.c   module implementations
│   └── main.c          CLI
└── tests/
    ├── test-group.c     the paper's group-theory clause set
    └── test-simple.c    end-to-end first-order examples
```

The include direction is `util -> term -> atom -> clause -> tables -> rules ->
prover -> main`, with `parser` and `herbrand` above `clause`.  No module
includes a header from a later layer.

## Build and run

```sh
make                 # builds ./mini_prover
make test            # builds and runs both tests
make sanitize        # the same tests under -fsanitize=address,undefined
make clean
```

```sh
./mini_prover 'forall x. (P(x) -> P(x))'
./mini_prover --instances 200 'forall x. (P(x) -> P(f(x)))'
./mini_prover --file formula.txt
./mini_prover         # prints and proves a small built-in example
```

Exit status: 0 = `PROVED`, 1 = `UNKNOWN` / `OUT_OF_MEMORY`, 2 = syntax or
usage error.

## Formula syntax

ASCII, recursive-descent grammar (see `parser.h` for the precise grammar):

```
~  !              negation
&  /\             conjunction
|  \/             disjunction
->                implication (right associative)
<->               biconditional
forall x. F       universal quantifier
exists x. F       existential quantifier
P(a, f(x))        atomic formula; f is a function symbol, P a predicate
```

Examples: `forall x. (P(x) -> P(f(x)))`, `(forall x. P(x)) -> (exists y.
P(y))`, `P | ~P`.

Details worth knowing:

* A quantifier takes the whole formula to its right as its body:
  `forall x. P(x) -> Q(x)` means `forall x. (P(x) -> Q(x))`.
  Use parentheses for a shorter scope: `(forall x. P(x)) -> Q(x)`.
* An identifier not bound by an enclosing quantifier is a constant, not a
  free variable.  Variables are always explicitly quantified.
* Parsing alpha-renames bound variables to unique internal names.  Skolem
  functions get names such as `$sk0`; Tseitin gates get `$T0`.  The `$`
  prefix cannot be typed in an input formula, so the names cannot clash.
* Predicates and functions have arity 0..4; a symbol's name has at most 31
  characters.
* There is no built-in equality, arithmetic, or induction.

## What the modules do

### Preprocessing (`parser.c`)

`parse_formula` builds a `Formula` AST.  `formula_negate`, `formula_nnf`,
`formula_skolemize` and `formula_drop_universals` implement the front end:
eliminate `->`/`<->`, push negation to the atoms, replace an existential
variable by a Skolem function of all enclosing universal variables, then
drop the universals.  `formula_to_matrix` turns the quantifier-free NNF
into clause templates in a `Matrix`.

The CNF step uses the Tseitin encoding (one fresh 0-ary predicate per
compound subformula plus its defining clauses).  It is equisatisfiable
with the matrix rather than logically equivalent to it; for refutation
that is exactly what is needed, and it avoids the exponential distribution
used by the original paper.

### Tables (`tables.c`)

`conj_tab` holds one entry per literal occurrence, with `next_same` chains
through `formula_tab[atom].pos_head/neg_head` and `next_in_clause` links
within a clause.  `formula_tab` stores the two polarities' counts and a
doubly linked list of atoms that still occur.  `ready_list` is rebuilt from
the live clause set after every rule application: it holds the literals of
all unit clauses and the literals of atoms that occur with only one
polarity.  If both polarities of one atom become ready, `inconsistent` is
set (the direct contradiction check).

`tape_stack` is a LIFO stack of `TapeRecord`.  A record stores the split
atom, the branch still pending (and its sign), and a mark in the undo log.

`tables_rebuild()` recomputes the occurrence links and counts in one linear
pass over the clause pool after each primitive operation.  This is the
straightforward substitute for the paper's in-place pointer surgery; the
data layout and meaning are the same.

### Rules (`rules.c`)

* `delete_literal_occurrences(atom, neg)` — DELETE all occurrences of that
  literal from clauses (removing them from each clause's literal array).
* `eliminate_clauses_with(atom, neg)` — ELIMINATE every clause containing
  that literal (set `alive=false`).
* `assign_literal(L)` — DELETE occurrences of `~L`, then ELIMINATE clauses
  containing `L`.  This is both the unit-clause rule and the pure-literal
  rule; a pure literal simply has no complement occurrences to delete.
* `simplify()` — pop the ready list until empty, or until inconsistency is
  established.
* `refute()` — pure recursion in DPLL style.  With no ready items it picks
  a balanced, frequent atom to split on via Rule III*.  It applies `p=true`
  first, keeping the deferred `p=false` branch on the tape.  If the first
  branch is consistent, the whole clause set is consistent; otherwise the
  record is popped, the undo log is rewound to its mark, and the deferred
  branch is explored.  F is inconsistent iff both branches are inconsistent.
* `rules_consistent()` returns true for consistent and false for
  inconsistent, and leaves the clause pool exactly as it found it (the
  top-level mark is restored too).

Every clause mutation is preceded by a copy of the clause in an undo log,
so branch restoration only has to rewind that log and rebuild the tables.
The tape supplies the saved branch and its mark.  No clauses are added
during the consistency test.

### Herbrand generator (`herbrand.c`)

`herbrand_create(matrix, max_terms)` collects the constant and function
symbols occurring in the matrix, starts with all constants (or inserts a
fresh dummy constant if there is none), and closes under function
application in breadth-first rounds.  The closure is capped at
`PROVER_MAX_TERMS` (64 in `prover.c`).

The prover enumerates tuples for one clause's variables by increasing
level: first all tuples with maximum index 0, then those whose maximum
index is exactly 1, and so on.  Each tuple gives a ground substitution;
`instantiate_clause()` substitutes into every term, interns the resulting
ground atoms, and calls `add_clause`.  Tautological instances are dropped
by the normaliser.

### Prover loop (`prover.c`)

`prove(formula, max_instances)` does the whole pipeline:
negate → NNF → Skolemize → drop universals → Tseitin CNF → build Herbrand
universe → for each level, for each clause template, generate instances,
add them to the clause pool, and call `rules_consistent()` after every
instance.  The first inconsistent finite set of quantifier-free clauses
is a proof of the original formula, so the result is `PROVED`.

`Result` values:

| value | meaning |
|---|---|
| `PROVED` | a contradiction was found among the generated instances |
| `UNKNOWN` | the instance budget ran out; the formula was not refuted |
| `OUT_OF_MEMORY` | the Herbrand term cap or a fixed-size table was reached |
| `PROVER_ERROR` | preprocessing failed (e.g. the matrix was not quantifier-free NNF) |

`UNKNOWN` does not mean the formula is invalid.  The procedure only
semi-decides validity, and the small caps are part of that.

## Differences from the proposed interface sketch

* `tables.c` exposes `tables_rebuild()` rather than a per-clause
  `table_add_clause()`; adding instances from the prover is followed by
  the next consistency test, which rebuilds from the current clause pool.
  This avoids having to keep all counts correct incrementally.
* `TapeRecord` carries `snapshot` (an undo-log mark) and its deferred
  branch sign; `rules.c` owns the undo log rather than `tables.c`.
* `herbrand.c` derives its signature from the matrix instead of taking one
  hard-coded constant and one unary function.
* The CNF step is Tseitin rather than distribution.
* `clause_normalize` (and `Matrix`) live in `clause.c`, and `util.h` is a
  tiny private header for allocation helpers.

## Limits

`ATOM_MAX=4096`, `CLAUSE_MAX=8192`, `CONJ_MAX=65536`, `READY_MAX=8192`,
`TAPE_MAX=4096`.  Exceeding one of these fixed tables aborts with a message
instead of silently corrupting state.  Skolem functions have at most
`TERM_MAX_ARITY=4` arguments (i.e. at most four enclosing universals at an
existential).  Search is bounded by `max_instances` and by 64 Herbrand
terms.  There is no clause learning, subsumption, or indexing beyond the
occurrence lists.

## Tests

* `tests/test-group.c` builds the seven-clause group-theory example from
  the paper.  It checks that the full set is inconsistent, that the
  Processor restores the set afterwards, and that dropping the negated
  conclusion leaves a consistent set.
* `tests/test-simple.c` checks valid and invalid propositional and
  first-order formulas through `prove`; some need a function-symbol
  instance, a pure literal, or splitting.

The Processor was additionally cross-checked against a brute-force truth
table on randomly generated clause sets during development.
