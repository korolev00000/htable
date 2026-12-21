CC          = gcc
PYTHON      = python3
DOXYGEN     = doxygen

CFLAGS_BASE = -Wall -Wextra -Wpedantic -std=c99 -D_POSIX_C_SOURCE=200809L -Iinclude
CFLAGS_SAN  = $(CFLAGS_BASE) -g -O1 -fsanitize=address,undefined
CFLAGS_OPT  = $(CFLAGS_BASE) -O2

LIB_SRCS    = src/htable.c \
              src/ht_chain.c \
              src/ht_double_hash.c \
              src/ht_robin_hood.c \
              src/ht_bounded_rh.c

UNIT_BIN    = tests/bin_unit
BENCH_BIN   = tests/bin_bench
RESULTS_DIR = tests/results
PLOTS_DIR   = tests/plots

DOXYFILE    = Doxyfile
DOCS_DIR    = docs
DOC_HTML    = $(DOCS_DIR)/html
DOC_LATEX   = $(DOCS_DIR)/latex
DOC_PDF     = $(DOCS_DIR)/htable_docs.pdf

.PHONY: all test bench plots docs docs-html docs-pdf clean

all: test bench plots

$(UNIT_BIN): $(LIB_SRCS) tests/test_unit.c
	$(CC) $(CFLAGS_SAN) $(LIB_SRCS) tests/test_unit.c -o $(UNIT_BIN)

$(BENCH_BIN): $(LIB_SRCS) tests/bench.c
	$(CC) $(CFLAGS_OPT) $(LIB_SRCS) tests/bench.c -o $(BENCH_BIN)

test: $(UNIT_BIN)
	./$(UNIT_BIN)

bench: $(BENCH_BIN)
	mkdir -p $(RESULTS_DIR)
	./$(BENCH_BIN)

plots:
	mkdir -p $(PLOTS_DIR)
	$(PYTHON) tests/plot_results.py

docs: docs-html docs-pdf

docs-html:
	rm -rf $(DOC_HTML)
	mkdir -p $(DOCS_DIR)
	( cat $(DOXYFILE); echo "GENERATE_HTML = YES"; echo "GENERATE_LATEX = NO" ) | $(DOXYGEN) -

docs-pdf:
	rm -rf $(DOC_LATEX) $(DOC_PDF)
	mkdir -p $(DOCS_DIR)
	( cat $(DOXYFILE); echo "GENERATE_HTML = NO"; echo "GENERATE_LATEX = YES" ) | $(DOXYGEN) -
	$(MAKE) -C $(DOC_LATEX)
	cp $(DOC_LATEX)/refman.pdf $(DOC_PDF)

clean:
	rm -rf $(UNIT_BIN) $(BENCH_BIN) $(RESULTS_DIR) $(PLOTS_DIR) $(DOCS_DIR)