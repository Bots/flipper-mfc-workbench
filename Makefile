CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

.PHONY: test test-c test-python clean

test: test-c test-python

test-c: build/test_workflow_state build/test_card_classification build/test_capture_policy build/test_read_result build/test_recovery_status
	./build/test_workflow_state
	./build/test_card_classification
	./build/test_capture_policy
	./build/test_read_result
	./build/test_recovery_status

test-python:
	python3 -m unittest discover -s tests -p 'test_*.py' -v

build/test_workflow_state: tests/test_workflow_state.c src/workflow_state.c src/workflow_state.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_workflow_state.c src/workflow_state.c -o $@

build/test_card_classification: tests/test_card_classification.c src/card_classification.c src/card_classification.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_card_classification.c src/card_classification.c -o $@

build/test_capture_policy: tests/test_capture_policy.c src/capture_policy.c src/capture_policy.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_capture_policy.c src/capture_policy.c -o $@

build/test_read_result: tests/test_read_result.c src/read_result.c src/read_result.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_read_result.c src/read_result.c -o $@

build/test_recovery_status: tests/test_recovery_status.c src/recovery_status.c src/recovery_status.h
	mkdir -p build
	$(CC) $(CFLAGS) -Isrc tests/test_recovery_status.c src/recovery_status.c -o $@

clean:
	rm -rf build dist
