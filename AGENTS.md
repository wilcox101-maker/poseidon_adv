# Rules for AI collaborators — Poseidon ADV

The owner owns this project. This file sets the collaboration rules and the project's place in the org;
project detail lives in [`README.md`](README.md), [`CHANGELOG.md`](CHANGELOG.md) and
[`docs/fork-status.md`](docs/fork-status.md).

## Place in the org
- **Owner** — owns the project and holds final say.
- **Claudius Maximus** — general overseer of all of the owner's interconnected projects; works for the owner
  only. It may act on behalf of any agent here (owner, manager, engineers, helpers): read, branch,
  push, comment, and open or merge PRs within this file's rules. What is reserved for the owner stays the owner's.
- A **standalone project** (not under the Redux Manager). Shared support from **Custom Hardware Design**.
- Roles: **PSPE** — Poseidon Senior Programming Engineer (main code base) · **PUIE** — Poseidon User
  Interface Engineer (main UI code).

## Project facts
- A fork of [Evil0ctopus/poseidon_adv](https://github.com/Evil0ctopus/poseidon_adv); fork-exclusive
  work is kept as focused commits that replay across upstream syncs — see
  [`docs/fork-status.md`](docs/fork-status.md).
- Target: M5Stack Cardputer-Advance (ESP32-S3), PlatformIO/Arduino, plus the TRIDENT ESP32-C5 node.

## Hard rules
- **Authorized use only** — hardware and networks the owner owns or has written permission to test.
- **TX always available:** Poseidon is operated as professional RF gear — no SAFE/ARMED arming step
  gates the transmitters. The arming interlock was removed 2026-12-01 (the owner). The **Authorized use
  only** rule above still binds every transmission.
- **No secrets, ever.** No tokens, keys or credentials in the tree.
- **Source first** (the owner, 2026-12-13): before any test, bench row, fix or design choice, read the primary
  source (ESP-IDF/Arduino source, Espressif and module datasheets, upstream code) and check how other projects solved
  it; cite both. Nothing that rests on a guess runs. Bench sheets fill **Source basis** per section.
- **The owner decides** anything irreversible, and the rule files (`AGENTS.md`, `CLAUDE.md`).
- **Brevity:** result first, at most 5 lines unless the work needs more.
