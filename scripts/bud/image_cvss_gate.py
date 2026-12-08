#!/usr/bin/env python3
"""CVSS gate for one scanned image: does any finding score at or above the threshold?

Copied from BudEcosystem/bud-runtime scripts/image_cvss_gate.py (e54c27c2e, used there by
.github/workflows/image-scan-nightly-cvss.yml) so the fork's images pass the same bar as Bud's
service images. Used here by .github/workflows/bud-images.yml before an image is pushed. Reads
one Trivy JSON report and writes a Markdown report (the job summary).

A finding's score is the HIGHEST CVSS base score any source in Trivy's DB gives it (NVD,
GHSA, Red Hat, the distro, ...), v4.0 or v3.x, falling back to v2 only when there is neither.
Vendor severity is ignored: a Debian "low" that NVD scores 7.5 counts as 7.5. That mirrors
repository firewalls such as Sonatype Nexus, which quarantine on their own CVSS rating
regardless of the distro's view, so this is the closest early warning we can run ourselves.
It is not a reproduction of Nexus: Sonatype scores from its own data, which can be higher.

The image FAILS when it
  - has a finding scoring >= --threshold (fixed version or not: Nexus does not care), or
  - has a finding no source scores at all, when the vendor severity is HIGH or CRITICAL
    (an unscored finding could score anything; LOW/MEDIUM unscored ones are listed, not gated), or
  - could not be scanned (--missing).

Exit code: 0 = pass, 1 = fail, 2 = bad invocation.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


# GitHub caps an issue body at 65536 characters.
MAX_BODY = 60000
MAX_ROWS = 150
MAX_PACKAGES = 60
GATED_UNSCORED = {"HIGH", "CRITICAL"}


def score(v: dict) -> tuple[float | None, str]:
    """Highest v4/v3 base score across sources (v2 only if neither exists), and its source."""
    best: tuple[float | None, str] = (None, "")
    v2: tuple[float | None, str] = (None, "")
    for src, c in (v.get("CVSS") or {}).items():
        for key in ("V40Score", "V3Score"):
            s = c.get(key)
            if s and (best[0] is None or s > best[0]):
                best = (float(s), src)
        s = c.get("V2Score")
        if s and (v2[0] is None or s > v2[0]):
            v2 = (float(s), f"{src} v2")
    return best if best[0] is not None else v2


def analyse(report: dict, threshold: float) -> dict:
    """Deduplicated findings split into gated (fail the image) and the rest."""
    seen: dict[tuple, dict] = {}
    for result in report.get("Results") or []:
        for v in result.get("Vulnerabilities") or []:
            key = (
                v.get("VulnerabilityID"),
                v.get("PkgName"),
                v.get("InstalledVersion"),
            )
            s, src = score(v)
            row = {
                "id": v.get("VulnerabilityID", ""),
                "url": v.get("PrimaryURL") or "",
                "score": s,
                "source": src,
                "severity": v.get("Severity", "UNKNOWN"),
                "pkg": v.get("PkgName", ""),
                "installed": v.get("InstalledVersion", ""),
                "fixed": v.get("FixedVersion") or "",
                "where": result.get("Target", ""),
            }
            if key not in seen:
                seen[key] = row
            else:  # same package seen in two targets: keep one row, list both places
                prev = seen[key]
                if row["where"] not in prev["where"].split(", "):
                    prev["where"] += ", " + row["where"]
    rows = list(seen.values())
    suppressed = []
    for result in report.get("Results") or []:
        for m in result.get("ExperimentalModifiedFindings") or []:
            v = m.get("Finding") or {}
            if m.get("Type") != "vulnerability" or not v:
                continue
            s, src = score(v)
            suppressed.append(
                {
                    "id": v.get("VulnerabilityID", ""),
                    "pkg": v.get("PkgName", ""),
                    "score": s,
                    "status": m.get("Status", ""),
                    "statement": m.get("Statement", ""),
                }
            )
    over = [r for r in rows if r["score"] is not None and r["score"] >= threshold]
    unscored = [r for r in rows if r["score"] is None]
    gated_unscored = [r for r in unscored if r["severity"] in GATED_UNSCORED]
    meta = report.get("Metadata") or {}
    os_ = meta.get("OS") or {}
    return {
        "total": len(rows),
        "over": sorted(over, key=lambda r: (-r["score"], r["pkg"], r["id"])),
        "gated_unscored": sorted(gated_unscored, key=lambda r: (r["pkg"], r["id"])),
        "other_unscored": len(unscored) - len(gated_unscored),
        "fixable": sum(1 for r in over + gated_unscored if r["fixed"]),
        "digest": (meta.get("RepoDigests") or ["n/a"])[0],
        "os": " ".join(x for x in (os_.get("Family"), os_.get("Name")) if x) or "n/a",
        "eosl": bool(os_.get("EOSL")),
        "trivy": (report.get("Trivy") or {}).get("Version", ""),
        "created": report.get("CreatedAt", ""),
        "suppressed": sorted(suppressed, key=lambda r: (r["id"], r["pkg"])),
    }


def failed(a: dict | None) -> bool:
    return a is None or bool(a["over"] or a["gated_unscored"])


def _table(rows: list[dict]) -> list[str]:
    out = [
        "| CVSS | Source | ID | Severity | Package | Installed | Fixed in | Where |",
        "|---:|---|---|---|---|---|---|---|",
    ]
    for r in rows[:MAX_ROWS]:
        vid = f"[{r['id']}]({r['url']})" if r["url"] else r["id"]
        sc = "—" if r["score"] is None else f"{r['score']:.1f}"
        out.append(
            f"| {sc} | {r['source'] or '—'} | {vid} | {r['severity']} | {r['pkg']} | {r['installed']} "
            f"| {r['fixed'] or '—'} | {r['where']} |"
        )
    if len(rows) > MAX_ROWS:
        out.append(
            f"| | | …and {len(rows) - MAX_ROWS} more, see the run's job log | | | | | |"
        )
    return out


def _packages(rows: list[dict]) -> list[str]:
    """One row per package: what to upgrade, ordered by its worst finding, then by count."""
    by: dict[str, dict] = {}
    for r in rows:
        p = by.setdefault(
            r["pkg"], {"n": 0, "top": None, "installed": set(), "fixed": 0}
        )
        p["n"] += 1
        p["installed"].add(r["installed"])
        p["fixed"] += bool(r["fixed"])
        if r["score"] is not None and (p["top"] is None or r["score"] > p["top"]):
            p["top"] = r["score"]
    order = sorted(
        by.items(), key=lambda kv: (-(kv[1]["top"] or 10.1), -kv[1]["n"], kv[0])
    )
    out = [
        "| Package | Installed | Findings | Highest CVSS | With a fix |",
        "|---|---|---:|---:|---:|",
    ]
    for name, p in order[:MAX_PACKAGES]:
        top = "unscored" if p["top"] is None else f"{p['top']:.1f}"
        out.append(
            f"| {name} | {', '.join(sorted(p['installed']))} | {p['n']} | {top} | {p['fixed']} |"
        )
    if len(order) > MAX_PACKAGES:
        out.append(f"| …and {len(order) - MAX_PACKAGES} more packages | | | | |")
    return out


def render(
    a: dict | None, ref: str, platform: str, threshold: float, run_url: str
) -> str:
    head = f"CVSS scan of `{ref}` ({platform})"
    if a is None:
        return (
            f"{head}: **could not be scanned.**\n\nThe tag may not exist, or the registry or the "
            f"vulnerability DB was unreachable. See the `Scan` step of the run: {run_url}\n"
        )
    n = len(a["over"]) + len(a["gated_unscored"])
    verdict = (
        f"**{n} finding{'s' if n != 1 else ''} to fix** ({a['fixable']} with a fixed version available)."
        if n
        else f"**passes**: nothing scores {threshold:.1f} or above."
    )
    lines = [
        f"{head}: {verdict}",
        "",
        f"- Digest `{a['digest']}`",
        f"- OS {a['os']}" + (" ⚠️ **end of support**" if a["eosl"] else ""),
        f"- Trivy {a['trivy'] or 'n/a'}, scanned {a['created'] or 'n/a'}; {a['total']} findings in all",
        f"- Run: {run_url}",
        "",
        f"A finding counts at the **highest** CVSS base score any source gives it (v4/v3, v2 only if "
        f"neither), whatever the vendor severity, and fails at **{threshold:.1f}** or above whether or not "
        f"a fix exists. That is how Sonatype Nexus quarantines an image, though Nexus scores from its own "
        f"data and can rate a finding higher than any source here.",
    ]
    if n:
        lines += ["", "### By package", ""] + _packages(a["over"] + a["gated_unscored"])
    if a["over"]:
        lines += ["", f"### CVSS ≥ {threshold:.1f}", ""] + _table(a["over"])
    if a["gated_unscored"]:
        lines += [
            "",
            "### No CVSS score, vendor severity HIGH or CRITICAL",
            "",
            "No source scores these yet, so they could land at any score.",
            "",
        ] + _table(a["gated_unscored"])
    if a["suppressed"]:
        lines += [
            "",
            "### Suppressed by VEX",
            "",
            "Not gated: a VEX statement (docker/bud/sdcpp.openvex.json) records why each does not apply.",
            "",
            "| CVSS | ID | Package | Status | Justification |",
            "|---:|---|---|---|---|",
        ]
        for r in a["suppressed"]:
            sc = "—" if r["score"] is None else f"{r['score']:.1f}"
            lines.append(f"| {sc} | {r['id']} | {r['pkg']} | {r['status']} | {r['statement']} |")
    if a["other_unscored"]:
        lines += [
            "",
            f"_{a['other_unscored']} further unscored findings are LOW/MEDIUM and are not gated._",
        ]
    body = "\n".join(lines) + "\n"
    if len(body) > MAX_BODY:
        cut = body[:MAX_BODY].rsplit("\n", 1)[0]
        body = (
            cut
            + "\n\n_Truncated to fit the issue size limit; the full list is in the run's job log._\n"
        )
    return body


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    src = p.add_mutually_exclusive_group(required=True)
    src.add_argument("--report", type=Path, help="Trivy JSON report for the image")
    src.add_argument(
        "--missing", action="store_true", help="The image could not be scanned"
    )
    p.add_argument("--image", required=True, help="image:tag that was scanned")
    p.add_argument("--platform", default="linux/amd64")
    p.add_argument("--threshold", type=float, default=7.0)
    p.add_argument("--run-url", required=True)
    p.add_argument(
        "--output", required=True, type=Path, help="Where to write the Markdown report"
    )
    args = p.parse_args(argv)
    if not 0 < args.threshold <= 10:
        print(f"threshold must be in (0, 10], got {args.threshold}", file=sys.stderr)
        return 2

    a = (
        None
        if args.missing
        else analyse(json.loads(args.report.read_text()), args.threshold)
    )
    if (
        a
    ):  # the full list, for the job log: the Markdown report is capped to fit an issue
        for r in a["over"] + a["gated_unscored"]:
            sc = "-" if r["score"] is None else f"{r['score']:.1f}"
            cols = (
                sc,
                r["source"] or "-",
                r["id"],
                r["severity"],
                r["pkg"],
                r["installed"],
                r["fixed"] or "-",
            )
            print("\t".join(cols))
    args.output.write_text(
        render(a, args.image, args.platform, args.threshold, args.run_url)
    )
    return 1 if failed(a) else 0


if __name__ == "__main__":
    sys.exit(main())
