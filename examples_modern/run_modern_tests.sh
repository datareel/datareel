#!/bin/bash
# ---------------------------------------------------------------
# run_modern_tests.sh: build and run the C++ transition guide examples
# (examples_modern) on Linux. 11/30/2026.
#
#   ./run_modern_tests.sh [DATAREEL7_SOURCE_DIR]
#
# 1. Builds every example with each C++ standard from the one its
#    header names up to C++20: C++11 and C++14 with $CXX directly
#    (standard library only examples), C++17 and C++20 with CMake (all
#    examples, with the DataReel 6.4.3 library built at that standard).
# 2. Runs every C++20 program in a scratch folder with a time limit and
#    reports PASS or FAIL for each.
# With a DataReel 7.4 or later source tree the vector and replication
# examples are built too (DATAREEL7_FEATURES_DIR); the replication
# self test needs the openssl program for its throwaway certificates.
# Nothing outside the build folders and the scratch folder is changed.
# ---------------------------------------------------------------
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)
DR7=${1:-}
CXX=${CXX:-g++}
OUT=${MODERN_BUILD_DIR:-$TOP/build-modern}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 2)}
pass=0; fail=0; failed=()

result() { # result STATUS NAME
  if [ "$1" -eq 0 ]; then pass=$((pass+1)); echo "PASS $2"
  else fail=$((fail+1)); failed+=("$2"); echo "FAIL $2"; fi
}

min_std() { sed -n 's/^\/\/ C++ Standard: C++\([0-9]*\).*/\1/p' "$1" | head -1; }

echo "== Compile: C++11 and C++14 (standard library only examples)"
mkdir -p "$OUT/direct"
for std in 11 14; do
  while IFS= read -r src; do
    grep -q '^// Libraries: C++ standard library only' "$src" || continue
    m=$(min_std "$src"); [ "$m" -le "$std" ] || continue
    rel=${src#$HERE/}
    $CXX -std=c++$std -Wall -Wextra -pthread -o "$OUT/direct/a.out" "$src" > "$OUT/direct/log" 2>&1
    rc=$?
    grep -q 'warning:' "$OUT/direct/log" && rc=1
    [ $rc -ne 0 ] && cat "$OUT/direct/log"
    result $rc "compile C++$std $rel"
  done < <(find "$HERE" -name '*.cpp' | sort)
done

for std in 17 20; do
  echo "== Compile: C++$std (CMake, every example)"
  args=(-S "$HERE" -B "$OUT/cxx$std" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=$std)
  [ -n "$DR7" ] && args+=(-DDATAREEL7_FEATURES_DIR="$DR7" -DDATAREEL7_TOOLS=OFF)
  cmake "${args[@]}" > "$OUT/cmake$std.log" 2>&1 && \
    cmake --build "$OUT/cxx$std" -j "$JOBS" >> "$OUT/cmake$std.log" 2>&1
  rc=$?
  [ $rc -ne 0 ] && tail -30 "$OUT/cmake$std.log"
  grep 'skipped:' "$OUT/cmake$std.log"
  result $rc "compile C++$std (CMake: $(grep -c 'Linking CXX executable' "$OUT/cmake$std.log") programs)"
done

echo "== Run (C++20 programs)"
BIN=$OUT/cxx20
RUN=$OUT/run
rm -rf "$RUN"; mkdir -p "$RUN"; cd "$RUN" || exit 1
if [ -n "$DR7" ] && command -v openssl > /dev/null; then # Replication certificates
  mkdir -p certs; ( cd certs
    EC="-newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes"
    openssl req -x509 $EC -keyout ca.key -out ca.pem -days 2 -subj /CN=objrepl-ca 2>/dev/null
    for n in copy primary; do
      openssl req $EC -keyout $n.key -out $n.csr -subj /CN=objrepl-$n 2>/dev/null
      printf 'subjectAltName=DNS:objrepl-%s,DNS:localhost,IP:127.0.0.1\n' $n > $n.ext
      openssl x509 -req -in $n.csr -CA ca.pem -CAkey ca.key -CAcreateserial \
        -out $n.pem -days 2 -extfile $n.ext 2>/dev/null
    done; chmod 600 *.key )
fi
for prog in "$BIN"/*; do
  [ -f "$prog" ] && [ -x "$prog" ] || continue
  name=$(basename "$prog")
  args=()
  case $name in
    general_config_class) args=("$TOP/examples_general/config_class/gxconfig.ini") ;;
    database_replication_6x) [ -d certs ] || continue; args=(selftest certs) ;;
  esac
  timeout 120 "$prog" "${args[@]}" > "$name.log" 2>&1 < /dev/null
  rc=$?
  [ $rc -ne 0 ] && tail -15 "$name.log"
  result $rc "run $name"
done
if [ -x "$BIN/general_xml_parser" ]; then # Load the legacy example's XML file
  "$BIN/general_xml_parser" "$TOP/examples_general/xml_parser/testfile.xml" > xml_legacy.log 2>&1
  result $? "run general_xml_parser on examples_general/xml_parser/testfile.xml"
fi

echo
echo "$pass passed, $fail failed"
for f in "${failed[@]}"; do echo "  FAILED: $f"; done
[ $fail -eq 0 ]
