/**
 * 
 * File: lexer.c
 * Author: Adam Frýdek
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include "lexer.h"
#include "token.h"
#include "memory.h"
#include "ifj_error.h"
#include "dynstring.h"

#define MAX_INDENT_DEPTH 512

#define NO_COMMENT 0
#define ONE_LINE_COMMENT 1
#define MULTI_LINE_COMMENT 2
