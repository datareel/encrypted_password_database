#!/bin/bash
# 12/27/2026: Tests for KMS blocks (drkms key server, block type 5) of v2
# databases: epdb_auth_tool --add-kms-user, --kms and --list-users,
# --remove-user=kms:<kek>, the kms: and drop-kms: rekey lines, the
# break-glass rules, client.conf, failover, pins, the context check,
# self-destruct and old releases.
#
# Usage: ./run_kms_tests.sh [old_build_dir ...]
#   old_build_dir  folders with an older epdb_auth_tool (2026.108, 2026.111):
#                  their rekey drops the KMS block, and the database still
#                  opens with the password
#   DRKMS_SRC=dir  the drkms git clone (default ~/git/drkms). Its HEAD is
#                  built once with make in ~/tmp/epdb_kms_drkms_<commit>.
#   DRKMS_BUILD=dir  use drkms-testhooks and drkmsctl from dir
#   EPDB_FIPS=1    run epdb_auth_tool and both drkms nodes in FIPS mode
#
# A local drkms pair (node-a primary, node-b a sealed copy) is started on
# 127.0.0.1 with a throwaway CA, certificates, shares and passphrases made
# under ~/tmp for this run; nothing outside is read. Both nodes are
# stopped at the end. Run after building epdb_auth_tool with make.

NEW_DIR=$(cd $(dirname $0) && pwd)
TOOL=${NEW_DIR}/epdb_auth_tool
TESTDB=${NEW_DIR}/epdb_test_db
testDIR=${HOME}/tmp/epdb_kms_testing_$(date +%Y_%m_%d_%H%M%S)
logFILE=${testDIR}/epdb_kms_testing.log
PW='Known-Pass#2026'
passed=0
failed=0

if [ ! -f ${TOOL} ]; then
    echo "ERROR: Missing ${TOOL}, run make first"
    exit 1
fi
if [ ! -f ${TESTDB} ] || [ ${NEW_DIR}/../epdb_test_db.cpp -nt ${TESTDB} ] || [ ${TOOL} -nt ${TESTDB} ]; then
    MAKEFILE=makefile
    RHEL_VERSION=$( (. /etc/os-release 2>/dev/null; echo ${VERSION_ID%%.*}) )
    if [ "${RHEL_VERSION}" = "8" ] || [ "${RHEL_VERSION}" = "9" ]; then MAKEFILE=makefile_rhel${RHEL_VERSION}; fi
    (cd ${NEW_DIR} && make -f ${MAKEFILE} PROJECT=epdb_test_db >/dev/null 2>&1)
    if [ ! -f ${TESTDB} ]; then
	echo "ERROR: Cannot build ${TESTDB}"
	exit 1
    fi
fi
mkdir -p ${testDIR}
chmod 700 ${testDIR}
cd ${testDIR}

pass() { echo "Passed: $1" | tee -a ${logFILE}; passed=$((passed+1)); }
fail() { echo "FAILED: $1" | tee -a ${logFILE}; failed=$((failed+1)); }
check() { if [ "$1" -eq 0 ]; then pass "$2"; else fail "$2"; fi; }
dbsum() { cat $1.ehd $1.ehx | sha256sum | cut -d' ' -f1; }
expect() { # wanted-exit description command...
    local want=$1 what=$2; shift 2
    "$@" >out.txt 2>err.txt
    local got=$?
    cat out.txt err.txt >> ${logFILE}
    if [ "${got}" = "${want}" ]; then pass "${what}"; else fail "${what} (exit ${got}, wanted ${want}: $(head -c 300 err.txt | tr '\n' ' '))"; fi
}

FIPS=0
FON=off
if ${TOOL} --version 2>&1 | grep -q "FIPS mode on"; then FIPS=1; FON=on; fi
echo "EPDB KMS block tests (FIPS mode ${FON}) in ${testDIR}" | tee -a ${logFILE}

# ---- drkms: build once, from a copy of the clone's HEAD ----
if [ "${DRKMS_BUILD}" = "" ]; then
    DRKMS_SRC=${DRKMS_SRC:-${HOME}/git/drkms}
    rev=$(git -C ${DRKMS_SRC} rev-parse --short HEAD 2>/dev/null)
    if [ "${rev}" = "" ]; then
	echo "ERROR: ${DRKMS_SRC} is not a drkms git clone, set DRKMS_SRC or DRKMS_BUILD"
	exit 1
    fi
    DSRC=${HOME}/tmp/epdb_kms_drkms_${rev}
    DRKMS_BUILD=${DSRC}/build
    if [ ! -x ${DRKMS_BUILD}/drkms-testhooks ] || [ ! -x ${DRKMS_BUILD}/drkmsctl ]; then
	echo "Building drkms ${rev} in ${DSRC}" | tee -a ${logFILE}
	rm -rf ${DSRC}; mkdir -p ${DSRC}
	git -C ${DRKMS_SRC} archive HEAD | tar -x -C ${DSRC}
	(cd ${DSRC} && make -j8 build/drkms-testhooks build/drkmsctl) > ${testDIR}/drkms_build.log 2>&1
	if [ ! -x ${DRKMS_BUILD}/drkms-testhooks ]; then
	    echo "ERROR: drkms build failed, see ${testDIR}/drkms_build.log"
	    exit 1
	fi
    fi
    MKCERTS=${DSRC}/tests/make_test_certs.sh
else
    MKCERTS=${DRKMS_SRC:-${HOME}/git/drkms}/tests/make_test_certs.sh
fi
CTL=${DRKMS_BUILD}/drkmsctl
NODE=${DRKMS_BUILD}/drkms-testhooks

# ---- A local drkms pair ----
C=${testDIR}/certs
sh ${MKCERTS} ${C} >/dev/null 2>&1
check $? "throwaway CA and certificates"
BASE=$((49200 + ($$ % 40) * 10))
PA=${BASE}; PB=$((BASE+1)); RB=$((BASE+2)); DEAD=$((BASE+3)); DEAD2=$((BASE+4))
FIPSOPT=""
[ ${FIPS} = 1 ] && FIPSOPT="--fips"
opt() { echo "--node=127.0.0.1:$2 --cert=${C}/$1.crt --key=${C}/$1.key --ca=${C}/ca.crt --timeout=15 ${FIPSOPT}"; }
change_id() { sed -n 's/^pending approval: change \([0-9a-f]\{32\}\).*/\1/p' out.txt; }
gated() { # proposer approver args...
    local who=$1 by=$2; shift 2
    ${CTL} $(opt ${who} ${PA}) "$@" >out.txt 2>err.txt || return 1
    local id=$(change_id)
    [ -n "${id}" ] || return 2
    ${CTL} $(opt ${by} ${PA}) approve ${id} >>${logFILE} 2>&1
}
wait_state() { # port state seconds
    local i
    for i in $(seq 1 $(( $3 * 5 ))); do
	if ${CTL} $(opt op1 $1) status 2>/dev/null | grep -q "^node .*: $2"; then return 0; fi
	sleep 0.2
    done
    return 1
}
for n in a b; do mkdir -p node-$n; chmod 700 node-$n; done
cat > node-a/drkms.conf <<EOT
node_name node-a
listen 127.0.0.1:${PA}
cert ${C}/node-a.crt
key ${C}/node-a.key
ca ${C}/ca.crt
state_dir ${testDIR}/node-a
audit_log ${testDIR}/node-a/audit.log
audit_syslog off
unseal shares
shares_k 2
shares_n 3
approve_k 2
repl_role primary
repl_copy 127.0.0.1:${RB}
fips ${FON}
EOT
cat > node-b/drkms.conf <<EOT
node_name node-b
listen 127.0.0.1:${PB}
cert ${C}/node-b.crt
key ${C}/node-b.key
ca ${C}/ca.crt
state_dir ${testDIR}/node-b
audit_log ${testDIR}/node-b/audit.log
audit_syslog off
repl_role copy
repl_listen 127.0.0.1:${RB}
repl_peer_cn node-a
peer 127.0.0.1:${PA}
peer_unseal_wait 600
fips ${FON}
EOT
printf 'kms-test-share-one\nkms-test-share-two\nkms-test-share-three\n' > init.pass
chmod 600 init.pass
${CTL} init -c node-a/drkms.conf --share-dir=${testDIR}/shares --passphrase-fd=3 \
    --operator=op1:${C}/op1.crt --operator=op2:${C}/op2.crt --operator=op3:${C}/op3.crt \
    --peer=node-a:${C}/node-a.crt:127.0.0.1 --peer=node-b:${C}/node-b.crt:127.0.0.2 \
    --node-mode=node-b:peer,shares 3<init.pass >>${logFILE} 2>&1
check $? "drkmsctl init"
${NODE} -c node-b/drkms.conf > node-b/node.log 2>&1 &
PIDB=$!
${NODE} -c node-a/drkms.conf > node-a/node.log 2>&1 &
PIDA=$!
stop_nodes() { kill -TERM ${PIDA} ${PIDB} 2>/dev/null; wait ${PIDA} ${PIDB} 2>/dev/null; }
trap stop_nodes EXIT
wait_state ${PA} sealed 30; check $? "node-a up (sealed)"
wait_state ${PB} sealed 60; check $? "node-b up (sealed copy)"
${CTL} $(opt op1 ${PA}) unseal --share=${testDIR}/shares/share-1.drks --passphrase-fd=3 3< <(sed -n 1p init.pass) >>${logFILE} 2>&1
${CTL} $(opt op2 ${PA}) unseal --share=${testDIR}/shares/share-3.drks --passphrase-fd=3 3< <(sed -n 3p init.pass) >out.txt 2>&1
grep -q "^unsealed" out.txt; check $? "node-a unsealed (node-b stays sealed, for the failover tests)"
${CTL} $(opt op1 ${PA}) kek create prod/app >>${logFILE} 2>&1; check $? "kek create prod/app"
printf 'kek prod/*\nop wrap\nop unwrap\ncontext epdb/2026103 db=\nsource 127.0.0.1\nrate 1000\n' > epdb.policy
gated op1 op2 policy set epdb --file=${testDIR}/epdb.policy; check $? "policy epdb (wrap and unwrap, context epdb/2026103 db=)"
printf 'kek prod/*\nop wrap\nop unwrap\ncontext fcrypt/2026102 file=\nsource 127.0.0.1\nrate 1000\n' > fcrypt.policy
gated op1 op3 policy set fcrypt --file=${testDIR}/fcrypt.policy; check $? "policy fcrypt (context fcrypt/2026102 file=)"
gated op1 op2 client add --cert-file=${C}/client1.crt --policy=epdb; check $? "client1 enrolled with policy epdb"
gated op1 op3 client add --cert-file=${C}/client2.crt --policy=fcrypt; check $? "client2 enrolled with policy fcrypt"
sleep 3 # Enrollments reach node-b by replication

mkconf() { # file client nodes [extra line]
    printf 'nodes %s\nca %s\ncert %s\nkey %s\ntimeout 5\nfips %s\n' "$3" ${C}/ca.crt ${C}/$2.crt ${C}/$2.key ${FON} > $1
    [ "$4" != "" ] && printf '%s\n' "$4" >> $1
}
mkconf client.conf client1 "127.0.0.1:${DEAD},127.0.0.1:${PB},127.0.0.1:${PA}"
mkconf client2.conf client2 "127.0.0.1:${PA}"
mkconf none.conf client1 "127.0.0.1:${DEAD},127.0.0.1:${DEAD2}"
mkconf sealed.conf client1 "127.0.0.1:${PB}"
FPA=$(openssl x509 -in ${C}/node-a.crt -noout -fingerprint -sha256 | cut -d= -f2)
FPB=$(openssl x509 -in ${C}/node-b.crt -noout -fingerprint -sha256 | cut -d= -f2)
mkconf pin-ok.conf client1 "127.0.0.1:${PA}" "pin 127.0.0.1:${PA} ${FPA}"
mkconf pin-bad.conf client1 "127.0.0.1:${PA}" "pin 127.0.0.1:${PA} ${FPB}"
cp ${C}/client1.key loose.key; chmod 644 loose.key
sed "s#^key .*#key ${testDIR}/loose.key#" client.conf > loose.conf
printf 'nodes 127.0.0.1:%s\nca %s\ncert %s\nkey %s\nbogus 1\n' ${PA} ${C}/ca.crt ${C}/client1.crt ${C}/client1.key > unknown.conf
mkconf fipson.conf client1 "127.0.0.1:${PA}"
sed -i 's/^fips .*/fips on/' fipson.conf

# Block list and graft helper for the static auth area (test only, reads
# only the databases made here). The area starts at 86 + 65536.
cat > blocks.py <<'PY'
import sys, struct
AREA, SIZE, HDR = 86 + 65536, 65536, 60
def blocks(f):
    d = open(f, 'rb').read()
    a = d[AREA:AREA + SIZE]
    pos, out = 0, []
    while pos + HDR <= SIZE:
        ver, cw, t, st, bl, cl, ul = struct.unpack_from('<7I', a, pos)
        if cw != 0xFEFE or ver not in (2023103, 2026103): break
        n = a[pos + HDR + cl + 32:pos + HDR + cl + 32 + ul]
        out.append((t, n, pos, HDR + cl + 32 + ul))
        pos += HDR + cl + 32 + ul
    return d, out, pos
if sys.argv[1] == 'list':
    import base64
    for t, n, p, l in blocks(sys.argv[2])[1]:
        print(t, base64.b64decode(n + b'=' * (-len(n) % 4)).decode(errors='replace'))
elif sys.argv[1] == 'graft':   # the KMS block of src appended to dst's blocks
    s, ss, _ = blocks(sys.argv[2])
    d, ds, end = blocks(sys.argv[3])
    t, n, p, l = [x for x in ss if x[0] == 5][0]
    blk = s[AREA + p:AREA + p + l]
    d = bytearray(d); d[AREA + end:AREA + end + l] = blk
    open(sys.argv[4], 'wb').write(d)
PY
types() { python3 -I blocks.py list $1.ehd | cut -d' ' -f1 | tr '\n' ' '; }
has_kms() { python3 -I blocks.py list $1.ehd | grep -q "^5 kms:$2\$"; }
dbid() { ${TOOL} --db-info --json ${A} $1.ehd 2>/dev/null | python3 -I -c "import json,sys; print(json.load(sys.stdin)['id'])"; }

openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out alice.pem >/dev/null 2>&1
openssl pkey -in alice.pem -pubout -out alice.pub >/dev/null 2>&1
chmod 600 alice.pem
printf '%s\n' "${PW}" > pw.txt; chmod 600 pw.txt
printf 'Wrong-Pass#2026\n' > bad.txt; chmod 600 bad.txt
A="--password-file=pw.txt --non-interactive"
newdb() { rm -f $1.ehd $1.ehx; ${TESTDB} create $1.ehd "${PW}" 5 >>${logFILE} 2>&1; ${TOOL} ${A} --db-list $1.ehd > $1.ref 2>>${logFILE}; }
kmsopens() { # db conf [kek]
    local k="--kms"; [ "$3" != "" ] && k="--kms=$3"
    ${TOOL} ${k} --kms-config=$2 --non-interactive --db-list $1.ehd 2>>${logFILE} | cmp -s - $1.ref
}
pwopens() { ${TOOL} ${A} --db-list $1.ehd 2>>${logFILE} | cmp -s - $1.ref; }
nobackups() { rm -f $1.*backup*.eh? $1-*backup*.eh? 2>/dev/null; }

# ---- client.conf ----
newdb c0
b=$(dbsum c0)
expect 1 "--add-kms-user: an unknown client.conf key is refused" ${TOOL} ${A} --kms-config=unknown.conf --add-kms-user=prod/app c0.ehd
expect 1 "--add-kms-user: a client key other users can read is refused" ${TOOL} ${A} --kms-config=loose.conf --add-kms-user=prod/app c0.ehd
grep -q "chmod 600" err.txt; check $? "and the error says chmod 600"
expect 1 "--add-kms-user: a missing client.conf is refused" ${TOOL} ${A} --kms-config=${testDIR}/nothing.conf --add-kms-user=prod/app c0.ehd
expect 1 "--add-kms-user: a bad KEK name is refused" ${TOOL} ${A} --kms-config=client.conf --add-kms-user=Prod/App c0.ehd
if [ ${FIPS} = 0 ]; then
    expect 1 "client.conf fips on needs epdb_auth_tool in FIPS mode" ${TOOL} ${A} --kms-config=fipson.conf --add-kms-user=prod/app c0.ehd
fi
expect 1 "--add-kms-user with --rsa-key is refused (password or key file only)" ${TOOL} --rsa-key=alice.pem --rsa-key-username=alice --non-interactive --kms-config=client.conf --add-kms-user=prod/app c0.ehd
expect 1 "--kms with --password-file is refused" ${TOOL} --kms --password-file=pw.txt --kms-config=client.conf --db-list c0.ehd
[ "$(dbsum c0)" = "${b}" ]; check $? "the database was not changed by the refused adds"

# ---- Add, list, open ----
newdb k1
expect 0 "--add-kms-user=prod/app (fails over: refused port, sealed node-b, then node-a)" ${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app k1.ehd
grep -q "status 4\|sealed" err.txt && grep -q "${DEAD}" err.txt; check $? "the failover notes name the dead port and the sealed node"
has_kms k1 prod/app; check $? "the database has block type 5 kms:prod/app"
expect 0 "--list-users (no credential, no server call)" ${TOOL} --list-users k1.ehd
grep -q "Username: kms:prod/app Access: KMS (KEK prod/app version 1, cluster [0-9a-f]\{32\})" out.txt
check $? "--list-users shows the KMS block, its KEK, version and cluster"
expect 0 "--list-users --json" ${TOOL} --list-users --json k1.ehd
python3 -I -c "
import json,sys; j=json.load(open('out.txt')); k=j['kms'][0]
sys.exit(0 if j['kms_slots']==1 and k['username']=='kms:prod/app' and k['kek']=='prod/app' and k['kek_version']==1 and len(k['cluster_id'])==32 and j['users']==['kms:prod/app (KMS)'] else 1)"
check $? "--list-users --json shows the KMS block"
expect 0 "--db-info shows the KMS block count" ${TOOL} ${A} --db-info k1.ehd
grep -q "KMS blocks: 1" out.txt; check $? "and says KMS blocks: 1"
kmsopens k1 client.conf; check $? "--kms opens the database through the key server (same records as the password)"
kmsopens k1 client.conf prod/app; check $? "--kms=prod/app"
expect 3 "--kms=prod/none: no such KMS block (exit 3)" ${TOOL} --kms=prod/none --kms-config=client.conf --non-interactive --db-list k1.ehd
pwopens k1; check $? "the password still opens the database"
# 12/27/2026: client.conf saved with a UTF-8 byte order mark (Notepad)
printf '\xef\xbb\xbf' > bom.conf; cat client.conf >> bom.conf
kmsopens k1 bom.conf; check $? "--kms with a client.conf that starts with a UTF-8 byte order mark"
if [ ${FIPS} = 0 ]; then
    # 12/27/2026: a local settings error is exit 1, not a refusal (2)
    expect 1 "--kms with client.conf fips on outside FIPS mode is a usage error (exit 1)" ${TOOL} --kms --kms-config=fipson.conf --non-interactive --db-list k1.ehd
fi
expect 1 "--add-kms-user twice is refused" ${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app k1.ehd
grep -q "already has the KMS block" err.txt; check $? "and says the block exists"
expect 3 "--kms on a database with no KMS block (exit 3)" ${TOOL} --kms --kms-config=client.conf --non-interactive --db-list c0.ehd
printf 'username=kms-user\n' > rec.txt; chmod 600 rec.txt
expect 0 "--kms can change records (add a record)" ${TOOL} --kms --kms-config=client.conf --non-interactive --add-record=ViaKMS --record-file=rec.txt k1.ehd
${TOOL} ${A} --get-field=ViaKMS:username k1.ehd > out.txt 2>>${logFILE}
[ "$(cat out.txt)" = "kms-user" ]; check $? "the password opens the record added through --kms"
${TOOL} ${A} --db-list k1.ehd > k1.ref 2>>${logFILE}

# ---- Refusals and failover ----
newdb k2
b=$(dbsum k2)
expect 2 "--add-kms-user with a wrong password (exit 2)" ${TOOL} --password-file=bad.txt --non-interactive --kms-config=client.conf --add-kms-user=prod/app k2.ehd
expect 2 "--add-kms-user: policy refusal (client2, context fcrypt/, status 3, exit 2)" ${TOOL} ${A} --kms-config=client2.conf --add-kms-user=prod/app k2.ehd
grep -q "status 3" err.txt; check $? "the refusal is status 3, no failover"
expect 2 "--add-kms-user: KEK not found (status 5, exit 2)" ${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/nothing k2.ehd
expect 8 "--add-kms-user: no node answers (exit 8)" ${TOOL} ${A} --kms-config=none.conf --add-kms-user=prod/app k2.ehd
expect 8 "--add-kms-user: only a sealed node (status 4, exit 8)" ${TOOL} ${A} --kms-config=sealed.conf --add-kms-user=prod/app k2.ehd
expect 8 "--add-kms-user: the node certificate does not match its pin (exit 8)" ${TOOL} ${A} --kms-config=pin-bad.conf --add-kms-user=prod/app k2.ehd
expect 0 "--add-kms-user --dry-run (the key server wraps, nothing written)" ${TOOL} ${A} --dry-run --kms-config=client.conf --add-kms-user=prod/app k2.ehd
[ "$(dbsum k2)" = "${b}" ]; check $? "the database was not changed by the refused adds and the dry run"
expect 0 "--add-kms-user with the right pin" ${TOOL} ${A} --kms-config=pin-ok.conf --add-kms-user=prod/app k2.ehd
expect 8 "--kms: no node answers (exit 8)" ${TOOL} --kms --kms-config=none.conf --non-interactive --db-list k2.ehd
[ ! -s out.txt ]; check $? "nothing written to stdout"
grep -q "password or key file instead" err.txt; check $? "and it names the password or key file as the way in"
expect 8 "--kms: only a sealed node (exit 8)" ${TOOL} --kms --kms-config=sealed.conf --non-interactive --db-list k2.ehd
expect 2 "--kms: policy refusal (exit 2)" ${TOOL} --kms --kms-config=client2.conf --non-interactive --db-list k2.ehd
kmsopens k2 pin-ok.conf; check $? "--kms with the right pin"

# ---- The context check: a KMS block copied into another database ----
newdb k3
python3 -I blocks.py graft k1.ehd k3.ehd k3g.ehd
cp k3.ehx k3g.ehx
has_kms k3g prod/app; check $? "test database with k1's KMS block grafted into k3"
expect 2 "--kms refuses a block copied from another database (exit 2)" ${TOOL} --kms --kms-config=client.conf --non-interactive --db-list k3g.ehd
grep -q "context mismatch" err.txt; check $? "refused by the context check, before any server call"
[ ! -s out.txt ]; check $? "nothing written to stdout"
python3 -I -c "
d=bytearray(open('k1.ehd','rb').read()); a=86+65536
i=d.index(b'DRKW', a, a+65536); d[i+40]^=1; open('k1d.ehd','wb').write(d)"
cp k1.ehx k1d.ehx
expect 2 "--kms refuses a damaged KMS block (exit 2)" ${TOOL} --kms --kms-config=client.conf --non-interactive --db-list k1d.ehd
grep -q "is damaged" err.txt; check $? "and says the block is damaged"

# ---- Self-destruct: a key server refusal is not a failed open ----
newdb s1
${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app s1.ehd >>${logFILE} 2>&1
${TOOL} ${A} --self-destruct=on --self-destruct-attempts=2 s1.ehd >>${logFILE} 2>&1
for i in 1 2 3; do
    ${TOOL} --kms --kms-config=client2.conf --non-interactive --db-list s1.ehd >>${logFILE} 2>&1
    ${TOOL} --kms --kms-config=none.conf --non-interactive --db-list s1.ehd >>${logFILE} 2>&1
done
${TOOL} ${A} --db-info --json s1.ehd > out.txt 2>>${logFILE}
python3 -I -c "import json,sys; j=json.load(open('out.txt')); sys.exit(0 if j['self_destruct'] and j['failed_opens']==0 and not j['destroyed'] else 1)"
check $? "six KMS refusals and no-node runs left the failed open count at 0"
kmsopens s1 client.conf; check $? "--kms still opens the database with self-destruct on"

# ---- Break glass: no database is left with KMS as its only way in ----
newdb g1
${TOOL} ${A} --add-rsa-key=alice.pub --add-username=alice g1.ehd >>${logFILE} 2>&1
${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app g1.ehd >>${logFILE} 2>&1
b=$(dbsum g1)
printf 'drop-password=yes\nrsa:alice=alice.pub\nkms:prod/app=yes\n' > ri_drop.txt; chmod 600 ri_drop.txt
expect 1 "--rekey refuses drop-password while a KMS block is kept" ${TOOL} ${A} --kms-config=client.conf --rekey --rekey-file=ri_drop.txt g1.ehd
grep -q "KMS slot needs a password\|KMS block needs" err.txt; check $? "and says the KMS block needs the password"
printf 'rsa:alice=alice.pub\n' > ri_missing.txt; chmod 600 ri_missing.txt
expect 1 "--rekey without a choice for the KMS block is refused" ${TOOL} ${A} --kms-config=client.conf --rekey --rekey-file=ri_missing.txt g1.ehd
grep -q "kms:prod/app=yes   (or drop-kms:prod/app=yes)" err.txt; check $? "the missing list names kms:prod/app=yes"
printf 'rsa:alice=alice.pub\nkms:prod/app=no\n' > ri_no.txt; chmod 600 ri_no.txt
expect 1 "--rekey: kms:<kek>=no is refused (yes or drop-kms)" ${TOOL} ${A} --kms-config=client.conf --rekey --rekey-file=ri_no.txt g1.ehd
printf 'rsa:alice=alice.pub\nkms:prod/app=yes\nkms:prod/other=yes\n' > ri_other.txt; chmod 600 ri_other.txt
expect 1 "--rekey: a kms: line for a block the database does not have is refused" ${TOOL} ${A} --kms-config=client.conf --rekey --rekey-file=ri_other.txt g1.ehd
[ "$(dbsum g1)" = "${b}" ]; check $? "the database was not changed by the refused rekeys"
expect 1 "--remove-user=alice: the KMS block does not count as a user (last user needs the password)" ${TOOL} --rsa-key=alice.pem --rsa-key-username=alice --non-interactive --remove-user=alice g1.ehd
grep -q "last RSA key or smart card user" err.txt; check $? "and says alice is the last user"

# ---- Rekey keeps the KMS block, bound to the new database ID ----
oldid=$(dbid g1)
printf 'rsa:alice=alice.pub\nkms:prod/app=yes\n' > ri_keep.txt; chmod 600 ri_keep.txt
expect 8 "--rekey with no KMS node answering (exit 8)" ${TOOL} ${A} --kms-config=none.conf --rekey --rekey-file=ri_keep.txt g1.ehd
[ "$(dbsum g1)" = "${b}" ]; check $? "the database was not changed"
expect 0 "--rekey --dry-run with kms:prod/app=yes" ${TOOL} ${A} --kms-config=client.conf --dry-run --rekey --rekey-file=ri_keep.txt g1.ehd
[ "$(dbsum g1)" = "${b}" ]; check $? "the dry run did not change the database"
expect 0 "--rekey with kms:prod/app=yes" ${TOOL} ${A} --kms-config=client.conf --rekey --rekey-file=ri_keep.txt g1.ehd
grep -q "kept KMS block kms:prod/app" err.txt out.txt; check $? "the rekey reports the kept KMS block"
grep -q "kept RSA key user alice" err.txt out.txt; check $? "the rekey reports the kept RSA key user (12/28/2026)"
newid=$(dbid g1)
[ "${oldid}" != "${newid}" ] && [ -n "${newid}" ]; check $? "the rekey gave the database a new ID"
kmsopens g1 client.conf; check $? "--kms opens the rekeyed database (blob bound to the new ID)"
pwopens g1; check $? "the password opens the rekeyed database"
${TOOL} --rsa-key=alice.pem --rsa-key-username=alice --non-interactive --db-list g1.ehd 2>>${logFILE} | cmp -s - g1.ref
check $? "the RSA user opens the rekeyed database"
bk=$(ls g1*rekey-backup*.ehd 2>/dev/null | head -1)
if [ -n "${bk}" ]; then
    ${TOOL} --kms --kms-config=client.conf --non-interactive --db-list ${bk} 2>>${logFILE} | cmp -s - g1.ref
    check $? "the backup copy still opens through its own (old) KMS block"
else
    fail "the rekey kept a backup copy"
fi
nobackups g1
printf 'rsa:alice=alice.pub\ndrop-kms:prod/app=yes\n' > ri_dropkms.txt; chmod 600 ri_dropkms.txt
expect 0 "--rekey with drop-kms:prod/app=yes (no client.conf needed)" ${TOOL} ${A} --kms-config=${testDIR}/nothing.conf --rekey --rekey-file=ri_dropkms.txt g1.ehd
! has_kms g1 prod/app; check $? "the KMS block was dropped"
nobackups g1

# ---- Remove ----
newdb r1
${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app r1.ehd >>${logFILE} 2>&1
expect 0 "--remove-user=kms:prod/app --dry-run" ${TOOL} ${A} --dry-run --remove-user=kms:prod/app r1.ehd
has_kms r1 prod/app; check $? "the dry run kept the KMS block"
expect 0 "--remove-user=kms:prod/app" ${TOOL} ${A} --remove-user=kms:prod/app r1.ehd
! has_kms r1 prod/app; check $? "the KMS block was removed"
expect 3 "--kms after the remove (exit 3)" ${TOOL} --kms --kms-config=client.conf --non-interactive --db-list r1.ehd
${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app r1.ehd >>${logFILE} 2>&1
expect 0 "--remove-user=prod/app --remove-user-type=kms" ${TOOL} ${A} --remove-user=prod/app --remove-user-type=kms r1.ehd
! has_kms r1 prod/app; check $? "the KMS block was removed"
expect 3 "--remove-user=kms:prod/app when there is none (exit 3)" ${TOOL} ${A} --remove-user=kms:prod/app r1.ehd
nobackups r1

# ---- Access log ----
newdb l1
${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app --access-log=${testDIR}/access.log l1.ehd >>${logFILE} 2>&1
${TOOL} --kms --kms-config=client.conf --non-interactive --access-log=${testDIR}/access.log --db-list l1.ehd >/dev/null 2>>${logFILE}
grep -q "add-user.*kms:prod/app\|kms:prod/app.*add-user" access.log; check $? "access log: add-user kms:prod/app"
grep -q "auth=kms" access.log; check $? "access log: open with auth=kms"
! grep -q "kms-test-share" access.log node-a/audit.log node-b/audit.log node-a/node.log; check $? "no share passphrase in the logs"

# ---- Old releases ----
for d in "$@"; do
    otool=${d}/epdb_auth_tool
    if [ ! -x ${otool} ]; then fail "old build ${d}: no epdb_auth_tool"; continue; fi
    ov=$(${otool} --version 2>&1 | grep -o '20[0-9][0-9]\.[0-9]*' | head -1)
    newdb o1
    ${TOOL} ${A} --kms-config=client.conf --add-kms-user=prod/app o1.ehd >>${logFILE} 2>&1
    ${TOOL} ${A} --add-rsa-key=alice.pub --add-username=alice o1.ehd >>${logFILE} 2>&1
    ${otool} ${A} --db-list o1.ehd 2>>${logFILE} | cmp -s - o1.ref
    check $? "${ov} opens a database with a KMS block with the password"
    ${otool} --rsa-key=alice.pem --rsa-key-username=alice --non-interactive --db-list o1.ehd 2>>${logFILE} | cmp -s - o1.ref
    check $? "${ov} opens it as the RSA user"
    ${otool} --list-users o1.ehd > out.txt 2>>${logFILE}
    grep -q "kms:prod/app" out.txt; check $? "${ov} --list-users lists the KMS block (as $(grep 'kms:prod/app' out.txt | sed 's/.*Access: //'))"
    ${otool} ${A} --add-rsa-key=alice.pub --add-username=bob o1.ehd >>${logFILE} 2>&1
    has_kms o1 prod/app; check $? "${ov} --add-rsa-key keeps the KMS block"
    ${otool} ${A} --remove-user=bob o1.ehd >>${logFILE} 2>&1
    has_kms o1 prod/app; check $? "${ov} --remove-user of an RSA user keeps the KMS block"
    nobackups o1
    kmsopens o1 client.conf; check $? "--kms still opens the database after the ${ov} changes"
    printf 'rsa:alice=alice.pub\n' | ${otool} ${A} --rekey o1.ehd >>${logFILE} 2>&1
    orc=$?
    if [ ${orc} = 0 ] && ! has_kms o1 prod/app; then
	pass "${ov} --rekey drops the KMS block (README: upgrade every computer that rekeys first)"
    elif has_kms o1 prod/app; then
	pass "${ov} --rekey kept the KMS block or refused (exit ${orc})"
    else
	fail "${ov} --rekey (exit ${orc})"
    fi
    pwopens o1; check $? "the database still opens with the password after the ${ov} rekey"
    nobackups o1
done

stop_nodes
trap - EXIT
echo "" | tee -a ${logFILE}
echo "${passed} passed, ${failed} failed" | tee -a ${logFILE}
echo "Logged output to: ${logFILE}"
if [ ${failed} -ne 0 ]; then exit 1; fi
exit 0
