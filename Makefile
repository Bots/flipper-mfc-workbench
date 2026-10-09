CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

.PHONY: test test-c test-python clean

test: test-c test-python

test-c: build/test_workflow_state
	./build/test_workflow_state

test-python:
	python3 -m unittest discover -s tests -p 'test_*.py' -v

build/test_workflow_state: tests/test_workflow_state.c src/workflow_state.c src/workflow_state.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_workflow_state.c src/workflow_state.c -o $@

clean:
	rm -rf build dist
