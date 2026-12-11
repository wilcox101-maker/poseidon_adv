#!/usr/bin/env python3
"""Write sitemap.xml for the Pages site.

Lists every .html page under the site folder as a clean URL (index.html -> its
folder). Pages marked <meta name="robots" content="noindex"> are left out.
Run by the Pages workflow on the assembled _site; `--check` runs it on docs/
and fails if no page is found (CI guard).

    python3 tools/gen_sitemap.py --site _site
    python3 tools/gen_sitemap.py --check
"""
import argparse
import pathlib
import re
import sys
from xml.sax.saxutils import escape

BASE = "https://wilcox101-maker.github.io/poseidon_adv/"
NOINDEX = re.compile(r'<meta[^>]+name=["\']?robots["\']?[^>]+noindex', re.I)
SKIP_DIRS = {"bin", "assets", "screens", "audits", "plans", "proposals", "specs", "ui-review"}


def pages(site):
    for p in sorted(site.rglob("*.html")):
        rel = p.relative_to(site)
        if rel.parts[0] in SKIP_DIRS or NOINDEX.search(p.read_text(encoding="utf-8", errors="replace")):
            continue
        url = rel.as_posix()
        if url == "index.html":
            url = ""
        elif url.endswith("/index.html"):
            url = url[: -len("index.html")]
        yield BASE + url


def render(urls):
    rows = "".join(f"  <url><loc>{escape(u)}</loc></url>\n" for u in urls)
    return ('<?xml version="1.0" encoding="UTF-8"?>\n'
            '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
            f"{rows}</urlset>\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--site", default="docs")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    site = pathlib.Path(a.site)
    urls = list(pages(site))
    if not urls or BASE not in urls:
        sys.exit("gen_sitemap: no pages found (or no home page)")
    if a.check:
        print(f"gen_sitemap: {len(urls)} pages OK")
        return
    (site / "sitemap.xml").write_text(render(urls), encoding="utf-8")
    print(f"gen_sitemap: wrote {len(urls)} URLs to {site / 'sitemap.xml'}")


if __name__ == "__main__":
    main()
