#!/bin/sh
# full_verify_linux.sh — Linux reference verification (runs INSIDE cminor-verify:alpine).
#
#   docker run --rm --network none -v <repo>:/work:ro cminor-verify:alpine \
#     sh -c "tr -d '\r' < /work/scripts/full_verify_linux.sh > /tmp/v.sh; sh /tmp/v.sh"
#
# Works on a copy of the repository (/tmp/w); the mounted tree is never modified.
# Prints one line per check:  STEP <name> <PASS|FAIL|SKIPPED> <detail>
# Env:
#   CM_BUILD=current      build the working tree as-is (default)
#   CM_BUILD=cminor-only  build with HEAD's Makefile/driver (C Minor only; used before C17 is integrated)
set -u
CM_BUILD="${CM_BUILD:-current}"
FAILS=0
step() { echo "STEP $1 $2 $3"; [ "$2" = FAIL ] && FAILS=$((FAILS + 1)); return 0; }

mkdir -p /tmp/w
cd /work && tar --exclude=./backend/node_modules --exclude=./frontend/node_modules --exclude=./.git -cf - . | (cd /tmp/w && tar xf -)
cd /tmp/w || exit 2
rm -f cminorcc cminorcc.exe

if [ "$CM_BUILD" = "cminor-only" ]; then
  if [ -d /headfiles ]; then
    cp /headfiles/Makefile compiler/Makefile
    cp /headfiles/driver.c compiler/src/driver.c
    cp /headfiles/driver.h compiler/include/driver.h
  else
    step build FAIL "CM_BUILD=cminor-only needs HEAD files mounted at /headfiles"
    echo "FULL_VERIFY_LINUX_FAILS=$FAILS"; exit 1
  fi
fi

# ---- 1. clean build, warnings are failures
make -C compiler USE_FLEX_BISON=1 clean >/dev/null 2>&1
if make -C compiler USE_FLEX_BISON=1 -j4 >/tmp/build.log 2>&1 && [ -x ./cminorcc ]; then
  W=$(grep -iE "warning|conflict" /tmp/build.log | grep -v "^make" | wc -l)
  if [ "$W" -eq 0 ]; then step build PASS "flex+bison, 0 warnings ($CM_BUILD)"; else
    step build FAIL "$W warning/conflict lines"; grep -iE "warning|conflict" /tmp/build.log | head -10; fi
else
  step build FAIL "compile error"; tail -20 /tmp/build.log
  echo "FULL_VERIFY_LINUX_FAILS=$FAILS"; exit 1
fi

C17=0
./cminorcc --lang=c17 --capabilities >/dev/null 2>&1 && C17=1

# ---- 2. main suite (C Minor + c17 section if present); results split by test-id prefix
python3 tests/run_tests.py >/tmp/suite.log 2>&1
SRC=$?
RES=$(grep "Results:" /tmp/suite.log | tail -1)
CM_PASS=$(grep -E "^\s*PASS " /tmp/suite.log | grep -vc " c17_")
CM_FAIL=$(grep -E "^\s*FAIL " /tmp/suite.log | grep -vc " c17_")
C_PASS=$(grep -E "^\s*PASS c17_" /tmp/suite.log | wc -l)
C_FAIL=$(grep -E "^\s*FAIL c17_" /tmp/suite.log | wc -l)
if [ -z "$RES" ]; then
  step suite_cminor FAIL "no Results line (rc=$SRC)"; tail -15 /tmp/suite.log
elif [ "$CM_FAIL" -eq 0 ]; then step suite_cminor PASS "PASS=$CM_PASS FAIL=0 (suite total: $RES)"; else
  step suite_cminor FAIL "PASS=$CM_PASS FAIL=$CM_FAIL"; grep -E "^\s*FAIL " /tmp/suite.log | grep -v " c17_" | head -20; fi
if [ $((C_PASS + C_FAIL)) -eq 0 ]; then step suite_c17 SKIPPED "no c17_* cases in run_tests.py"
elif [ $C17 -eq 0 ]; then step suite_c17 SKIPPED "--lang=c17 not in this build ($C_FAIL c17 cases could not run)"
elif [ "$C_FAIL" -eq 0 ]; then step suite_c17 PASS "PASS=$C_PASS FAIL=0"; else
  step suite_c17 FAIL "PASS=$C_PASS FAIL=$C_FAIL"; grep -E "^\s*FAIL c17_" /tmp/suite.log | head -20; fi

# ---- 3. SRS probe
rm -f /tmp/exec_manifest.jsonl
CM_EXEC_MANIFEST=/tmp/exec_manifest.jsonl python3 scripts/srs_probe.py >/tmp/probe.log 2>&1
PRC=$?
SUM=$(grep "^SUMMARY" /tmp/probe.log)
if [ $PRC -eq 0 ]; then step srs_probe PASS "$SUM"; else step srs_probe FAIL "$SUM"; grep "^FAIL" /tmp/probe.log | head -10; fi

# ---- 4. demo
bash -c "$(tr -d '\r' < scripts/run_demo.sh)" scripts/run_demo.sh >/tmp/demo.log 2>&1
DRC=$?
DEX=$(cat outputs/demo/execution_result.txt 2>/dev/null)
if [ $DRC -eq 0 ] && echo "$DEX" | grep -q "status: 0"; then step demo PASS "$DEX"; else step demo FAIL "rc=$DRC $DEX"; tail -5 /tmp/demo.log; fi

# ---- 5. C Minor byte-identical baseline (default mode, no --lang flag)
G=tests/golden/cminor
if [ -d "$G" ]; then
  TOTAL=0; DIFFS=0
  for f in examples/*.cm; do
    b=$(basename "$f" .cm)
    for fl in tokens ast symbols ir; do
      TOTAL=$((TOTAL + 1))
      ./cminorcc --dump-$fl "$f" > /tmp/g.out 2>/dev/null
      cmp -s /tmp/g.out "$G/$b.$fl.txt" || { DIFFS=$((DIFFS + 1)); echo "  golden diff: $b --dump-$fl"; }
    done
    TOTAL=$((TOTAL + 1))
    ./cminorcc --emit-backend-ir "$f" > /tmp/g.out 2>/dev/null
    cmp -s /tmp/g.out "$G/$b.ll" || { DIFFS=$((DIFFS + 1)); echo "  golden diff: $b --emit-backend-ir"; }
  done
  if [ $DIFFS -eq 0 ]; then step cminor_golden PASS "$TOTAL/$TOTAL dumps byte-identical"; else
    step cminor_golden FAIL "$DIFFS/$TOTAL dumps differ"; fi
else
  step cminor_golden SKIPPED "no tests/golden/cminor"
fi

# ---- 6. C17 test runner
if [ $C17 -eq 1 ] && [ -f tests/run_c17_tests.py ]; then
  python3 tests/run_c17_tests.py >/tmp/c17.log 2>&1
  CRC=$?
  LAST=$(grep -iE "pass|fail" /tmp/c17.log | tail -1)
  if [ $CRC -eq 0 ]; then step c17_tests PASS "$LAST"; else step c17_tests FAIL "rc=$CRC $LAST"; grep -iE "^FAIL|FAIL " /tmp/c17.log | head -15; fi
else
  step c17_tests SKIPPED "--lang=c17 not available in this build"
fi

# ---- 6b. C17 robustness corpus (malformed inputs: exit 1 + diagnostic, no crash/hang)
if [ $C17 -eq 1 ] && [ -f tests/c17/run_robust.py ]; then
  python3 tests/c17/run_robust.py >/tmp/c17robust.log 2>&1
  RRC=$?
  LAST=$(grep -E "ROBUST PASS=" /tmp/c17robust.log | tail -1)
  if [ $RRC -eq 0 ]; then step c17_robust PASS "$LAST"; else step c17_robust FAIL "rc=$RRC $LAST"; grep -E "^FAIL" /tmp/c17robust.log | head -15; fi
else
  step c17_robust SKIPPED "--lang=c17 or tests/c17/run_robust.py not available"
fi

# ---- 7. SRS conformance checks (EXT-005, EXT-009, CM-SEM-007, CM-VER-001/005, CM-DEL-001/002/003/005)
#         Runs last: uses this run's test ledger, demo outputs and srs_probe execution manifest.
python3 scripts/srs_conformance_checks.py --probe-manifest /tmp/exec_manifest.jsonl \
  --out outputs/verification/srs_conformance_results.txt >/tmp/conf.log 2>&1
SCRC=$?
SSUM=$(grep "^SUMMARY" /tmp/conf.log)
if [ $SCRC -eq 0 ]; then step srs_conformance PASS "$SSUM"; else
  step srs_conformance FAIL "$SSUM"; grep -E "^FAIL|^    fail" /tmp/conf.log | head -15; fi
grep -E "^(PASS|FAIL) " /tmp/conf.log | sed 's/^/  conformance: /'

echo "FULL_VERIFY_LINUX_FAILS=$FAILS"
[ $FAILS -eq 0 ]
