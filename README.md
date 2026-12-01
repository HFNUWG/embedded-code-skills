# Embedded Driver Skill

[![validate](https://github.com/HFNUWG/embedded-code-skills/actions/workflows/ci.yml/badge.svg)](https://github.com/HFNUWG/embedded-code-skills/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Release](https://img.shields.io/github/v/release/HFNUWG/embedded-code-skills)](https://github.com/HFNUWG/embedded-code-skills/releases)

A portable Agent Skill for **writing, reviewing, and debugging embedded C/C++ drivers** across bare-metal MCU, RTOS, and Linux kernel targets.

The repository contains one integrated skill, `embedded-driver`. It combines driver architecture, hardware interfaces, interrupt/concurrency safety, DMA ownership, Linux driver lifecycle, and evidence-based review into one workflow.

## Why this skill exists

Generic coding assistants often produce a plausible driver while missing the target's actual contracts:

- a cleanup path releases a resource twice or forgets a partially acquired resource;
- an ISR and a worker share a buffer without a safe publication/ownership rule;
- a read-modify-write sequence changes flags that use W1C/W0C semantics;
- a DMA buffer has the wrong address type, lifetime, alignment, or synchronization;
- a Linux example uses an API signature from a different kernel version;
- a review reports style preferences while missing a reachable race or teardown hang.

This skill requires hardware facts and target API evidence before generating platform-specific code. Missing inputs produce explicit configuration symbols or `TODO` items, not invented register values.

## Capability map

| Area | What the assistant checks or produces |
|---|---|
| Driver architecture | public API, opaque state, ownership, state machine, project-consistent `.h`/`.c` boundaries |
| Resource lifecycle | acquisition state, reverse rollback, idempotent teardown, quiesce-before-release |
| Registers and buses | MMIO accessors, masks/shifts, W1C/W0C, clock/reset dependencies, bounded waits, bus-specific contracts |
| ISR and RTOS | calling context, ISR-safe APIs, deferred work, atomics, lock order, safe data publication |
| Memory and DMA | capacity and overflow checks, ownership, alignment, cache/DMA synchronization, CPU versus device addresses |
| Linux drivers | subsystem selection, Device Tree evidence, `probe`/`remove`, `devm_*`, `__iomem`, threaded IRQ, `__user`, ioctl |
| Watchdog and power | single supervised feed point, window bounds, sleep entry/wake sources, clock gating |
| RTOS tasks and stacks | task partitioning, periodic deadlines, measured stack sizing, priorities, bounded queues |
| Security and OTA | secret storage, debug-interface lockdown, update integrity, fail-safe/anti-rollback, secure boot |
| Review and debugging | P0–P3 findings, file/line evidence, discriminating checks, executed-versus-pending verification |

## Install

Clone the repository, then copy `skills/embedded-driver/` into the skills directory used by your agent.

```bash
git clone https://github.com/HFNUWG/embedded-code-skills.git
cd embedded-code-skills
```

Claude Code (personal):

```bash
cp -r skills/embedded-driver ~/.claude/skills/
```

Codex (personal):

```bash
cp -r skills/embedded-driver ~/.agents/skills/
```

Project-local (Claude Code / Trae / Cursor): copy into the project's skills directory, for example:

```bash
cp -r skills/embedded-driver ./.claude/skills/
```

On Windows PowerShell, use `Copy-Item -Recurse skills\embedded-driver $HOME\.claude\skills\` and adjust the destination for your tool. Start a new agent session after installation so the skill can be discovered.

## Use

Write a driver:

> Write an I2C sensor driver for the supplied datasheet and this existing RTOS project. Reuse its GPIO and timeout abstractions; do not invent timing values.

Review a driver:

> Review the current driver diff. Trace probe failure, IRQ teardown, and DMA buffer ownership. Report only evidence-backed findings with file and line references.

Debug a driver:

> Analyze the attached interrupt storm log and register dump. Propose discriminating checks before changing code.

The description in `SKILL.md` also contains English and Chinese trigger terms for automatic discovery.

## Examples

The `examples/` directory contains paired defective and corrected snippets:

- `bad_isr.c` / `good_isr.c`: bounded interrupt work, queue ownership, and safe error handling;
- `bad_cleanup.c` / `good_cleanup.c`: explicit acquisition state and rollback;
- `bad_registers.c` / `good_registers.c`: W1C handling and wrap-safe hardware timeout;
- `bad_dma.c` / `good_dma.c`: DMA address mapping, direction-correct cache sync, and buffer ownership;
- `bad_raii.cpp` / `good_raii.cpp`: single-ownership C++ RAII with deleted copy and reset-on-move;
- `bad_linux_probe.c` / `good_linux_probe.c`: managed resources, correct MMIO access, and interrupt ownership;
- `bad_ioctl.c` / `good_ioctl.c`: user-copy helpers, input validation, and `-ENOTTY` for unknown commands.

The snippets use small placeholder APIs to isolate one defect at a time. They are not drop-in drivers for a specific chip. The generic C and C++ snippets are syntax-checked; the Linux snippets (`*_linux_probe.c`, `*_ioctl.c`) require the target kernel headers to build.

## Repository layout

```text
skills/embedded-driver/
├── SKILL.md
├── references/
│   ├── resource-lifecycle.md
│   ├── registers-and-bus.md
│   ├── isr-and-concurrency.md
│   ├── memory-and-dma.md
│   ├── linux-kernel.md
│   ├── error-handling.md
│   ├── watchdog-and-power.md
│   ├── rtos-tasks.md
│   └── security-and-ota.md
└── examples/
    ├── bad_isr.c / good_isr.c
    ├── bad_cleanup.c / good_cleanup.c
    ├── bad_registers.c / good_registers.c
    ├── bad_dma.c / good_dma.c
    ├── bad_raii.cpp / good_raii.cpp
    ├── bad_linux_probe.c / good_linux_probe.c
    └── bad_ioctl.c / good_ioctl.c
```

`SKILL.md` contains the common router and invariants. Detailed rules are loaded only when relevant, keeping the initial context focused.

## Open-source synthesis and audit decisions

This repository synthesizes workflows and design ideas from the following projects; the prose and examples here were rewritten for this integrated skill.

| Source | Adopted strength | Deliberately not inherited |
|---|---|---|
| [Jeffallan/claude-skills — embedded-systems](https://github.com/Jeffallan/claude-skills/tree/main/skills/embedded-systems) | constraints → design → implementation → validation workflow; progressive references | fixed chip templates, hardcoded peripheral values, blanket `volatile` guidance |
| [plugins-world/pw-skills — pw-embedded-c-style](https://github.com/plugins-world/pw-skills/tree/main/pw-embedded-c-style) | modular driver files, local style consistency, direct peripheral focus | mandatory naming style, MCU-family assumptions, fixed timing constants |
| [Binh230199/ai — linux-device-driver](https://github.com/Binh230199/ai/tree/main/.github/skills/linux-device-driver) | character/platform driver coverage, managed resources, MMIO and user-boundary focus | version-fragile skeletons and the assumption that every resource should use the same management strategy |
| [solitasroh/mcukit — kernel-driver](https://github.com/solitasroh/mcukit/tree/main/skills/kernel-driver) | compact Kbuild/Device Tree integration path | unchecked resource acquisitions and fixed example hardware addresses |
| [ylongwang2782/embedded-review](https://github.com/ylongwang2782/embedded-review) | scoped review, prioritized findings, hardware-specific checklists | mandatory dual-model/ACP dependencies, stopping rules, and examples not verified against target documentation |

The [Linux kernel documentation](https://docs.kernel.org/) and the target RTOS documentation are treated as more authoritative than community skill examples.

## Design principles

1. **Evidence before hardware values.** Missing documentation produces an explicit unresolved input.
2. **One skill, explicit routing.** Creation, review, and debugging share invariants but use different workflows.
3. **Correctness before style.** Findings are prioritized by reachable impact.
4. **Platform-specific APIs stay in references.** Bare-metal rules are not incorrectly applied to Linux, or vice versa.
5. **No unexecuted verification claims.** Build, static analysis, host tests, and hardware validation are reported separately.

## License

MIT. See [LICENSE](LICENSE).
