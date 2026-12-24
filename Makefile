CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -std=c99
SRC := src/jdict.c src/kana_c.c src/kana_num.c src/kana_speech.c
INC := -Iinclude
.PHONY: all test clean
all: build/kana_cli
build/kana_cli: $(SRC) examples/kana_cli.c include/kana_c.h include/jdict.h include/kana_speech.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(INC) $(SRC) examples/kana_cli.c -o $@
build/kana_test: $(SRC) tests/test.c include/kana_c.h include/jdict.h include/kana_speech.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(INC) $(SRC) tests/test.c -o $@
test: build/kana_test
	./build/kana_test tests/fixture.krd
clean:
	rm -rf build
