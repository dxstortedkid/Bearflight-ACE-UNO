# Foreground scheduling under overload and input silence

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · [Roadmap stage 04](../../docs/experiments/irq-roadmap.md)

## Objective

The [interrupt experiment](epic.md) showed that a timer can continue to
release work after external input has stopped. Test whether the foreground
detects this condition and whether a deadline check preserves background
service under load. All timings below are synthetic.

## Method

The [candidate](src/foreground.h) checks sample age even during silence.
It consumes a sequence number once, rejects stale, future and out-of-order
observations and retains the original acquisition time for expiry. A rejected
new sequence cannot become valid by resubmission. A previously accepted sample
can remain fresh until its own deadline. A separate supervisor would decide
what to do after a fault.

The foreground considers the oldest due background step that fits strictly
before both the next timer release and any pending input expiry:

```text
step bound + interference allowance + guard < earliest deadline − now
```

Reconsider all work after each step. Coalesce obsolete releases of the same
periodic task. Ties follow table order. There is no guarantee of progress for
a step whose bound always exceeds the available interval.

The [test](tests/foreground.c) schedules 1,000 periods per trial. Each period
requires 200 µs of foreground work. Job A costs 300 µs every period; job B
costs 450 µs every second period. Each background step incurs 60 µs of
interrupt interference, including each half of a split job. The guarded
policies reserve this amount plus 40 µs of margin. Policy 0 runs all due jobs
in table order. Policy 1 checks admission. Policy 2 also divides B into two
225 µs steps, one per period. Both halves must complete for a full B result.

Samples are absent on ticks 200–399 inclusive. A packet four periods old
arrives at tick 300. The low time word wraps at tick 250. A three-period
freshness limit is a test parameter. Separate boundary assertions exercise
sequence wrap, duplicates, backward sequence numbers, a future timestamp,
equality with the deadline, an expired deadline and reserve overflow.

## Results

| Frequency | Policy | Late finishes | Maximum lateness (µs) | A executions | Complete B jobs | Maximum A/B step wait (µs) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 500 Hz | All three | 0 | 0 | 1,000 | 500 | 200 / 560 |
| 1 kHz | 0: unchecked | 500 | 70 | 1,000 | 500 | 270 / 560 |
| 1 kHz | 1: guarded | 0 | 0 | 500 | 500 | 1,200 / 1,200 |
| 1 kHz | 2: guarded, split B | 0 | 0 | 1,000 | 500 | 200 / 560 |

Wait is measured from the oldest pending release to the start of the step.
For policy 1 at 1 kHz, 499 A releases were coalesced and one remained pending.
Every trial accepted 800 observations and expired the input once at tick 202.
The delayed packet did not renew freshness. Fresh acquisition resumed at 400.

## Interpretation and limitations

An unchecked coincident pair costs `200 + 300 + 450 + 2 × 60 = 1070 µs`.
Admission alone can hide a loss of service. Splitting B reduces the peak to
`200 + 300 + 225 + 2 × 60 = 845 µs`, while increasing total interference by
one extra 60 µs interval per B job. Completion of B also moves to the next
period. Measure end-to-end age before applying this to a real operation.
Only split work with a valid intermediate state and a bounded resume cost.

The [separate MIK32 load experiment](load.md) measures foreground progress
without running the admission policy. The model does not exercise CPU
instructions at a measured rate, buses,
real interrupt durations or simultaneous publication. The two job sizes,
phase and interference are assumptions. No target frequency or flight
timeout is selected by this experiment. Keep these functions host-only
until the on-board timing windows provide independent bounds.

## Reproduction

Run from `firmware/runtime-lab`:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared tests/foreground.c -o /tmp/bf-foreground
/tmp/bf-foreground
```
