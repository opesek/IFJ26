#!/usr/bin/env bash
# AI-generated test scaffolding (ChatGPT, OpenAI).
# Prompt: "Napiš mi skript pro test_semantic.c. Sestav ho bez lexeru,
# parseru a generátoru, ale se skutečným AST, symtable, memory a error modulem.
# Spusť každý případ zvlášť s timeoutem, porovnej přesný exit kód a na konci
# vypiš počty OK a FAIL. Produkční kód neměň."
# Doplnění pomocí ChatGPT (OpenAI), 25. 11. 2026.
# Aktuální požadavek a upřesnění realizace jsou uvedeny v test_semantic.c.
# Navíc spusť nové regresní případy a matici všech základních typů a operátorů.
set -eu
cd "$(dirname "$0")/../.."
test_build_dir="$(mktemp -d)"
trap 'rm -rf "$test_build_dir"' EXIT

gcc -std=c11 -Wall -Wextra \
    -Isrc/common -Isrc/lexer -Isrc/parser -Isrc/semantic -Isrc/symtable \
    tests/semantic/test_semantic.c src/semantic/semantic.c \
    src/parser/ast.c src/symtable/symtable.c \
    src/common/memory.c src/common/error.c \
    -o "$test_build_dir/test_semantic"

passed=0
failed=0
check_case() {
    name="$1"
    expected="$2"
    shift 2
    actual=0
    timeout 5s "$test_build_dir/test_semantic" "$@" \
        > "$test_build_dir/out" 2> "$test_build_dir/err" || actual=$?
    if [ "$actual" -eq "$expected" ] && [ ! -s "$test_build_dir/out" ] &&
       { [ "$expected" -eq 0 ] || [ -s "$test_build_dir/err" ]; }; then
        passed=$((passed + 1))
    else
        failed=$((failed + 1))
        echo "FAIL $name: očekáván exit $expected, získán $actual"
        cat "$test_build_dir/err"
        if [ "$expected" -ne 0 ] && [ ! -s "$test_build_dir/err" ]; then
            echo 'Chybí diagnostika na stderr.'
        fi
        if [ -s "$test_build_dir/out" ]; then
            echo 'Neočekávaný stdout:'
            cat "$test_build_dir/out"
        fi
    fi
}

check_case types 0 types
check_case minus_string 6 minus_string
check_case happy_path 0
check_case undefined_var 3 undefined_var
check_case undefined_func 3 undefined_func
check_case duplicate_var 4 duplicate_var
check_case duplicate_func 4 duplicate_func
check_case immutable 7 immutable
check_case wrong_type 6 wrong_type
check_case wrong_args 5 wrong_args
check_case wrong_arg_type 5 wrong_arg_type
check_case wrong_return 6 wrong_return
check_case return_without_type 6 return_without_type
check_case recursive_without_type 6 recursive_without_type
check_case main_missing 3 main_missing
check_case main_duplicate 4 main_duplicate
check_case main_params 5 main_params
check_case main_type 6 main_type

check_case mixed_numeric 0 mixed_numeric
check_case string_concat 0 string_concat
check_case shadowing 0 shadowing
check_case out_of_scope 3 out_of_scope
check_case callee_scope 3 callee_scope
check_case parameter_immutable 7 parameter_immutable
check_case argument_conversion 0 argument_conversion
check_case return_conversion 0 return_conversion
check_case recursive_explicit 0 recursive_explicit
check_case wrong_condition 6 wrong_condition
check_case main_inferred_unit 0 main_inferred_unit
check_case narrowing 6 narrowing

check_case parameters_order 0 parameters_order
check_case parameters_swapped 5 parameters_swapped
check_case mutual_explicit 0 mutual_explicit
check_case mutual_missing_first 6 mutual_missing_first
check_case mutual_missing_second 6 mutual_missing_second
check_case branches_return 0 branches_return
check_case branches_wrong_return 6 branches_wrong_return
check_case branches_missing_result 6 branches_missing_result
check_case unreachable_undefined 3 unreachable_undefined
check_case builtins 0 builtins
check_case builtin_readLine_count 5 builtin_readLine_count
check_case builtin_readInt_count 5 builtin_readInt_count
check_case builtin_readDouble_count 5 builtin_readDouble_count
check_case builtin_toStr_count 5 builtin_toStr_count
check_case builtin_toInt_count 5 builtin_toInt_count
check_case builtin_strLength_count 5 builtin_strLength_count
check_case builtin_subStr_count 5 builtin_subStr_count
check_case builtin_ord_count 5 builtin_ord_count
check_case builtin_chr_count 5 builtin_chr_count
check_case builtin_toInt_type 5 builtin_toInt_type
check_case builtin_chr_type 5 builtin_chr_type
check_case builtin_subStr_value_type 5 builtin_subStr_value_type
check_case builtin_subStr_end_type 5 builtin_subStr_end_type
check_case builtin_ord_value_type 5 builtin_ord_value_type
check_case builtin_ord_index_type 5 builtin_ord_index_type


# Hranice povinného základu podle specifikace, bez nepovinných rozšíření.
check_case boolean_standalone 6 boolean_standalone
check_case boolean_in_if_body 6 boolean_in_if_body
check_case boolean_in_while_body 6 boolean_in_while_body
check_case boolean_nested_eq 6 boolean_nested_eq
check_case boolean_nested_neq 6 boolean_nested_neq
check_case boolean_initializer 6 boolean_initializer
check_case boolean_assignment 6 boolean_assignment
check_case boolean_print 5 boolean_print
check_case boolean_tostr 5 boolean_tostr
check_case boolean_return 6 boolean_return
check_case boolean_inferred_return 6 boolean_inferred_return
check_case boolean_conditions_valid 0 boolean_conditions_valid
check_case unary_int 0 unary_int
check_case unary_double 0 unary_double
check_case unary_unit 6 unary_unit
check_case unary_bool 6 unary_bool
check_case unary_undefined 3 unary_undefined
check_case integer_division_type 0 integer_division_type
check_case division_by_zero_static 0 division_by_zero_static
check_case unit_variable_parameter 0 unit_variable_parameter
check_case unit_assign_number 6 unit_assign_number
check_case number_assign_unit 6 number_assign_unit
check_case unit_bare_return 0 unit_bare_return
check_case int_bare_return 6 int_bare_return
check_case inferred_bare_return 6 inferred_bare_return
check_case unit_discards_value 0 unit_discards_value
check_case unit_discards_return 0 unit_discards_return
check_case unit_discards_undefined 3 unit_discards_undefined
check_case infer_int 0 infer_int
check_case infer_double 0 infer_double
check_case infer_string 0 infer_string
check_case infer_unit 0 infer_unit
check_case implicit_return_conversion 0 implicit_return_conversion
check_case infer_declaration_unit 0 infer_declaration_unit
check_case infer_assignment_unit 0 infer_assignment_unit
check_case infer_while_unit 0 infer_while_unit
check_case while_not_result 6 while_not_result
check_case while_wrong_number 6 while_wrong_number
check_case while_wrong_string 6 while_wrong_string
check_case while_wrong_unit 6 while_wrong_unit
check_case while_return 0 while_return
check_case while_return_wrong 6 while_return_wrong
check_case while_return_needs_type 6 while_return_needs_type
check_case nested_final_if_unit 0 nested_final_if_unit
check_case nested_final_if_wrong 6 nested_final_if_wrong
check_case unit_final_if_values 0 unit_final_if_values
check_case early_return_with_fallback 0 early_return_with_fallback
check_case early_return_wrong_fallback 6 early_return_wrong_fallback
check_case unreachable_wrong_return 6 unreachable_wrong_return
check_case unreachable_redefinition 4 unreachable_redefinition
check_case use_before_declaration 3 use_before_declaration
check_case self_initializer 3 self_initializer
check_case sibling_scope 3 sibling_scope
check_case separate_branch_names 0 separate_branch_names
check_case loop_scope 3 loop_scope
check_case loop_assignment_outer 0 loop_assignment_outer
check_case parameter_duplicate 4 parameter_duplicate
check_case parameter_redefinition 4 parameter_redefinition
check_case parameter_shadowing 0 parameter_shadowing
check_case user_too_few 5 user_too_few
check_case user_too_many 5 user_too_many
check_case argument_narrowing 5 argument_narrowing
check_case forward_inference_chain 0 forward_inference_chain
check_case recursion_three_missing 6 recursion_three_missing
check_case recursion_three_explicit 0 recursion_three_explicit
check_case main_inferred_nonunit 6 main_inferred_nonunit
check_case main_custom_name 0 main_custom_name
check_case builtin_toInt_widening 0 builtin_toInt_widening
check_case builtin_subStr_start_type 5 builtin_subStr_start_type
check_case builtin_bounds_runtime 0 builtin_bounds_runtime
check_case builtin_any_values 0 builtin_any_values
check_case case_sensitive_variable 3 case_sensitive_variable
check_case case_sensitive_function 3 case_sensitive_function

# 10 operátorů x 4 typy levého x 4 typy pravého operandu = 160 procesů.
# Typy: 0 Int, 1 Double, 2 String, 3 Unit.
# Operátory: 0 +, 1 -, 2 *, 3 /, 4 <, 5 <=, 6 >, 7 >=, 8 ==, 9 !=.
for op in 0 1 2 3 4 5 6 7 8 9; do
    for left in 0 1 2 3; do
        for right in 0 1 2 3; do
            expected=6
            if [ "$left" -le 1 ] && [ "$right" -le 1 ]; then
                expected=0
            elif [ "$left" -eq 2 ] && [ "$right" -eq 2 ]; then
                case "$op" in 0|4|5|6|7|8|9) expected=0 ;; esac
            elif [ "$left" -eq 3 ] && [ "$right" -eq 3 ]; then
                case "$op" in 8|9) expected=0 ;; esac
            fi
            check_case "operator_${op}_${left}_${right}" "$expected" operator "$op" "$left" "$right"
        done
    done
done

echo "Celkem: $((passed + failed)) | OK: $passed | FAIL: $failed"
[ "$failed" -eq 0 ]
