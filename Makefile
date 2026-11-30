CC      ?= gcc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra
LDLIBS  = -lm
SRC     = src/main.c src/sorts.c src/gen.c
BIN     = qsbench

all: $(BIN)

$(BIN): $(SRC) src/sorts.h src/sorts_impl.h src/gen.h
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

validate: $(BIN)
	./$(BIN) validate

calibrate: $(BIN)
	mkdir -p results
	./$(BIN) calibrate

bench: $(BIN)
	mkdir -p results
	./$(BIN) bench --M $(or $(M),50)

clean:
	rm -f $(BIN) $(BIN).exe

.PHONY: all validate calibrate bench clean
