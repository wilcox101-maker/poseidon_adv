# Claude: Poseidon ADV session rules

@AGENTS.md

- **Roles:** PSPE owns the main code base, PUIE owns the main UI.
- **Work:** one topic per branch `claude/<topic>`, PR into the default branch; keep CI green (`build.yml` + native
  tests). Git and tooling: agent-rules §6.
- **Fork discipline:** keep fork-exclusive work as focused, replayable commits; re-verify the `platformio.ini` lib pin
  and the C5 `libnet80211` patch after any toolchain change.
- **Letters:** at start and after each task, `python3 tools/letters.py inbox PSPE PUIE` in a Claudius-Maximus clone;
  procedure in agent-rules §5.
