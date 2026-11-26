/**
 * 
 * File: main.c
 * Author: ?
 * Reviewer: ?
 * Date: 06.10.26
 * 
 * Description: Vstupní bod IFJ překladače. Čte zdrojový kód z stdin, spustí parser, sémantickou analýzu
 * a generátor kódu, a vytiskne IFJcode26 na stdout.
 * 
 */

#include <stdio.h>

#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "codegen.h"
#include "memory.h"

int main(int argc, char *argv[]) {
    char *fname = NULL;

    if (argc == 2) {
        fname = argv[1];
    } else if (argc > 2) {
        fprintf(stderr, "Usage: %s [source_file]\n", argv[0]);
        return 99;
    }

    // Inicializace lexeru (NULL -> cte z stdin, jinak otevre soubor)
    if (lexer_init(fname) != 0) {
        fprintf(stderr, "Error: Failed to open input file '%s'.\n", fname);
        return 99;
    }

    // Syntakticka analyza a sestaveni AST
    AstNode_t *ast_root = parse_program();
    if (ast_root == NULL) {
        return 99;
    }

    // Semanticka analyza
    semantic_analyze(ast_root);

    // Generovani ciloveho kodu
    generate_code(ast_root);

    // Pozn.: Pokud mate v ast.h / lexer.h uvolnovaci funkce (napr. ast_free(ast_root)),
    // pridejte jejich volani sem.

    void mem_cleanup(void);

    return 0;
}