CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -g -MMD -MP
INC_FLAGS := -Isrc/common -Isrc/lexer -Isrc/parser -Isrc/semantic -Isrc/symtable -Isrc/codegen

CFLAGS += $(INC_FLAGS)

TARGET := ifj

.PHONY: all clean debug-clean run parser-tests codegen-test lexer-tests expression-test

#
#	Main build
#

all: $(TARGET)

# odkomentujte ty radky ktere nechcete kompilovat
SRC_FILES :=
SRC_FILES += src/main.c
SRC_FILES += $(wildcard src/codegen/*.c)
SRC_FILES += $(wildcard src/common/*.c)
SRC_FILES += $(wildcard src/lexer/*.c)
SRC_FILES += $(wildcard src/parser/*.c)
SRC_FILES += $(wildcard src/semantic/*.c)
SRC_FILES += $(wildcard src/symtable/*.c)

# odkomentujte nebo pridejte exclude soubor jestli chcete kompilovat bez neceho
EXCLUDE_SRC :=
#EXCLUDE_SRC += src/expression.c

SRC_FILES := $(filter-out $(EXCLUDE_SRC), $(SRC_FILES))
LIB_SRC_FILES := $(filter-out src/main.c, $(SRC_FILES))

OBJ_FILES := $(patsubst %.c, build/%.o, $(SRC_FILES))
DEP_FILES := $(OBJ_FILES:.o=.d)

$(TARGET): $(OBJ_FILES)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(OBJ_FILES) -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

-include $(DEP_FILES)

clean:
	-rm -rf build/ $(TARGET)

debug-clean:
	-rm -rf debug/

run: $(TARGET)
	./$(TARGET)



# =============================
#	   Parser test build
# =============================

PARSER_TEST_DIR := debug/parser/
PARSER_TEST_TARGET := $(PARSER_TEST_DIR)parser

PARSER_TEST_SRC :=
PARSER_TEST_SRC += tests/parser/test_parser.c
PARSER_TEST_SRC += $(wildcard src/common/*.c)
PARSER_TEST_SRC += $(wildcard src/parser/*.c)

PARSER_TEST_INC := -Isrc/common -Isrc/parser -Isrc/lexer

PARSER_TEST_CFLAGS := -std=c11 -Wall -g $(PARSER_TEST_INC)

PARSER_TEST_OBJ := $(patsubst %.c, $(PARSER_TEST_DIR)%.o, $(PARSER_TEST_SRC))

$(PARSER_TEST_TARGET): $(PARSER_TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(PARSER_TEST_OBJ) -o $@

$(PARSER_TEST_DIR)%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(PARSER_TEST_CFLAGS) -c $< -o $@

parser-tests: $(PARSER_TEST_TARGET)



# ===============================
#     EXPRESSION TEST RULES
# ===============================

# lexer.c is left out on purpose: the tests define their own mock get_token()
EXPR_TEST_SRC_FILES :=
EXPR_TEST_SRC_FILES += $(wildcard src/common/*.c)
EXPR_TEST_SRC_FILES += src/parser/ast.c
EXPR_TEST_SRC_FILES += src/parser/expression.c

EXPR_TEST_FILES := tests/parser/test_expr.c

EXPR_TEST_TARGETS := $(patsubst tests/parser/%.c, debug/parser/%, $(EXPR_TEST_FILES))

expression-test: $(EXPR_TEST_TARGETS)
	@echo "==========================="
	@echo "Running expression tests..."
	@echo "==========================="
	@for test in $(EXPR_TEST_TARGETS); do \
		echo "Running $$test"; \
		./$$test || exit 1; \
	done
	@printf "\nAll expression tests passed.\n\n"

debug/parser/%: tests/parser/%.c $(EXPR_TEST_SRC_FILES)
	@mkdir -p debug/parser
	$(CC) $(CFLAGS) $< $(EXPR_TEST_SRC_FILES) -o $@



# ===============================
#      CODEGEN TEST RULES
# ===============================

CG_TEST_SRC_FILES :=
CG_TEST_SRC_FILES += $(wildcard src/common/*.c)
CG_TEST_SRC_FILES += src/parser/ast.c
CG_TEST_SRC_FILES += src/codegen/codegen.c

CG_TEST_FILES := $(wildcard tests/codegen/*.c)

CG_TEST_TARGETS := $(patsubst tests/codegen/%.c, debug/codegen/%, $(CG_TEST_FILES))

codegen-test: $(CG_TEST_TARGETS)
	@echo "========================"
	@echo "Running codegen tests..."
	@echo "========================"
	@for test in $(CG_TEST_TARGETS); do \
		echo "Running $$test -> $$test.code"; \
		./$$test > $$test.code || exit 1; \
	done
	@printf "\nAll codegen tests done.\n\n"

debug/codegen/%: tests/codegen/%.c $(CG_TEST_SRC_FILES)
	@mkdir -p debug/codegen
	$(CC) $(CFLAGS) $< $(CG_TEST_SRC_FILES) -o $@



# =============================
#	   Lexer test build
# =============================

LEXER_TEST_DIR := debug/lexer/
LEXER_TEST_TARGET := $(LEXER_TEST_DIR)lexer

LEXER_TEST_SRC :=
LEXER_TEST_SRC += tests/lexer/lexer-test.c
LEXER_TEST_SRC += $(wildcard src/lexer/*.c)
LEXER_TEST_SRC += $(wildcard src/common/*.c)

LEXER_TEST_INC := -Isrc/common -Isrc/lexer

LEXER_TEST_CFLAGS := -std=c11 -Wall -g $(LEXER_TEST_INC)

LEXER_TEST_OBJ := $(patsubst %.c,$(LEXER_TEST_DIR)%.o,$(LEXER_TEST_SRC))

$(LEXER_TEST_TARGET): $(LEXER_TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(LEXER_TEST_OBJ) -o $@

$(LEXER_TEST_DIR)%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(LEXER_TEST_CFLAGS) -c $< -o $@

lexer-tests: $(LEXER_TEST_TARGET)