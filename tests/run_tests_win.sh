#!/bin/bash
# DataReel 7 test script for Windows (Git Bash), for a build made with
# Visual Studio (CMake). Runs the same checks as run_tests.sh against the
# built programs. Windows has no python3 by default, so the SMTP, POP3
# and FTPS checks need tests/mock_servers.py running elsewhere and its
# ports (MOCK_PORT+0 to +7) reachable on this machine's localhost, for
# example through "ssh -R" tunnels from a Linux machine. Leave MOCK_PORT
# unset to skip them. The certificates come from CERT_DIR (ca.pem,
# server.pem, server.key with localhost, 127.0.0.1 and ::1 in the SAN),
# made with openssl the way run_tests.sh makes them.
# 11/01/2026: CERT_DIR also needs the gxStream client certificates
# (mutual TLS), made the way run_tests.sh makes them: client_ca.pem
# (the client CA), client_ok.pem/client_ok.key (CN stream-client-ok,
# issued by the client CA, in the server's allow list) and
# client_bad.pem/client_bad.key (CN stream-client-bad, issued by the
# same CA, not in the allow list). The keys are unencrypted PEM; the
# Schannel build imports them into the current user's key store while
# the programs run. openssl must be on the PATH (Git Bash has it) to
# compute the allowed fingerprint.
#
# usage: tests/run_tests_win.sh BUILD_DIR CONFIG CERT_DIR [MOCK_PORT]
#   CONFIG is Release or Debug (the Visual Studio output folder)
BUILD=${1:?usage: run_tests_win.sh BUILD_DIR CONFIG CERT_DIR [MOCK_PORT]}
CFG=${2:?CONFIG}
# 11/14/2026: the source tree, found before the script changes folder
SRC=$(cd "$(dirname "$0")/.." && pwd)
CERTS=${3:?CERT_DIR}
MOCK=${4:-}
E="$BUILD/examples/$CFG"; [ -d "$E" ] || E="$BUILD/examples"
T="$BUILD/tests/$CFG"; [ -d "$T" ] || T="$BUILD/tests"
# 11/01/2026: A DLL build (BUILD_SHARED_LIBS=ON) puts datareel.dll in
# BUILD/CONFIG; put it on the PATH so the programs can load it
export PATH="$BUILD/$CFG:$BUILD:$PATH"
WORK=$(mktemp -d)
PORT=${DR_TEST_PORT:-$((20000 + RANDOM % 9000))}   # 11/17/2026: DR_TEST_PORT picks the base
PASS=0; FAIL=0; PIDS=()
cleanup() {
  for p in "${PIDS[@]}"; do kill "$p" 2>/dev/null; done
  wait 2>/dev/null
  if [ $FAIL -eq 0 ]; then rm -rf "$WORK"; else echo "Test files kept in $WORK"; fi
}
trap cleanup EXIT
check() { # check "name" command...
  local name=$1; shift
  if "$@" > "$WORK/$name.log" 2>&1; then
    echo "PASS $name"; PASS=$((PASS+1))
  else
    echo "FAIL $name (see $WORK/$name.log)"; FAIL=$((FAIL+1))
  fi
}
wait_port() { sleep 2; }
cp "$CERTS"/ca.pem "$CERTS"/server.pem "$CERTS"/server.key "$WORK"/
# 11/01/2026: Client certificates for the gxStream checks
cp "$CERTS"/client_ca.pem "$CERTS"/client_ok.pem "$CERTS"/client_ok.key \
   "$CERTS"/client_bad.pem "$CERTS"/client_bad.key "$WORK"/ || {
  echo "CERT_DIR needs client_ca.pem, client_ok.pem/.key and client_bad.pem/.key"
  FAIL=1; exit 1; }
CLIENT_FP=$(openssl x509 -in "$WORK/client_ok.pem" -noout -fingerprint -sha256 | sed 's/.*=//')
cd "$WORK"

# Database examples, each in its own folder
for p in db_simple db_database db_btree db_btree_cached db_btree_node \
	 db_database_cache db_defrag db_pod db_infohog \
	 config_file logfile thread_pool; do
  mkdir -p "$WORK/run_$p" && cd "$WORK/run_$p" && check $p sh -c "'$E/$p' < /dev/null"
done
cd "$WORK/run_db_infohog" && check db_infohog_reopen sh -c "'$E/db_infohog' < /dev/null"
mkdir -p "$WORK/run_ai_db" && cd "$WORK/run_ai_db" &&
  "$E/ai_record_store" > /dev/null 2>&1 && "$E/ai_indexed_records" > /dev/null 2>&1
check ai_record_store "$E/ai_record_store"
check ai_indexed_records sh -c "'$E/ai_indexed_records' | tr -d '\r\n' | grep -q 'Found Acme Tools'"
mkdir -p "$WORK/run_damaged" && cd "$WORK/run_damaged" && check damaged_files "$T/damaged_files" 300 7
mkdir -p "$WORK/run_journal" && cd "$WORK/run_journal" && check journal_test "$T/journal_test" 20 7
# 11/16/2026 (7.4): the engine signature and the layout detection (the old Windows file of this build's engine)
LW="$SRC/tests/data/old_layout/win64"; grep -q "DATAREEL_64BIT_DATABASE:BOOL=ON" "$BUILD/CMakeCache.txt" 2>/dev/null || LW="$SRC/tests/data/old_layout/win32"
mkdir -p "$WORK/run_layout" && cd "$WORK/run_layout" && check layout_detect "$T/layout_detect_test" . "$LW"
# 11/14/2026 (7.4): the vector index tests (the crash rounds are POSIX only and left out of the Windows build)
U="$BUILD/utils/$CFG"; [ -d "$U" ] || U="$BUILD/utils"
mkdir -p "$WORK/run_vix" && cd "$WORK/run_vix" && check vix_test "$U/vix_test"
# 11/14/2026 (7.4): the Windows replication example: a folder copy with robocopy, digests, the index rebuild
# 11/15/2026 (7.4): the portable vector examples
for p in vector_basics vector_records vector_days; do
  mkdir -p "$WORK/run_$p" && cd "$WORK/run_$p" && check $p "$E/$p" "$WORK/run_$p/w"
done
mkdir -p "$WORK/run_replication_copy" && cd "$WORK/run_replication_copy" &&
  check replication_copy cmd //c "$(cygpath -w "$SRC/examples/oodb/replication_copy_walkthrough.cmd")" \
    "$(cygpath -w "$E")" "$(cygpath -w "$U")" "$(cygpath -w "$WORK/run_replication_copy/w")"
# 11/17/2026 (7.4, from 6.4.1): sockets are not inherited by programs this one runs
mkdir -p "$WORK/run_cloexec" && cd "$WORK/run_cloexec" && check socket_cloexec_test "$T/socket_cloexec_test" $((PORT + 60))
for t in stream_security_test proto_security_test support_security_test object_service_test mux_channel_test; do   # 11/18/2026: object_service_test; 12/30/2026: mux_channel_test
  mkdir -p "$WORK/run_$t" && cd "$WORK/run_$t" && check $t "$T/$t"
done
# 11/17/2026 (7.4): PEM keys with Schannel where no user is signed in (this runs over SSH; the service run is
# tests/tls_key_service.cmd), two servers with one certificate
mkdir -p "$WORK/run_tls_key" && cd "$WORK/run_tls_key" &&
  sh "$SRC/utils/objrepl/objrepl_certs.sh" pki --copy-host 127.0.0.1 --apply > /dev/null &&
  check tls_key_test "$T/tls_key_test" pki $((PORT + 50))
cd "$WORK"

# TLS echo server and client, IPv4 and IPv6, certificate checks
"$E/tls_echo_server" $PORT server.pem server.key > echo_server.log 2>&1 &
PIDS+=($!); wait_port
check tls_echo sh -c "printf 'hello\n' | '$E/tls_echo_client' localhost $PORT --ca ca.pem | tr -d '\r' | grep -qx hello"
check tls_echo_ipv6 sh -c "printf 'six\n' | '$E/tls_echo_client' ::1 $PORT --ca ca.pem | tr -d '\r' | grep -qx six"
check tls_echo_ipv4 sh -c "printf 'four\n' | '$E/tls_echo_client' 127.0.0.1 $PORT --ca ca.pem | tr -d '\r' | grep -qx four"
check tls_untrusted_refused sh -c "! printf 'x\n' | '$E/tls_echo_client' localhost $PORT"
check tls_wrong_host_refused sh -c "! printf 'x\n' | '$E/tls_echo_client' $(hostname) $PORT --ca ca.pem"
printf 'shutdown\n' | "$E/tls_echo_client" localhost $PORT --ca ca.pem > /dev/null 2>&1

P5=$((PORT+3))
"$E/ai_tls_server" $P5 server.pem server.key > ai_tls_server.log 2>&1 &
PIDS+=($!); wait_port
check ai_tls_client sh -c "'$E/ai_tls_client' localhost $P5 ca.pem | grep -q 'got \"HELLO\"'"
printf 'stop\n' | "$E/tls_echo_client" localhost $P5 --ca ca.pem > /dev/null 2>&1

P2=$((PORT+1)); mkdir -p www/sub
echo "<h1>DataReel 7</h1>" > www/index.html
head -c 200000 /dev/urandom > www/sub/data.bin
"$E/https_server" $P2 server.pem server.key www > https_server.log 2>&1 &
PIDS+=($!); wait_port
check https_get sh -c "'$E/https_get' https://localhost:$P2/ --ca ca.pem | grep -q 'DataReel 7'"
check https_download sh -c "'$E/https_get' https://localhost:$P2/sub/data.bin data.out --ca ca.pem && cmp data.out www/sub/data.bin"
check https_traversal_refused sh -c "'$E/https_get' 'https://localhost:$P2/%2e%2e/%2e%2e/windows/win.ini' --ca ca.pem | head -1 | grep -q 403"
check http_refused sh -c "! '$E/https_get' http://localhost:$P2/"
check ai_https_fetch sh -c "'$E/ai_https_fetch' https://localhost:$P2/ ca.pem | grep -q 'POST -> 405'"

# gxStream with client certificates (11/01/2026)
P3=$((PORT+2))
"$E/stream_server" $P3 server.pem server.key blocks.gxd --allow-remote-shutdown \
  --client-ca client_ca.pem --allow-fingerprint "$CLIENT_FP" > stream_server.log 2>&1 &
PIDS+=($!); wait_port
check stream_blocks "$E/stream_client" localhost $P3 --ca ca.pem --cert client_ok.pem --key client_ok.key
check stream_client_identity_logged sh -c "tr -d '\r' < stream_server.log | grep -q 'authenticated: CN=stream-client-ok SHA-256=$CLIENT_FP'"
check stream_no_client_cert_refused sh -c "! '$E/stream_client' localhost $P3 --ca ca.pem"
check stream_wrong_client_cert_refused sh -c "! '$E/stream_client' localhost $P3 --ca ca.pem --cert client_bad.pem --key client_bad.key"
check stream_blocks_ipv6 "$E/stream_client" ::1 $P3 --ca ca.pem --cert client_ok.pem --key client_ok.key --stop
P6=$((PORT+4))
check stream_server_refuses_without_auth_config sh -c "timeout 10 '$E/stream_server' $P6 server.pem server.key noauth.gxd > noauth.out 2>&1; rc=\$?; cat noauth.out; [ \$rc -ne 0 ] && [ \$rc -ne 124 ] && grep -q 'requires client certificates' noauth.out"
"$E/stream_server" $P6 server.pem server.key open.gxd --allow-remote-shutdown --open > stream_open_server.log 2>&1 &
PIDS+=($!); wait_port
check stream_open_server "$E/stream_client" localhost $P6 --ca ca.pem --stop

if [ -n "$MOCK" ]; then
  P4=$MOCK
  echo "Test body line" > body.txt
  check smtp_implicit_tls sh -c "'$E/smtp_send' localhost $P4 test secret a@example.com b@example.com Hello --ca ca.pem < body.txt"
  check smtp_starttls sh -c "'$E/smtp_send' localhost $((P4+1)) test secret a@example.com b@example.com Hi --starttls --ca ca.pem < body.txt"
  check ai_send_mail "$E/ai_send_mail" localhost $((P4+1)) test secret a@example.com b@example.com ca.pem
  check smtp_no_starttls_refused sh -c "! '$E/smtp_send' localhost $((P4+6)) test secret a@example.com b@example.com Hi --starttls --ca ca.pem < body.txt"
  check pop3_implicit_tls sh -c "'$E/pop3_list' localhost $((P4+2)) test secret -r 1 --ca ca.pem | grep -q '^.dot line'"
  check pop3_stls sh -c "'$E/pop3_list' localhost $((P4+3)) test secret --starttls --ca ca.pem | grep -q '2 messages'"
  head -c 150000 /dev/urandom > upload.bin
  check ftps_put sh -c "'$E/ftps_client' localhost $((P4+5)) test secret put upload.bin up.bin --ca ca.pem"
  check ftps_list sh -c "'$E/ftps_client' localhost $((P4+5)) test secret list --ca ca.pem | grep -q up.bin"
  check ftps_get sh -c "'$E/ftps_client' localhost $((P4+4)) test secret get up.bin down.bin --implicit --ca ca.pem && cmp down.bin upload.bin"
else
  echo "SKIP SMTP, POP3 and FTPS checks (no MOCK_PORT)"
fi

# 11/17/2026 (7.4): the object server on Windows: the multiplex tests (both_ways_large_tls: both sides send large
# messages at once over Schannel), an object stored and read back, a wrong client refused, the --stop-file stop
mkdir -p "$WORK/run_gxdbmux" && cd "$WORK/run_gxdbmux" &&
  sh "$SRC/utils/objrepl/objrepl_certs.sh" pki --copy-host 127.0.0.1 --apply > /dev/null &&
  check gxdbmux_test env GXDBMUX_PKI="$(cygpath -w "$WORK/run_gxdbmux/pki")" "$U/gxdbmux_test"
PO=$((PORT + 40))
cd "$WORK/run_gxdbmux"
"$U/object_server" $PO pki/copy.pem pki/copy.key pki/ca.pem objrepl-primary notes notes.gxd --stop-file stop.now \
  > object_server.log 2>&1 &
OSPID=$!; PIDS+=($OSPID); wait_port
check object_client_roundtrip sh -c "'$U/object_client' 127.0.0.1 $PO 127.0.0.1 pki/primary.pem pki/primary.key pki/ca.pem notes 'hello objects' | tr -d '\r' | grep -qx 'read back: hello objects'"
check object_client_wrong_cert_refused sh -c "! '$U/object_client' 127.0.0.1 $PO 127.0.0.1 pki/copy.pem pki/copy.key pki/ca.pem notes x"
touch stop.now
check object_server_stop_file sh -c "for i in \$(seq 50); do kill -0 $OSPID 2>/dev/null || break; sleep 0.2; done; ! kill -0 $OSPID 2>/dev/null && tr -d '\r' < object_server.log | grep -q '^stopped'"
cd "$WORK"
echo "$PASS passed, $FAIL failed"
[ $FAIL -eq 0 ]
