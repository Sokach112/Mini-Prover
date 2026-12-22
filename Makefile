CC      ?= cc
CFLAGS  ?= -Wall -Wextra -Wpedantic -Werror -O2 -std=c11
CPPFLAGS += -Isrc/include

SRC = src/main.c src/term.c src/atom.c src/clause.c src/tables.c \
      src/rules.c src/herbrand.c src/parser.c src/prover.c
OBJ = $(SRC:.c=.o)
BIN = mini_prover
HDRS = $(wildcard src/include/*.h)

TEST_SRC = tests/test-group.c tests/test-simple.c
TEST_BINS = test-group test-simple

.PHONY: all test sanitize clean

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJ)

src/%.o: src/%.c $(HDRS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# Every test is linked against the library modules, not against main.c.
test-group: tests/test-group.c src/term.o src/atom.o src/clause.o \
            src/tables.o src/rules.o
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $^

test-simple: tests/test-simple.c $(filter-out src/main.o,$(OBJ))
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $^

test: $(TEST_BINS)
	./test-group
	./test-simple

sanitize:
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -g \
	      -fsanitize=address,undefined \
	      src/term.c src/atom.c src/clause.c src/tables.c src/rules.c \
	      src/herbrand.c src/parser.c src/prover.c \
	      tests/test-group.c -o test-group_san
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -g \
	      -fsanitize=address,undefined \
	      src/term.c src/atom.c src/clause.c src/tables.c src/rules.c \
	      src/herbrand.c src/parser.c src/prover.c \
	      tests/test-simple.c -o test-simple_san
	./test-group_san
	./test-simple_san

clean:
	rm -f $(OBJ) $(BIN) $(TEST_BINS) test-group_san test-simple_san
