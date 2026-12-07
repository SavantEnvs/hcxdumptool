#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# hcxdumptool has no upstream test suite. The oracle is a known-answer suite over the tools' own
# frame / NMEA processing: mayhem/selftest/*_selftest (built by build.sh with upstream's normal
# flags) feed fixed radiotap+802.11 frames and NMEA sentences through process_packet(),
# process_packet_rcascan(), process_nmea0183() and hcxnmealog's process_packet(), and print the
# state the tools built (AP/client lists, parsed ESSID/channel/AKM/ciphers, GPS fix, counters) plus
# the exact bytes written to the pcapng dump, the transmitted reply frames and the NMEA/TSV tracks.
# Each case is diffed against golden output in mayhem/selftest/expected/. The upstream binaries'
# `-v` banners are checked too.
OUT="$SRC/mayhem/out"
EXP="$SRC/mayhem/selftest/expected"
for b in hcxdumptool hcxnmealog hcxdumptool_selftest hcxnmealog_selftest; do
  [ -x "$OUT/$b" ] || { echo "missing $OUT/$b — run mayhem/build.sh first" >&2; emit_ctrf selftest 0 1; exit 1; }
done

passed=0 failed=0
check() {  # check <name> <command...>: diff the command's stdout with $EXP/<name>.txt
  local name="$1"; shift
  local got
  got="$("$@" 2>&1)"
  if [ -f "$EXP/$name.txt" ] && diff -u "$EXP/$name.txt" <(printf '%s\n' "$got") >/dev/null; then
    echo "PASS $name"; passed=$((passed + 1))
  else
    echo "FAIL $name"; diff -u "$EXP/$name.txt" <(printf '%s\n' "$got") | head -40
    failed=$((failed + 1))
  fi
}

T="$SRC/mayhem"
for s in beacon proberesponse proberequest_directed proberequest_undirected auth_assoc eapol_m1_m2 action_null sequence; do
  check "packet_$s" "$OUT/hcxdumptool_selftest" packet "$T/hcxdumptool_packet/testsuite/$s"
done
for s in beacon proberesponse mixed; do
  check "rcascan_$s" "$OUT/hcxdumptool_selftest" rcascan "$T/hcxdumptool_rcascan/testsuite/$s"
done
for s in all gga rmc; do
  check "nmea_$s" "$OUT/hcxnmealog_selftest" nmea "$T/hcxnmealog_nmea/testsuite/$s"
done
for s in proberesponse beacon_bc; do
  check "nmealog_packet_$s" "$OUT/hcxnmealog_selftest" packet "$T/hcxnmealog_packet/testsuite/$s"
done
check version_hcxdumptool bash -c "'$OUT/hcxdumptool' -v | head -n 1"
check version_hcxnmealog bash -c "'$OUT/hcxnmealog' -v | head -n 1"

emit_ctrf selftest "$passed" "$failed"
