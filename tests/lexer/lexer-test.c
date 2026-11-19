/*
    File: lexer-test.c
    Description:
        Test runner for IFJ26 lexer.
        Redirects <input.txt> to stdin (or passes it to lexer_init with --file)
        and compares tokens produced by get_token() against <answers.txt>.

    answers.txt format:
        - One expected token type per line (e.g., T_INT, T_ID, T_EOL, T_EOF).
        - For literal tokens (T_INTLIT, T_DLIT, T_STRLIT), the expected value
          can be on the next line (compatible with existing answers files)
          or on the same line separated by whitespace (e.g., "T_INTLIT 5").
          Values are checked against token.val (int_val, double_val, str_val).
        - For T_ID (and other non-literal tokens like T_IMPORT_STR), an expected
          string value is optional and checked against token.token_string:
            * Same line: "T_ID myVar"
            * Next line: "T_ID\nmyVar" (if the next line is not a token type)
            * Omitted:   "T_ID" (checks type and that token.token_string is non-empty)

    USAGE:
        ./lexer-test <input.txt> <answers.txt>
        ./lexer-test --file <input.txt> <answers.txt>
*/

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "token.h"

#define LINE_BUF_SIZE 4096
#define DOUBLE_EPS 1e-9

typedef struct {
    FILE *fp;
    bool has_buffered;
    char buffer[LINE_BUF_SIZE];
} LineReader;

static double dabs(double x) {
    return x < 0.0 ? -x : x;
}

static void strip_newline(char *s) {
    s[strcspn(s, "\r\n")] = '\0';
}

static bool is_blank_line(const char *s) {
    while (*s != '\0') {
        if (!isspace((unsigned char)*s)) {
            return false;
        }
        s++;
    }
    return true;
}

static bool reader_next_line(LineReader *r, char *out, size_t out_size) {
    if (r->has_buffered) {
        strncpy(out, r->buffer, out_size - 1);
        out[out_size - 1] = '\0';
        r->has_buffered = false;
        return true;
    }
    if (fgets(out, (int)out_size, r->fp) == NULL) {
        return false;
    }
    strip_newline(out);
    return true;
}

static void reader_push_back(LineReader *r, const char *line) {
    strncpy(r->buffer, line, sizeof(r->buffer) - 1);
    r->buffer[sizeof(r->buffer) - 1] = '\0';
    r->has_buffered = true;
}

static const char *type_name(TokenType_t type) {
    switch (type) {
        case T_DEF:        return "T_DEF";
        case T_DO:         return "T_DO";
        case T_DOUBLE:     return "T_DOUBLE";
        case T_ELSE:       return "T_ELSE";
        case T_IF:         return "T_IF";
        case T_IMPORT:     return "T_IMPORT";
        case T_INT:        return "T_INT";
        case T_RETURN:     return "T_RETURN";
        case T_STRING:     return "T_STRING";
        case T_THEN:       return "T_THEN";
        case T_UNIT:       return "T_UNIT";
        case T_VAL:        return "T_VAL";
        case T_VAR:        return "T_VAR";
        case T_WHILE:      return "T_WHILE";
        case T_BOOLEAN:    return "T_BOOLEAN";
        case T_CASE:       return "T_CASE";
        case T_CLASS:      return "T_CLASS";
        case T_EXTENSION:  return "T_EXTENSION";
        case T_FOR:        return "T_FOR";
        case T_LIST:       return "T_LIST";
        case T_MATCH:      return "T_MATCH";
        case T_TYPE:       return "T_TYPE";
        case T_MAIN:       return "T_MAIN";
        case T_ADD:        return "T_ADD";
        case T_SUB:        return "T_SUB";
        case T_MUL:        return "T_MUL";
        case T_DIV:        return "T_DIV";
        case T_LT:         return "T_LT";
        case T_GT:         return "T_GT";
        case T_LE:         return "T_LE";
        case T_GE:         return "T_GE";
        case T_EQ:         return "T_EQ";
        case T_NEQ:        return "T_NEQ";
        case T_LPAR:       return "T_LPAR";
        case T_RPAR:       return "T_RPAR";
        case T_COL:        return "T_COL";
        case T_COMMA:      return "T_COMMA";
        case T_ASS:        return "T_ASS";
        case T_DOT:        return "T_DOT";
        case T_ID:         return "T_ID";
        case T_INTLIT:     return "T_INTLIT";
        case T_DLIT:       return "T_DLIT";
        case T_STRLIT:     return "T_STRLIT";
        case T_ULIT:       return "T_ULIT";
        case T_EOL:        return "T_EOL";
        case T_EOF:        return "T_EOF";
        case T_INDENT:     return "T_INDENT";
        case T_DEDENT:     return "T_DEDENT";
        case T_IMPORT_STR: return "T_IMPORT_STR";
        default:           return "T_UNKNOWN";
    }
}

static bool parse_token_type(const char *name, TokenType_t *out) {
    static const TokenType_t all_types[] = {
        T_DEF, T_DO, T_DOUBLE, T_ELSE, T_IF, T_IMPORT, T_INT, T_RETURN,
        T_STRING, T_THEN, T_UNIT, T_VAL, T_VAR, T_WHILE,
        T_BOOLEAN, T_CASE, T_CLASS, T_EXTENSION, T_FOR, T_LIST, T_MATCH, T_TYPE,
        T_MAIN,
        T_ADD, T_SUB, T_MUL, T_DIV,
        T_LT, T_GT, T_LE, T_GE,
        T_EQ, T_NEQ,
        T_LPAR, T_RPAR, T_COL, T_COMMA,
        T_ASS, T_DOT,
        T_ID,
        T_INTLIT, T_DLIT, T_STRLIT, T_ULIT,
        T_EOL, T_EOF, T_INDENT, T_DEDENT,
        T_IMPORT_STR
    };
    size_t count = sizeof(all_types) / sizeof(all_types[0]);
    for (size_t i = 0; i < count; i++) {
        if (strcmp(type_name(all_types[i]), name) == 0) {
            if (out != NULL) {
                *out = all_types[i];
            }
            return true;
        }
    }
    return false;
}

static void unescape_strlit(const char *src, char *dst, size_t dst_size) {
    size_t r = 0;
    size_t w = 0;
    while (src[r] != '\0' && w + 1 < dst_size) {
        if (src[r] == '\\' && src[r + 1] != '\0') {
            switch (src[r + 1]) {
                case 'n':  dst[w++] = '\n'; r += 2; break;
                case 't':  dst[w++] = '\t'; r += 2; break;
                case 'r':  dst[w++] = '\r'; r += 2; break;
                case '\\': dst[w++] = '\\'; r += 2; break;
                case '"':  dst[w++] = '"';  r += 2; break;
                default:   dst[w++] = src[r++]; break;
            }
        } else {
            dst[w++] = src[r++];
        }
    }
    dst[w] = '\0';
}

static void print_escaped(const char *s) {
    if (s == NULL) {
        printf("(null)");
        return;
    }
    putchar('"');
    for (size_t i = 0; s[i] != '\0'; i++) {
        switch (s[i]) {
            case '\n': printf("\\n"); break;
            case '\t': printf("\\t"); break;
            case '\r': printf("\\r"); break;
            case '\\': printf("\\\\"); break;
            case '"':  printf("\\\""); break;
            default:   putchar(s[i]); break;
        }
    }
    putchar('"');
}

static bool is_required_union_literal(TokenType_t type) {
    return type == T_INTLIT || type == T_DLIT || type == T_STRLIT;
}

static bool has_optional_string_val(TokenType_t type) {
    return type == T_ID || type == T_IMPORT_STR;
}

static int compare_answers(FILE *answers_fp) {
    LineReader reader = { .fp = answers_fp, .has_buffered = false };
    char line[LINE_BUF_SIZE];
    int errors = 0;
    int step = 0;

    while (reader_next_line(&reader, line, sizeof(line))) {
        if (is_blank_line(line)) {
            continue;
        }

        char exp_type_str[128];
        const char *inline_val = NULL;
        size_t i = 0;
        while (line[i] != '\0' && !isspace((unsigned char)line[i]) && i + 1 < sizeof(exp_type_str)) {
            exp_type_str[i] = line[i];
            i++;
        }
        exp_type_str[i] = '\0';

        if (line[i] != '\0') {
            while (line[i] != '\0' && isspace((unsigned char)line[i])) {
                i++;
            }
            if (line[i] != '\0') {
                inline_val = &line[i];
            }
        }

        TokenType_t exp_type;
        if (!parse_token_type(exp_type_str, &exp_type)) {
            printf("ERROR: Token #%d: unknown expected token type '%s' in answers file\n",
                   step, exp_type_str);
            errors++;
            step++;
            continue;
        }

        bool has_exp_val = false;
        char exp_val[LINE_BUF_SIZE];
        exp_val[0] = '\0';

        if (inline_val != NULL) {
            strncpy(exp_val, inline_val, sizeof(exp_val) - 1);
            exp_val[sizeof(exp_val) - 1] = '\0';
            has_exp_val = true;
        } else if (is_required_union_literal(exp_type)) {
            if (reader_next_line(&reader, exp_val, sizeof(exp_val))) {
                has_exp_val = true;
            } else {
                printf("ERROR: Token #%d (%s): missing expected value in answers file\n",
                       step, exp_type_str);
                errors++;
            }
        } else if (has_optional_string_val(exp_type)) {
            char next_line[LINE_BUF_SIZE];
            if (reader_next_line(&reader, next_line, sizeof(next_line))) {
                char probe[128];
                size_t p = 0;
                while (next_line[p] != '\0' && !isspace((unsigned char)next_line[p]) && p + 1 < sizeof(probe)) {
                    probe[p] = next_line[p];
                    p++;
                }
                probe[p] = '\0';

                if (!is_blank_line(next_line) && !parse_token_type(probe, NULL)) {
                    strncpy(exp_val, next_line, sizeof(exp_val) - 1);
                    exp_val[sizeof(exp_val) - 1] = '\0';
                    has_exp_val = true;
                } else {
                    reader_push_back(&reader, next_line);
                }
            }
        }

        Token_t token;
        memset(&token, 0, sizeof(token));
        get_token(&token);

        bool type_matches = (token.type == exp_type);
        if (!type_matches) {
            printf("MISMATCH: Token #%d (line %d, col %d): expected type %s, got %s\n",
                   step, token.pos_y, token.pos_x, exp_type_str, type_name(token.type));
            errors++;

            if (token.type == T_EOF) {
                printf("ERROR: Reached T_EOF early at token #%d while answers file still expects %s\n",
                       step, exp_type_str);
                step++;
                break;
            }
            step++;
            continue;
        }

        if (exp_type == T_INTLIT && has_exp_val) {
            errno = 0;
            char *endptr = NULL;
            long expected_int = strtol(exp_val, &endptr, 10);
            if (errno != 0 || endptr == exp_val || *endptr != '\0') {
                printf("ERROR: Token #%d (T_INTLIT): invalid integer '%s' in answers file\n",
                       step, exp_val);
                errors++;
            } else if (token.val.int_val != (int)expected_int) {
                printf("MISMATCH: Token #%d (T_INTLIT, line %d, col %d): expected %ld, got %d\n",
                       step, token.pos_y, token.pos_x, expected_int, token.val.int_val);
                errors++;
            }
        } else if (exp_type == T_DLIT && has_exp_val) {
            errno = 0;
            char *endptr = NULL;
            double expected_double = strtod(exp_val, &endptr);
            if (errno != 0 || endptr == exp_val || *endptr != '\0') {
                printf("ERROR: Token #%d (T_DLIT): invalid double '%s' in answers file\n",
                       step, exp_val);
                errors++;
            } else {
                double scale = dabs(expected_double) > 1.0 ? dabs(expected_double) : 1.0;
                if (dabs(token.val.double_val - expected_double) > DOUBLE_EPS * scale) {
                    printf("MISMATCH: Token #%d (T_DLIT, line %d, col %d): expected %.15g, got %.15g\n",
                           step, token.pos_y, token.pos_x, expected_double, token.val.double_val);
                    errors++;
                }
            }
        } else if (exp_type == T_STRLIT && has_exp_val) {
            char unescaped[LINE_BUF_SIZE];
            unescape_strlit(exp_val, unescaped, sizeof(unescaped));
            if (token.val.str_val == NULL || strcmp(token.val.str_val, unescaped) != 0) {
                printf("MISMATCH: Token #%d (T_STRLIT, line %d, col %d): expected ",
                       step, token.pos_y, token.pos_x);
                print_escaped(unescaped);
                printf(", got ");
                print_escaped(token.val.str_val);
                printf("\n");
                errors++;
            }
        } else if (has_exp_val) {
            if (token.token_string == NULL || strcmp(token.token_string, exp_val) != 0) {
                printf("MISMATCH: Token #%d (%s, line %d, col %d): expected token_string ",
                       step, exp_type_str, token.pos_y, token.pos_x);
                print_escaped(exp_val);
                printf(", got ");
                print_escaped(token.token_string);
                printf("\n");
                errors++;
            }
        } else if (exp_type == T_ID) {
            if (token.token_string == NULL || token.token_string[0] == '\0') {
                printf("MISMATCH: Token #%d (T_ID, line %d, col %d): token_string is NULL or empty\n",
                       step, token.pos_y, token.pos_x);
                errors++;
            }
        }

        step++;
    }

    if (errors == 0) {
        printf("PASSED (%d tokens checked)\n", step);
    } else {
        printf("FAILED (%d errors in %d tokens)\n", errors, step);
    }

    return errors == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
    bool use_file_arg = false;
    char *input_path = NULL;
    char *answers_path = NULL;

    if (argc == 3) {
        input_path = argv[1];
        answers_path = argv[2];
    } else if (argc == 4 && strcmp(argv[1], "--file") == 0) {
        use_file_arg = true;
        input_path = argv[2];
        answers_path = argv[3];
    } else {
        fprintf(stderr, "Usage: %s [--file] <input.txt> <answers.txt>\n", argv[0]);
        return 2;
    }

    FILE *answers_fp = fopen(answers_path, "r");
    if (answers_fp == NULL) {
        fprintf(stderr, "Could not open answers file: %s\n", answers_path);
        return 2;
    }

    if (use_file_arg) {
        if (lexer_init(input_path) != 0) {
            fprintf(stderr, "lexer_init() failed for file: %s\n", input_path);
            fclose(answers_fp);
            return 2;
        }
    } else {
        if (freopen(input_path, "r", stdin) == NULL) {
            fprintf(stderr, "Could not open input file: %s\n", input_path);
            fclose(answers_fp);
            return 2;
        }
        if (lexer_init(NULL) != 0) {
            fprintf(stderr, "lexer_init(NULL) failed\n");
            fclose(answers_fp);
            return 2;
        }
    }

    int result = compare_answers(answers_fp);
    fclose(answers_fp);
    return result;
}
