CC := gcc
CFLAGS := -Wall -g
INC_FLAGS := -Isrc/common -Isrc/lexer -Isrc/parser

CFLAGS += $(INC_FLAGS)

TARGET := build/ifj


.PHONY: clean all run parser-tests debug-clean

#
#	Main build
#

# odkomentujte ty radky ktere nechcete kompilovat
SRC_FILES :=
SRC_FILES += src/main.c
SRC_FILES += $(wildcard src/codegen/*.c)
SRC_FILES += $(wildcard src/common/*.c)
SRC_FILES += $(wildcard src/lexer/*.c)
SRC_FILES += $(wildcard src/parser/*.c)
SRC_FILES += $(wildcard src/semantic/*.c)
SRC_FILES += $(wildcard src/symtable/*.c)

# odkomentuje nebo pridejte exclude soubor jestli chcete kompilovat bez neceho
EXCLUDE_SRC :=
#EXCLUDE_SRC += src/parser/expression.c

SRC_FILES := $(filter-out $(EXCLUDE_SRC), $(SRC_FILES))

OBJ_FILES := $(patsubst %.c, build/%.o, $(SRC_FILES))


$(TARGET): $(OBJ_FILES)
	@mkdir -p build
	$(CC) $(OBJ_FILES) -o $@

parser_tests: $(OBJ_FILES)
	

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	-rm -rf build/

debug-clean:
	-rm -rf debug/

run:
	./build/$(TARGET)

all: $(TARGET)



#
#	Parser test build
#

PARSER_TEST_DIR := debug/parser/
PARSER_TEST_TARGET := $(PARSER_TEST_DIR)parser

PARSER_TEST_SRC :=
PARSER_TEST_SRC += tests/parser/test_parser.c
PARSER_TEST_SRC += $(wildcard src/common/*.c)
PARSER_TEST_SRC += $(wildcard src/parser/*.c)

PARSER_TEST_INC := -Isrc/common -Isrc/parser -Isrc/lexer

PARSER_TEST_CFLAGS := -g $(PARSER_TEST_INC)

PARSER_TEST_OBJ := $(patsubst %.c, $(PARSER_TEST_DIR)%.o, $(PARSER_TEST_SRC))

$(PARSER_TEST_TARGET): $(PARSER_TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(PARSER_TEST_OBJ) -o $@

$(PARSER_TEST_DIR)%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(PARSER_TEST_CFLAGS) -c $< -o $@

parser-tests: $(PARSER_TEST_TARGET)