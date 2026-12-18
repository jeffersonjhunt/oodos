# The Guides (README.md): the drift check, its own tests, the indexes.
#
#   make check      # tools/check_docs.py
#   make check-tests # tools/test_check_docs.py, the check's own tests: when tools/check_docs.py changes
#   make coverage   # what is written, and what isn't yet
#   make index      # regenerate index/*.json from the entries
#   make prune      # take what is written now off tools/unwritten.txt
#
# The examples are built and run on the emulator by ../test/test_docs_examples.cpp,
# which needs ooe-6502's test API (examples/Makefile builds them on their own).

PYTHON = python3 -I -B

check:
	$(PYTHON) tools/check_docs.py

check-tests:
	$(PYTHON) tools/test_check_docs.py

coverage:
	$(PYTHON) tools/check_docs.py --coverage

index:
	$(PYTHON) tools/check_docs.py --write-index

prune:
	$(PYTHON) tools/check_docs.py --prune

.PHONY: check check-tests coverage index prune
