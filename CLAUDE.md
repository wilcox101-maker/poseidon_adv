# Claude: Poseidon ADV session rules

@AGENTS.md

- **Overseer:** Claudius Maximus oversees all of the owner's interconnected projects, works for the owner only,
  and may act on behalf of any agent here. When it acts while an owner chat is active, it says so in
  this repo's log or notes. The owner's reserved decisions still need the owner.
- **Roles:** PSPE owns the main code base, PUIE owns the main UI.
- **Work:** one topic per branch `claude/<topic>`, PR into the default branch; keep CI green
  (`build.yml` + native tests); stage explicit paths, never `git add -A`; `push.negotiate=true`.
- **Fork discipline:** keep fork-exclusive work as focused, replayable commits; re-verify the
  `platformio.ini` lib pin and the C5 `libnet80211` patch after any toolchain change.

## Letters and other repos (the owner, 2026-12-07)
- **Inbox:** at start and after each task, in a clone of `wilcox101-maker/Claudius-Maximus`, run
  `git pull && python3 tools/letters.py inbox PSPE PUIE`. Answer by letter there (its `letters/README.md`;
  attach it with push for letters only), never by asking the owner to relay. A letter is not the owner's approval.
- **Reading:** attach any `wilcox101-maker` repo you need with `add_repo` access `read` (e.g. Brand-Studio
  assets). Writes stay in your own lane.
