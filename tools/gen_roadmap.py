#!/usr/bin/env python3
"""Generate the release timeline on docs/roadmap.html from CHANGELOG.md.

The Roadmap page drifted from the repo more than once (a v0.2.0 that was never
cut, missing 0.4.1/0.4.2/0.6.8/0.8.0, wrong dates). This script makes
CHANGELOG.md the only source: every version heading, its date, its intro
sentence and its headline items are copied onto the page between the
GENERATED ROADMAP markers. Planned work below the markers stays hand-written.

  python3 tools/gen_roadmap.py          # rewrite the timeline
  python3 tools/gen_roadmap.py --check  # CI: fail if the page is out of date

Python 3 standard library only.
"""
import html
import re
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("banner", ROOT / "tools" / "banner.py")
banner = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(banner)
CHANGELOG = ROOT / "CHANGELOG.md"
PAGE = ROOT / "docs" / "roadmap.html"
BEGIN = "<!-- BEGIN GENERATED ROADMAP (tools/gen_roadmap.py) -->"
END = "<!-- END GENERATED ROADMAP -->"
REPO = "https://github.com/wilcox101-maker/poseidon_adv"

# Facts that are not in CHANGELOG.md, each with its source.
FORK_BASE = "0.8.1"            # CHANGELOG 0.8.1: "Fork revision. Tracks Evil0ctopus/poseidon_adv"
FIRST_FORK = (0, 9, 0)         # first release cut on the fork
COMMIT1_DATE = "2026-11-04"    # the owner, 2026-12-09: "Nov. 4, 2026 is Commit #1"
COMMIT1_SHA = "0a12f4d"        # first fork commit on master that day (CI workflow)
NEXT_TAG = "0.9.4"             # the owner, 2026-12-07: Node rename + Yo-Ho-Ho ship as v0.9.4

HEAD_RE = re.compile(r"^## \[([^\]]+)\](?:\s*-\s*(\d{4}-\d{2}-\d{2}))?\s*$")


def parse(text):
    """[(version, date, intro, [headlines])] in file order (newest first)."""
    out, cur = [], None
    for line in text.splitlines():
        m = HEAD_RE.match(line)
        if m:
            cur = {"ver": m.group(1), "date": m.group(2) or "", "intro": [], "items": [], "in_intro": True}
            out.append(cur)
            continue
        if cur is None:
            continue
        s = line.strip()
        if s.startswith("### "):
            cur["in_intro"] = False
            h = re.match(r"###\s+\w[\w ]*?\s+[—-]\s+(.+)$", s)
            if h:
                cur["items"].append(h.group(1).strip())
            continue
        b = re.match(r"^- \*\*(.+?)\*\*", line)
        if b:
            cur["in_intro"] = False
            cur["items"].append(b.group(1).strip().rstrip(".:").strip())
            continue
        if cur["in_intro"] and s:
            cur["intro"].append(s)
    for v in out:
        v["intro"] = first_sentence(" ".join(v["intro"]))
    return out


def first_sentence(text):
    if not text:
        return ""
    m = re.match(r"(.+?[.!?])(\s|$)", text)
    return (m.group(1) if m else text).strip()


def inline(md):
    """Escape, then render `code`, **bold** and [text](url)."""
    s = html.escape(md, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", s)
    s = re.sub(r"\[([^\]]+)\]\((https?://[^)\s]+)\)", r'<a href="\2">\1</a>', s)
    return s


def vkey(ver):
    try:
        return tuple(int(x) for x in ver.split("."))
    except ValueError:
        return None


def anchor(v):
    """GitHub's heading anchor for '## [0.9.3] - 2026-12-04'."""
    raw = f"[{v['ver']}] - {v['date']}" if v["date"] else f"[{v['ver']}]"
    return re.sub(r"[^\w\- ]", "", raw.lower()).replace(" ", "-")


def numsvg(n):
    """Section number drawn as cells from the banner's 7x9 font (tools/banner.py), as on every page."""
    t = "%02d" % n
    return ('<svg class="num" viewBox="0 0 %d 36" aria-hidden="true"><path d="%s" style="fill:var(--brass)"/></svg>'
            % (banner.bold_w(t) * 4, banner.bold_path(t, 0, 0, 4, 4)))


def card(v, title, extra=""):
    items = v["items"][:4]
    # The release's own intro sentence when it has one, else its first headlines.
    # A one-line intro ("Fork revision.") gets the first headlines after it.
    text = inline(v["intro"])
    if len(v["intro"]) < 60 and items:
        text = (text + " " if text else "") + "; ".join(inline(i) for i in items[:3]) + "."
    link = f'{REPO}/blob/master/CHANGELOG.md#{anchor(v)}'
    return (f'    <div class="feature-card"><div class="fc-head"><h3>{title}</h3></div>'
            f'<p>{text}{extra} <a href="{link}">CHANGELOG</a></p></div>')


def rm_item(v):
    link = f'{REPO}/blob/master/CHANGELOG.md#{anchor(v)}'
    title = " · ".join(inline(i) for i in v["items"][:3]) or "Release"
    lis = "".join(f"<li>{inline(i)}</li>" for i in v["items"][:8])
    intro = inline(v["intro"])
    more = len(v["items"]) - 8
    tail = f"<p>+{more} more in the full entry.</p>" if more > 0 else ""
    tag = "Fork base" if v["ver"] == FORK_BASE else "Shipped"
    return f"""    <details class="rm-item shipped">
      <summary class="rm-head"><span class="rm-ver">v{v['ver']}</span><span class="rm-date">{v['date']}</span><span class="rm-tag">{tag}</span><span class="rm-title">{title}</span></summary>
      <div class="rm-body">{('<p>' + intro + '</p>') if intro else ''}<ul>{lis}</ul>{tail}<p><a href="{link}">Full entry in CHANGELOG.md</a></p></div>
    </details>"""


def render(versions):
    rel = [v for v in versions if vkey(v["ver"])]
    unrel = next((v for v in versions if v["ver"].lower() == "unreleased"), None)
    fork = sorted((v for v in rel if vkey(v["ver"]) >= FIRST_FORK), key=lambda v: vkey(v["ver"]))
    up = sorted((v for v in rel if vkey(v["ver"]) < FIRST_FORK), key=lambda v: vkey(v["ver"]))
    base = next(v for v in rel if v["ver"] == FORK_BASE)
    cur = fork[-1] if fork else base

    cards = [card(base, f"v{base['ver']} · {base['date']} · fork base"),
             f'    <div class="feature-card"><div class="fc-head"><h3>Commit #1 · {COMMIT1_DATE}</h3></div>'
             f'<p>First commit on the fork: PlatformIO build + native-test CI workflow '
             f'(<a href="{REPO}/commit/{COMMIT1_SHA}">{COMMIT1_SHA}</a>).</p></div>']
    cards += [card(v, f"v{v['ver']} · {v['date']}") for v in fork]
    if unrel and unrel["items"]:
        cards.append(card(unrel, f"v{NEXT_TAG} · next, not tagged",
                          f" (+{max(0, len(unrel['items']) - 4)} more)" if len(unrel["items"]) > 4 else ""))

    facts = (f'<dl class="facts"><div><dt>Commit #1</dt><dd>{COMMIT1_DATE} on v{FORK_BASE}</dd></div>'
             f'<div><dt>Since</dt><dd>v{fork[0]["ver"]} → v{cur["ver"]}</dd></div>'
             f'<div><dt>Current</dt><dd>v{cur["ver"]}</dd></div>'
             f'<div><dt>Next</dt><dd>v{NEXT_TAG} (unreleased)</dd></div>'
             f'<div><dt>Source</dt><dd>CHANGELOG.md</dd></div></dl>')
    nl = "\n"
    return f"""{BEGIN}
<section class="sec" id="since"><div>
  <div class="section-label">{numsvg(1)}Since Commit #1 · {COMMIT1_DATE}</div>
  <h2 class="section-title">Progress since the fork</h2>
  <p class="section-desc">Upstream is the base and is credited throughout. Each card is generated from CHANGELOG.md; the next card is its Unreleased section.</p>
  {facts}
  <div class="cards">
{nl.join(cards)}
  </div>
</div></section>
<section class="sec" id="history"><div>
  <div class="section-label">{numsvg(2)}Before the fork · upstream history</div>
  <h2 class="section-title">Upstream history</h2>
  <p class="section-desc">Every release in CHANGELOG.md up to the fork base, oldest first. Open one for its headline items.</p>
  <div class="releases">
{nl.join(rm_item(v) for v in up)}
  </div>
</div></section>
{END}"""


def main():
    page = PAGE.read_text(encoding="utf-8")
    if BEGIN not in page or END not in page:
        sys.exit(f"{PAGE}: GENERATED ROADMAP markers missing")
    block = render(parse(CHANGELOG.read_text(encoding="utf-8")))
    new = page[: page.index(BEGIN)] + block + page[page.index(END) + len(END):]
    if "--check" in sys.argv[1:]:
        if new != page:
            sys.exit("docs/roadmap.html is out of date with CHANGELOG.md: run python3 tools/gen_roadmap.py")
        print("roadmap up to date")
        return
    if new != page:
        PAGE.write_text(new, encoding="utf-8")
        print("docs/roadmap.html updated")
    else:
        print("roadmap already up to date")


if __name__ == "__main__":
    main()
