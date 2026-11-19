#!/usr/bin/env bash
set -u

RUNNER="${1:-../../debug/lexer/lexer}"
DIR="$(cd "$(dirname "$0")" && pwd)"
PASS=0
FAIL=0

for n in 1 2 3 4 5 6 7 8 9 10 11 12; do
  echo -n "Test ${n}: "
  if "$RUNNER" "$DIR/input${n}.txt" "$DIR/answers${n}.txt"; then
    PASS=$((PASS + 1))
  else
    FAIL=$((FAIL + 1))
  fi
done

echo "----------------------------------------"
echo "Passed: $PASS | Failed: $FAIL"
exit "$FAIL"
