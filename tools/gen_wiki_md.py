#!/usr/bin/env python3
"""Convert the generated Pages wiki (docs/wiki/*.html) into GitHub-Wiki Markdown,
so the repo Wiki tab carries the same content from the same source.
Usage: gen_wiki_md.py <repo> <wiki_out_dir>"""
import pathlib, re, sys, json
from bs4 import BeautifulSoup
from markdownify import MarkdownConverter

REPO = pathlib.Path(sys.argv[1])
WIKI = pathlib.Path(sys.argv[2])
SRC = REPO / "docs" / "wiki"
PAGES_BASE = "https://wilcox101-maker.github.io/poseidon_adv"

# slug -> wiki filename (index becomes the wiki Home)
SLUGS = [p.stem for p in SRC.glob("*.html")]
def wiki_name(slug): return "Home" if slug == "index" else slug

def gh_slug(text):
    s = text.strip().lower()
    s = re.sub(r"[^\w\- ]", "", s)   # drop punctuation; keep word chars, hyphen, space
    return s.replace(" ", "-")

class WikiMD(MarkdownConverter):
    # keep <details>/<summary> as raw HTML so the folds survive on GitHub
    def convert_details(self, el, text, parent_tags=None):
        return "\n\n" + str(el) + "\n\n"
MDCONV = WikiMD(heading_style="ATX", bullets="-")
def md(html): return MDCONV.convert(html)

def preprocess(main, slug):
    # drop page chrome
    for sel in [".kicker", ".wnav", ".pn", ".wfoot"]:
        for el in main.select(sel):
            el.decompose()
    # drop the trailing "Keep reading" section (it held .pn/.wfoot, now empty)
    for s in main.select("section.sec"):
        if not s.get_text(strip=True):
            s.decompose()
    # merge each section's small label into its h2 title
    for s in main.select("section.sec"):
        lab = s.select_one(".section-label")
        h2 = s.select_one("h2.section-title")
        if lab and h2:
            h2.string = f"{lab.get_text(strip=True)} — {h2.get_text(strip=True)}"
            lab.decompose()
    # turn each item card into: ### Label  +  a Key/crumb line
    for art in main.select("article.item"):
        h3 = art.select_one("h3")
        kbd = art.select_one(".item-h kbd")
        crumb = art.select_one(".item-crumb")
        key = kbd.get_text(strip=True) if kbd else ""
        cr = crumb.get_text(strip=True) if crumb else ""
        label = h3.get_text(strip=True) if h3 else ""
        if kbd: kbd.decompose()
        if crumb: crumb.decompose()
        # insert a key/crumb meta line (as HTML so markdownify renders it)
        if h3:
            bits = []
            if key: bits.append(f"<strong>Key</strong> <code>{key}</code>")
            if cr: bits.append(f"<em>{cr}</em>")
            if bits:
                meta = BeautifulSoup(f"<p>{' · '.join(bits)}</p>", "html.parser")
                ih = art.select_one(".item-h")
                (ih or h3).insert_after(meta)
    # inline labels (Shows / Hotkeys / Related / Authorized use) -> bold + colon
    for il in main.select(".il"):
        t = il.get_text(strip=True)
        il.replace_with(BeautifulSoup(f"<strong>{t}:</strong> ", "html.parser"))
    # callout: bold the little label line
    for c in main.select(".callout"):
        k = c.select_one(".k")
        if k:
            k.replace_with(BeautifulSoup(f"<p><strong>{k.get_text(strip=True)}</strong></p>", "html.parser"))
    # tidy every <details>: drop Show/Hide spans, give a plain summary
    for det in main.select("details"):
        summ = det.select_one("summary")
        if summ:
            txt = summ.get_text(" ", strip=True)
            txt = txt.replace("Show", "", 1).replace("Hide", "", 1).strip() or "More"
            summ.clear(); summ.string = txt
        del det["class"]
    return main

# ---- map every tool/screen fn-anchor -> (page, heading-anchor) --------------
# built from the live HTML so Related/coverage links keep working
ANCHOR = {}  # "it-feat_x" or "es-sig" -> "menu-wifi#scan"
for slug in SLUGS:
    soup = BeautifulSoup((SRC / f"{slug}.html").read_text(), "html.parser")
    seen = {}
    for art in soup.select("article.item"):
        aid = art.get("id", "")
        h3 = art.select_one("h3")
        if not aid or not h3:
            continue
        a = gh_slug(h3.get_text(strip=True))
        n = seen.get(a, 0); seen[a] = n + 1
        if n: a = f"{a}-{n}"
        ANCHOR[aid] = f"{wiki_name(slug)}#{a}"

def rewrite_links(text):
    # [t](X.html#it-fn) / [t](X.html#frag) / [t](X.html) -> wiki
    def repl(m):
        label, target = m.group(1), m.group(2)
        # absolute / mailto / anchors-only pass through
        if target.startswith(("http://", "https://", "mailto:", "#")):
            # internal #it-/#es- anchor on same page
            if target.startswith("#") and target[1:] in ANCHOR:
                return f"[{label}](#{ANCHOR[target[1:]].split('#',1)[1]})"
            return m.group(0)
        if target.startswith("./"):
            return f"[{label}](Home)"
        if target.startswith("../"):
            return f"[{label}]({PAGES_BASE}/{target[3:]})"
        # local X.html(#frag)?
        mm = re.match(r"([\w-]+)\.html(#(.+))?$", target)
        if mm:
            page = wiki_name(mm.group(1)); frag = mm.group(3)
            if frag and ("it-" + frag[3:] if False else frag) in ANCHOR:
                return f"[{label}]({ANCHOR[frag]})"
            if frag:
                return f"[{label}]({page}#{gh_slug(frag)})"
            return f"[{label}]({page})"
        return m.group(0)
    text = re.sub(r"\[([^\]]*)\]\(([^)]+)\)", repl, text)
    # images ![alt](../x) handled by the ../ rule above since md image also matches? ensure:
    text = re.sub(r"!\[([^\]]*)\]\(\.\./([^)]+)\)", rf"![\1]({PAGES_BASE}/\2)", text)
    return text

def static_bench():
    try:
        d = json.loads((REPO / "docs/progress.json").read_text())
    except Exception:
        return "_Live bench table: see [Bench status]({}/wiki/status.html)._".format(PAGES_BASE)
    lab = {"bench": "Bench", "host": "Host", "planned": "Planned"}
    out = []
    note = d.get("_note", "")
    m = re.search(r"master (\w+) \(([\d-]+)\)", note)
    if m:
        out.append(f"_Graded from master `{m.group(1)}` on {m.group(2)}. Snapshot; the [live page]({PAGES_BASE}/wiki/status.html) reads the repo in real time._\n")
    for b in d.get("bars", []):
        out.append(f"#### {b.get('label','')}\n")
        out.append("| Item | State | Source |")
        out.append("| --- | --- | --- |")
        for i in b.get("items", []):
            out.append(f"| {i.get('name','')} | {lab.get(i.get('state'), i.get('state',''))} | {i.get('source','')} |")
        out.append("")
    return "\n".join(out)

WIKI.mkdir(parents=True, exist_ok=True)
count = 0
for slug in SLUGS:
    soup = BeautifulSoup((SRC / f"{slug}.html").read_text(), "html.parser")
    main = soup.find("main")
    h1 = main.find("h1")
    title = h1.get_text(strip=True) if h1 else slug
    lede = ""
    if h1:
        p = h1.find_next("p")
        if p: lede = md(str(p)).strip()
        hero = main.select_one(".page-hero")
        if hero: hero.decompose()
    main = preprocess(main, slug)
    body = md(str(main))
    if slug == "status":
        body = re.sub(r"Loading…|This table loads from.*?without JavaScript\.", "", body)
        body += "\n\n" + static_bench()
    doc = f"# {title}\n\n"
    if lede:
        doc += lede + "\n\n"
    doc += body
    doc = rewrite_links(doc)
    doc = re.sub(r"\n{3,}", "\n\n", doc).strip() + "\n"
    (WIKI / f"{wiki_name(slug)}.md").write_text(doc)
    count += 1

# sidebar links internal wiki pages
def side():
    L = lambda s, t: f"- [{t}]({wiki_name(s)})"
    groups = [
        ("Products", [("hub", "Cardputer hub"), ("trident", "TRIDENT C5"), ("godzilla", "GODZILLA")]),
        ("Use it", [("start", "Getting started"), ("nodes", "Nodes & link"), ("troubleshooting", "Troubleshooting"), ("glossary", "Glossary"), ("safety", "Safety")]),
        ("Menu reference", [("menu", "All 154 tools"), ("menu-wifi", "WiFi"), ("menu-ble", "BLE"), ("menu-ir", "IR"), ("menu-net", "Network"), ("menu-radio", "Radio"), ("menu-nodes", "Nodes"), ("menu-feather", "Feather"), ("menu-tools", "Tools"), ("menu-mesh", "Mesh"), ("menu-system", "System"), ("menu-other", "Top-level")]),
        ("Build it", [("build", "Build"), ("architecture", "Architecture"), ("protocol", "Protocol"), ("boards", "Add a board"), ("contribute", "Contributing")]),
        ("Reference", [("coverage", "Coverage matrix"), ("status", "Bench status")]),
    ]
    out = ["### POSEIDON Advanced", "", "- [[Home]]", ""]
    for name, items in groups:
        out.append(f"**{name}**")
        out += [L(s, t) for s, t in items]
        out.append("")
    out.append("---")
    out.append("[Repo](https://github.com/wilcox101-maker/poseidon_adv) · "
               "[Full site](https://wilcox101-maker.github.io/poseidon_adv/wiki/) · "
               "[Issues](https://github.com/wilcox101-maker/poseidon_adv/issues)")
    return "\n".join(out) + "\n"
(WIKI / "_Sidebar.md").write_text(side())
(WIKI / "_Footer.md").write_text(
    "_This Wiki mirrors the project-site wiki, generated from the repo source so the two stay in sync. "
    "Also at [wilcox101-maker.github.io/poseidon_adv/wiki](https://wilcox101-maker.github.io/poseidon_adv/wiki/). "
    "Fork of [Evil0ctopus/poseidon_adv](https://github.com/Evil0ctopus/poseidon_adv)._\n")

print(f"wrote {count} pages + _Sidebar + _Footer to {WIKI}")
