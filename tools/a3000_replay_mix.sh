#!/usr/bin/env bash
# Run from the repository root with the private replay workspace installed.
set -e
. ../five-env; cd build-five/r04
context=cal.ctx
if [[ "${3:-}" = compact ]]; then
 context=cal.r29.ctx
fi
sed 's/number(b.key_steps);/number(b.key_steps);mix();/; /static void report/i\
static void mix(void){number(b.thumb_steps);number(b.slope_steps);number(b.alu_steps);number(b.motion_steps);number(b.column_steps);number(b.poll_steps);number(b.indexed_steps);}
 /mount_floppy/a\
 out("Initial ");mix();out("\\n");begin();
' elitebench.c >cal27.c
i=0
pids=()
finish_batch() {
 for pid in "${pids[@]}"; do wait "$pid"; done
 pids=()
}
trial=${2:-}
if [[ -n "$trial" ]]; then
 [[ "$trial" =~ ^[a-zA-Z0-9_]+$ && -f "$trial/arm2.c" ]] || exit 2
fi
scenes="s23-4 s23-5 1400000 s23-7 s23-10 s23-16 100000 400000 700000 1100000"
prefix=cal27
if [ "${1:-}" = extended ]; then
 scenes="200000 300000 500000 600000 800000 900000 1000000 1200000 1300000 1500000 1600000 s23-0 s23-1 s23-2 s23-3 s23-6 s23-8 s23-9 s23-11 s23-12 s23-13 s23-14 s23-15 s23-17 s23-18"
 prefix=extra27
fi
for n in $scenes; do
 dd if=local/$n.dat of=local/$n.cal.ctx bs=1048576 skip=4 2>/dev/null
 if [[ "$context" = cal.r29.ctx ]]; then
  python3 ../../experiments/a3000-r29/compact.py "local/$n.cal.ctx"
 fi
 sed "s@local/start.dat@local/$n.dat@g;s@local/ctx.dat@local/$n.$context@g;s@elitebench.c@cal27.c@g" speed >local/runcal$n
 if [[ -n "$trial" ]]; then
  bash local/runcal$n "trial_$trial-$n" "$trial" >local/trial_$trial-$n.log 2>&1 &
  pids+=("$!")
 else
 bash local/runcal$n "$prefix-$n" focus26 >local/$prefix-$n.log 2>&1 &
 pids+=("$!")
 if [ "$prefix" = extra27 ]; then
  bash local/runcal$n "paired27-$n" final27 >local/paired27-$n.log 2>&1 &
  pids+=("$!")
 fi
 fi
 i=$((i+1)); if ((i%2==0)); then finish_batch;fi
done
finish_batch
