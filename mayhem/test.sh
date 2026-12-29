#!/usr/bin/env bash
#
# mayhem/test.sh — RUNS upstream's CuTest unit tests (tests/serialization.c, tests/string_tests.c),
# built by mayhem/build.sh with the normal flags. They assert known-answer values (float / uint64
# round trips through nbnet's bit streams, NBN string replacement). exit 0 = pass.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

passed=0; failed=0
# expected number of tests per runner: a runner that prints nothing (a no-op program) counts as failed
declare -A expect=( [serialization_tests]=2 [string_tests]=1 )
for t in serialization_tests string_tests; do
  bin="/mayhem/build/tests/$t"
  if [ ! -x "$bin" ]; then echo "missing test runner $bin (build.sh bug)" >&2; failed=$((failed + 1)); continue; fi
  out="$("$bin" 2>&1)"; rc=$?
  echo "$out"
  want="${expect[$t]}"
  if [ "$rc" -eq 0 ] && grep -qE "^OK \(${want} tests?\)$" <<<"$out"; then
    passed=$((passed + want))
  else
    failed=$((failed + 1))
  fi
done
emit_ctrf cutest "$passed" "$failed" 0
