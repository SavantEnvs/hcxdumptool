#!/usr/bin/env bash
#
# mayhem/build.sh — build hcxdumptool's fuzz targets, their standalone reproducers, the upstream
# tools and the functional selftests. Runs in the commit image as `mayhem` in /mayhem (= $SRC);
# re-runnable and offline (the only dependency, libpcap, comes from apt in the Dockerfile).
#
# hcxdumptool.c and hcxnmealog.c are single-file programs whose functions are all `static`, so each
# harness #includes the tool's .c (main renamed): the project code is compiled inside the harness TU
# with $SANITIZER_FLAGS $DEBUG_FLAGS, i.e. the fuzzed code is fully instrumented.
#
# Outputs (all under $SRC/mayhem/out/, gitignored by mayhem/.gitignore):
#   fuzz_<target>, fuzz_<target>-standalone       libFuzzer target + run-once reproducer
#   hcxdumptool, hcxnmealog                       upstream tools, upstream's normal flags
#   hcxdumptool_selftest, hcxnmealog_selftest     functional oracle used by mayhem/test.sh
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/mayhem/out"
mkdir -p "$OUT/obj"

# Upstream's Makefile defines (VERSION_TAG normally comes from `git describe`; use the release
# version the Makefile declares so the build does not depend on tags being present).
version="$(sed -n 's/^PRODUCTION_VERSION[[:space:]]*:=[[:space:]]*//p' Makefile)"
year="$(sed -n 's/^PRODUCTION_YEAR[[:space:]]*:=[[:space:]]*//p' Makefile)"
DEFS=(-DVERSION_TAG="\"${version}\"" -DVERSION_YEAR="\"${year}\"" -DHCXSTATUSOUT -DHCXWANTLIBPCAP)
STD=(-std=gnu99)

# 1+2) Fuzz targets: harness TU (includes the project source) instrumented with the sanitizers.
# shellcheck disable=SC2086
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.c" -o "$OUT/obj/lsan_off.o"
# shellcheck disable=SC2086
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/obj/standalone_main.o"
for t in hcxdumptool_packet hcxdumptool_rcascan hcxnmealog_nmea hcxnmealog_packet; do
  # libFuzzer binary: compiled and linked with $LIB_FUZZING_ENGINE so the project code carries the
  # SanitizerCoverage instrumentation the fuzzer needs.
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "${STD[@]}" "${DEFS[@]}" -I"$SRC" \
      "$SRC/mayhem/harnesses/fuzz_${t}.c" "$OUT/obj/lsan_off.o" -lpcap -o "$OUT/fuzz_${t}"
  # Standalone run-once reproducer: same TU, no libFuzzer.
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS "${STD[@]}" "${DEFS[@]}" -I"$SRC" \
      "$OUT/obj/standalone_main.o" "$SRC/mayhem/harnesses/fuzz_${t}.c" "$OUT/obj/lsan_off.o" -lpcap \
      -o "$OUT/fuzz_${t}-standalone"
done

# 3) Test build, the project's NORMAL flags (Makefile: -O3 -std=gnu99 ...): the upstream tools and
#    the selftests that drive the same frame/NMEA processing code.
for tool in hcxdumptool hcxnmealog; do
  # shellcheck disable=SC2086
  $CC -O3 "${STD[@]}" $COVERAGE_FLAGS -o "$OUT/$tool" "$SRC/$tool.c" "${DEFS[@]}" -lpcap
  # shellcheck disable=SC2086
  $CC -O2 "${STD[@]}" $COVERAGE_FLAGS "${DEFS[@]}" -I"$SRC" \
      -o "$OUT/${tool}_selftest" "$SRC/mayhem/selftest/${tool}_selftest.c" -lpcap
done
echo "build.sh: done"
