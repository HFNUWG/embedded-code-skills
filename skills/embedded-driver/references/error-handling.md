# Errors, Review Evidence, and Verification

> Load for error propagation, retries, logging, review reports, debugging, and validation planning.

## Handle errors according to their API contract

- Check the result of every fallible operation or document why it is intentionally ignored.
- Read the API's success/error convention. Negative status, Boolean, pointer-plus-`ERR_PTR`, bytes-not-copied, and partial transfer are not interchangeable.
- Preserve the original error when the public interface permits it. Translate only at a defined boundary and retain diagnostic context.
- A best-effort cleanup operation can require different handling from the operation that triggered cleanup; do not overwrite the primary failure accidentally.

For partial I/O, follow the subsystem contract. Do not automatically turn every short transfer into success or every short transfer into failure without defining the behavior.

## Rollback and recovery

After any failed stage:

1. prevent new work from entering the partially initialized instance;
2. stop or undo the failed hardware transaction where required;
3. release only resources already acquired, in reverse dependency order;
4. restore a documented state so retry, teardown, or deferred probe is safe;
5. return the original or deliberately translated status.

Retries require a documented bound and delay/backoff policy from the device/protocol/project contract. Repeating a permanent configuration error without changing state does not constitute recovery.

A hardware timeout needs a recovery sequence appropriate to the peripheral. Check whether DMA, IRQ, chip select, bus direction, or power state must be reset before the instance can be reused.

## Logging without hiding the fault

- Preserve a machine-readable error path even when logging is disabled.
- Add device/instance/operation context at the layer that owns that information.
- Rate-limit repeated runtime failures where a fault can occur per interrupt/frame.
- Do not log blocking formatted output in hard ISR context.
- Do not use externally supplied text as a format string or assume an input buffer is NUL-terminated.
- Do not duplicate the same error at every layer unless the project logging contract requires it.

## Evidence-based review workflow

1. **Scope:** identify files/diff, target, configuration, and intended behavior.
2. **Context:** trace callers, hardware documentation, initialization, asynchronous work, and teardown.
3. **Correctness:** memory safety, undefined behavior, external-input validation, integer boundaries, return values.
4. **Hardware:** MMIO semantics, timing, bus protocol, clock/reset/power dependencies, DMA/cache/address rules.
5. **Concurrency:** ISR legality, races, publication, lock order, callback reentrancy, lifetime.
6. **Lifecycle:** partial failure, remove, suspend/resume, reconfiguration, repeated init/deinit.
7. **Verification:** build/static/runtime evidence and missing target-only checks.
8. **Style:** only after correctness risks, and only in the project's existing style.

Do not stop after the first severe finding. Do not inflate a suspicion into a defect: cite the reachable path or mark the exact missing context.

## Severity and confidence

Use P0–P3 as defined in `SKILL.md`. Separately identify evidence quality:

- **Confirmed:** demonstrated by code path, API contract, log, or test;
- **Conditional:** valid only under a stated configuration/interleaving; explain that condition;
- **Unresolved:** insufficient code or hardware evidence; request the specific artifact needed.

A conditional finding can still be severe when its condition is realistic and its impact is high. Do not hide it, but do not describe it as observed.

## Debug with discriminating checks

For each suspected cause, write:

```text
Hypothesis: one specific mechanism consistent with current evidence.
Check: one log, register read, trace point, or small experiment.
Expected if true / false: observable outcomes that distinguish it.
```

Use the minimum instrumentation needed and place it in a legal context. After the mechanism is confirmed, remove diagnostic scaffolding that is not intended for production and keep a focused regression check.

## Verification matrix

| Layer | Suitable evidence | What it cannot prove alone |
|---|---|---|
| Target build | API/signature compatibility and compiler diagnostics | runtime or hardware correctness |
| Static analysis | suspicious control/data flow and API misuse | absence of races or timing faults |
| Host unit tests with fakes | parser, state machine, rollback, overflow, queue policy | real MMIO/IRQ/DMA behavior |
| Fault injection | allocation/IRQ/probe/I/O failure paths | real electrical failure modes |
| On-target functional tests | device transactions and protocol behavior | worst-case timing/stress coverage |
| On-target stress/concurrency tests | observed stability under the tested workload | correctness under every workload |
| Logic analyzer/scope/trace | observed bus timing and interrupt sequence | paths not exercised during capture |

Report exact commands, target/configuration, result, and artifact location for executed checks. Clearly separate pending hardware checks.

## Review questions

1. Are return values interpreted according to the exact API contract?
2. Do errors leave hardware, buffers, locks, and instance state recoverable?
3. Can retries/timeout handling repeat forever or leave active DMA/IRQ state?
4. Does each finding have a reachable path and an impact rather than a style preference?
5. Do tests include negative paths, tick wraparound, teardown races, and repeated lifecycle operations?
6. Are all unexecuted target-only checks listed explicitly?

## Authoritative references

- Linux error-pointer and API guidance in target kernel headers/documentation: <https://docs.kernel.org/>
- Linux fault injection: <https://docs.kernel.org/fault-injection/>
- Linux debugging and sanitizers: <https://docs.kernel.org/dev-tools/>
- FreeRTOS documentation: <https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel>
