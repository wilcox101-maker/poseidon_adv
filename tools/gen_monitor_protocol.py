#!/usr/bin/env python3
"""Generate the protocol table embedded in docs/monitor/index.html.

The serial monitor decodes ESP-NOW message types, detection families and
capability bits. Those numbers are wire state defined in two headers that must
agree byte for byte:

  c5_node/main/proto.h  (POSEI_*  — the C5/Godzilla side, canonical names)
  src/c5_cmd.h          (C5_*     — the Cardputer hub side)

This script reads both, fails if any number differs between them, and writes
the table as JSON between the GENERATED PROTOCOL markers in the monitor page,
so the page cannot drift from the firmware.

  python3 tools/gen_monitor_protocol.py          # rewrite the table
  python3 tools/gen_monitor_protocol.py --check  # CI: fail if out of date

Python 3 standard library only.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROTO_H = ROOT / "c5_node" / "main" / "proto.h"
HUB_H = ROOT / "src" / "c5_cmd.h"
PAGE = ROOT / "docs" / "monitor" / "index.html"
BEGIN = "/* BEGIN GENERATED PROTOCOL (tools/gen_monitor_protocol.py) */"
END = "/* END GENERATED PROTOCOL */"


def enum_entries(text, prefix):
    """{value: (name, comment)} for `PREFIX_NAME = N, /* comment */` lines."""
    out = {}
    pat = re.compile(r"^[ \t]*" + prefix + r"(\w+)[ \t]*=[ \t]*(0x[0-9A-Fa-f]+|\d+)u?[ \t]*,?[ \t]*(?:/\*[ \t]*(.*?)[ \t]*\*/)?",
                     re.M)
    for m in pat.finditer(text):
        name, val, comment = m.group(1), int(m.group(2), 0), (m.group(3) or "").strip()
        if val in out:
            raise SystemExit(f"duplicate value {val} for {prefix}{name}")
        out[val] = (name, comment)
    return out


def define(text, name):
    m = re.search(r"^#define[ \t]+" + name + r"[ \t]+(0x[0-9A-Fa-f]+|\d+)u?[ \t]*(?:/\*[ \t]*(.*?)[ \t]*\*/)?", text, re.M)
    if not m:
        raise SystemExit(f"{name} not found")
    return int(m.group(1), 0), (m.group(2) or "").strip()


def direction(t):
    if t == 1:
        return "broadcast"
    if 10 <= t <= 29:
        return "hub→node"
    if 40 <= t <= 49:
        return "node→hub"
    if 60 <= t <= 69:
        return "detect-node→hub"
    return "?"


def kind(t):
    if t == 1:
        return "yohoho"
    if 10 <= t <= 29:
        return "cmd"
    if 40 <= t <= 49:
        return "resp"
    if 60 <= t <= 69:
        return "det"
    return "other"


def build():
    proto = PROTO_H.read_text(encoding="utf-8")
    hub = HUB_H.read_text(encoding="utf-8")
    errors = []

    for a, b in (("POSEI_MAGIC", "C5_MAGIC"), ("POSEI_VERSION", "C5_VERSION")):
        if define(proto, a)[0] != define(hub, b)[0]:
            errors.append(f"{a} != {b}")

    tables = {}
    for key, pp, hp in (("types", "POSEI_TYPE_", "C5_TYPE_"),
                        ("families", "POSEI_DET_FAM_", "C5_DET_FAM_")):
        p, h = enum_entries(proto, pp), enum_entries(hub, hp)
        if set(p) != set(h):
            errors.append(f"{key}: values differ between headers: "
                          f"proto.h only {sorted(set(p) - set(h))}, c5_cmd.h only {sorted(set(h) - set(p))}")
        rows = {}
        for v in sorted(p):
            name, comment = p[v]
            row = {"name": name}
            if comment:
                row["note"] = comment
            if v in h and h[v][0] != name:
                row["hub_name"] = h[v][0]
            if key == "types":
                row["dir"] = direction(v)
                row["kind"] = kind(v)
            rows[str(v)] = row
        tables[key] = rows

    caps = {}
    for m in re.finditer(r"^#define[ \t]+POSEI_CAP_(\w+)[ \t]+(0x[0-9A-Fa-f]+)u?[ \t]*(?:/\*[ \t]*(.*?)[ \t]*\*/)?", proto, re.M):
        caps[m.group(1)] = {"bit": int(m.group(2), 16), "note": (m.group(3) or "").strip()}
    tables["caps"] = caps

    hub_roles = {}
    for m in re.finditer(r"^#define\s+C5_ROLE_(\w+)\s+(\d+)", hub, re.M):
        hub_roles[m.group(2)] = m.group(1)
    tables["roles"] = hub_roles

    if errors:
        raise SystemExit("protocol headers disagree:\n  " + "\n  ".join(errors))

    return {
        "magic": define(proto, "POSEI_MAGIC")[0],
        "version": define(proto, "POSEI_VERSION")[0],
        "header_bytes": 10,
        "payload_max": define(proto, "POSEI_PAYLOAD_MAX")[0],
        "sources": ["c5_node/main/proto.h", "src/c5_cmd.h"],
        **tables,
    }


def render(table):
    body = json.dumps(table, indent=1, ensure_ascii=False, sort_keys=False)
    return f"{BEGIN}\nconst PROTO = {body};\n{END}"


def main():
    check = "--check" in sys.argv[1:]
    page = PAGE.read_text(encoding="utf-8")
    i, j = page.find(BEGIN), page.find(END)
    if i < 0 or j < 0:
        raise SystemExit(f"markers not found in {PAGE}")
    new = page[:i] + render(build()) + page[j + len(END):]
    if new == page:
        print("monitor protocol table up to date")
        return 0
    if check:
        print("docs/monitor/index.html protocol table is stale: run python3 tools/gen_monitor_protocol.py")
        return 1
    PAGE.write_text(new, encoding="utf-8", newline="\n")
    print("monitor protocol table rewritten")
    return 0


if __name__ == "__main__":
    sys.exit(main())
