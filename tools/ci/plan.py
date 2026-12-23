"""Read from a commit message what the Windows run shall do.

    [ci: all]                   everything
    [ci: build]                 only build
    [ci: unit, snapshot]        these checks (names below)

Without a mark: build and the checks of DEFAULT. Prints lines for GITHUB_OUTPUT.
"""
from __future__ import annotations

import json
import re
import sys

# check -> into how many jobs it is split
CHECKS = {"unit": 1, "integration": 2, "reference": 4, "snapshot": 1, "images": 1, "writers": 1}
DEFAULT = ("unit", "snapshot")


def plan(message: str) -> dict[str, str]:
    mark = re.search(r"\[ci:([^\]]*)\]", message, re.I)
    names = [n.strip().lower() for n in mark.group(1).split(",") if n.strip()] if mark else list(DEFAULT)
    if names == ["all"]:
        names = list(CHECKS)
    elif names == ["build"]:
        names = []
    elif not names or set(names) - set(CHECKS):
        raise SystemExit(f"unknown check in the commit message: {names}; known: all, build, {', '.join(CHECKS)}")
    jobs = [{"check": n, "part": part, "parts": CHECKS[n]} for n in CHECKS if n in names for part in range(1, CHECKS[n] + 1)]
    return {"jobs": json.dumps(jobs)}


if __name__ == "__main__":
    for key, value in plan(sys.stdin.read()).items():
        print(f"{key}={value}")
