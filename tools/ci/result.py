"""Wait for the Windows run of a pushed commit and fetch its result.

    python tools/ci/result.py [--commit <commit>] [--branch <branch>] [--wait <minutes>] [--out <folder>]

The run pushes its result to the branch ci-results/<branch> (.github/workflows/lumiviz-windows.yml). This script asks
for it once a minute, unpacks it into --out (default out/ci_result, not tracked) and prints RESULT.txt.

Exit 0 = everything as in the reference, 2 = the run found differences or failed,
     4 = not finished yet: call it again, 5 = there is no run for this commit.
"""
from __future__ import annotations

import argparse
import io
import json
import re
import shutil
import subprocess
import sys
import tarfile
import time
import urllib.error
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def git(*arguments: str) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run(["git", *arguments], cwd=REPO, capture_output=True)


def text(*arguments: str) -> str:
    done = git(*arguments)
    if done.returncode:
        raise SystemExit(f"git {' '.join(arguments)}: {done.stderr.decode('utf-8', 'replace').strip()}")
    return done.stdout.decode("utf-8").strip()


def run_of(commit: str) -> dict | None:
    """The newest run for the commit as GitHub knows it, {} when GitHub does not answer."""
    where = re.search(r"([\w.-]+/[\w.-]+?)(?:\.git)?/?$", text("remote", "get-url", "origin"))
    try:
        with urllib.request.urlopen(f"https://api.github.com/repos/{where.group(1)}/actions/runs?head_sha={commit}", timeout=30) as answer:
            runs = json.load(answer)["workflow_runs"]
    except (OSError, urllib.error.URLError, ValueError, KeyError, AttributeError):
        return {}
    return runs[0] if runs else None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--commit", default="HEAD")
    ap.add_argument("--branch", default="")
    ap.add_argument("--wait", type=float, default=0, help="minutes")
    ap.add_argument("--out", type=Path, default=REPO / "out" / "ci_result")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    commit = text("rev-parse", a.commit)
    branch = a.branch or text("rev-parse", "--abbrev-ref", "HEAD")
    end, ended = time.time() + 60 * a.wait, False
    while True:
        fetched = git("fetch", "-q", "origin", f"+refs/heads/ci-results/{branch}:refs/remotes/origin/ci-results/{branch}")
        if fetched.returncode == 0:
            ref = f"refs/remotes/origin/ci-results/{branch}"
            result = text("show", f"{ref}:RESULT.txt")
            if result.startswith(f"commit {commit}"):
                break
        if time.time() >= end:
            run = run_of(commit)
            if run is None:
                print(f"no run for {commit[:8]}: is it pushed as the last commit, and is its message free of the mark that skips a run?")
                return 5
            if run.get("status") == "completed" and not ended:
                ended = True         # it may have finished between the two questions: look at the branch once more
                continue
            print(f"no result yet: {commit[:8]} {run.get('status', 'GitHub does not answer')} {run.get('conclusion') or ''} {run.get('html_url', '')}")
            # Ended without a result: cancelled by a newer push, broken down, or replaced by the result of a later run.
            return 2 if run.get("status") == "completed" else 4
        time.sleep(min(60, max(1, end - time.time())))
    if a.out.exists():
        shutil.rmtree(a.out)
    a.out.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(git("archive", ref).stdout)) as archive:
        archive.extractall(a.out, filter="data")
    print(result)
    parts = dict(re.findall(r"(\w+)=(\w+)", result.splitlines()[2]))
    return 0 if parts and set(parts.values()) <= {"success", "skipped"} else 2


if __name__ == "__main__":
    sys.exit(main())
