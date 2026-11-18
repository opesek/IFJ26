CC := gcc
CFLAGS := -Wall
INC_FLAGS := -Isrc/common -Isrc/lexer -Isrc/parser -Isrc/semantic -Isrc/symtable -Isrc/codegen

CFLAGS += $(INC_FLAGS)

TARGET := build/ifj

# odkomentujte ty radky ktere nechcete kompilovat
SRC_FILES :=
#SRC_FILES += src/main.c
#SRC_FILES += $(wildcard src/codegen/*.c)
SRC_FILES += $(wildcard src/common/*.c)
#SRC_FILES += $(wildcard src/lexer/*.c)
SRC_FILES += $(wildcard src/parser/*.c)
#SRC_FILES += $(wildcard src/semantic/*.c)
#SRC_FILES += $(wildcard src/symtable/*.c)

# odkomentuje nebo pridejte exclude soubor jestli chcete kompilovat bez neceho
EXCLUDE_SRC :=
EXCLUDE_SRC += src/parser/expression.c

SRC_FILES := $(filter-out $(EXCLUDE_SRC), $(SRC_FILES))


OBJ_FILES := $(patsubst %.c, build/%.o, $(SRC_FILES))

.PHONY: clean all run codegen-test

$(TARGET): $(OBJ_FILES)
	@mkdir -p build
	$(CC) $OBJ_FILES -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build/

run:
	./$(TARGET)

all:
	$(TARGET)


# ===============================
#      CODEGEN TEST RULES
# ===============================

CG_TEST_SRC_FILES := 
CG_TEST_SRC_FILES += $(wildcard src/common/*.c)
CG_TEST_SRC_FILES += src/parser/ast.c
CG_TEST_SRC_FILES += src/codegen/codegen.c

CG_TEST_FILES := $(wildcard tests/codegen/*.c)

CG_TEST_TARGETS := $(patsubst tests/codegen/%.c, build/%, $(CG_TEST_FILES))

codegen-test: $(CG_TEST_TARGETS)
	@echo "========================"
	@echo "Running codegen tests..."
	@echo "========================"
	@for test in $(CG_TEST_TARGETS); do \
		echo "Running $$test -> $$test.code"; \
		./$$test > $$test.code || exit 1; \
	done
	@printf "\nAll codegen tests done.\n\n"

build/%: tests/codegen/%.c $(CG_TEST_SRC_FILES)
	@mkdir -p build
	$(CC) $(CFLAGS) $< $(CG_TEST_SRC_FILES) -o $@