WARN = -std=c11 -Wall -Wextra -Wpedantic -Werror -Isrc
CFLAGS ?= -O2
.PHONY: test sanitize integration clean

sensor: src/main.c src/thermal.c src/thermal.h
	$(CC) $(CFLAGS) $(WARN) src/main.c src/thermal.c -o $@

protocol-test: tests/protocol.c src/thermal.c src/thermal.h
	$(CC) $(CFLAGS) $(WARN) -UNDEBUG tests/protocol.c src/thermal.c -o $@

test: sensor protocol-test
	./protocol-test
	@for node in 0 64 -1 7x; do ./sensor vcan0 $$node 2>/dev/null; test $$? -eq 2 || exit 1; done

sanitize:
	$(CC) $(WARN) -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all tests/protocol.c src/thermal.c -o checked-test
	./checked-test

integration: sensor
	python3 tests/vcan.py

clean:
	rm -f sensor protocol-test checked-test
