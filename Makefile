CC := gcc
CFLAGS := -Wall
INC_FLAGS := -Isrc/common -Isrc/lexer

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

.PHONY: clean all run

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