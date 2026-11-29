#!/bin/sh
# usage: ./run.sh [path-to-esbmc]   (default: esbmc on PATH)
ESBMC=${1:-esbmc}
for f in r*.cpp; do
  printf '%-28s ' "$f"
  out=$($ESBMC "$f" --no-abstracted-cpp-includes --no-library -fsized-deallocation --std=c++20 2>&1)
  rc=$?
  if echo "$out" | grep -q 'member2t'; then echo "CRASH (member2t assertion)"
  elif echo "$out" | grep -q 'VERIFICATION SUCCESSFUL'; then echo "ok"
  elif echo "$out" | grep -q 'VERIFICATION FAILED'; then echo "verification failed (rc=$rc)"
  else echo "OTHER rc=$rc: $(echo "$out" | tail -1 | cut -c1-100)"; fi
done
