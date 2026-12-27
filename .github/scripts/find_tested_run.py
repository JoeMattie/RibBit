#!/usr/bin/env python3
"""Looks for a green Windows run that tested exactly the files of a release, so that it need not test them again.

  find_tested_run.py <owner/repository> <tree>

Git gives the same files the same tree, whatever their commit is. GitHub's list of runs names only the commit. So
build.yml notes the tree that it built and tested in a file called Tested-<tree>, and this looks for that file. It takes
a run on main and one that somebody started by hand, on whatever branch.

It prints what it found, for the page of the run. Only for a run that it accepts, it also writes tested_in=<link> to
the file in GITHUB_OUTPUT. In every other case, also when GitHub does not answer, the release tests everything itself.
"""

import io
import json
import os
import subprocess
import sys
import zipfile

WORKFLOW = ".github/workflows/build.yml"
PARTS = {"Build", "Tests 1 of 3", "Tests 2 of 3", "Tests 3 of 3", "Windows"}


class Unclear(Exception):
    """Why a run does not count."""


def ask_github(path):
    return subprocess.run(["gh", "api", path], check=True, capture_output=True, timeout=30).stdout


def expect(is_so, otherwise):
    if not is_so:
        raise Unclear(otherwise)


def accept(run, jobs, note, tree):
    expect(run["path"] == WORKFLOW, f"it is a run of {run['path']}")
    expect(run["head_repository"]["id"] == run["repository"]["id"], "it is from a fork")
    expect((run["status"], run["conclusion"]) == ("completed", "success"), f"it ended with {run['conclusion']}")
    results = {job["name"]: job["conclusion"] for job in jobs["jobs"]}
    expect(PARTS <= set(results), f"it has no part called {', '.join(sorted(PARTS - set(results)))}")
    expect(set(results.values()) == {"success"}, "not every part was a success")
    # A run for a pull request built a merge that is on no branch.
    expect(note["commit"] == run["head_sha"], f"it built {note['commit']}, but GitHub names {run['head_sha']}")
    expect(note["tree"] == tree, f"it built the tree {note['tree']}")
    expect(note["tests"] > 0, "it ran no test")


def find(repository, tree, ask):
    """The first run that counts, as (link, commit, number of tests), and why the others do not."""
    api = f"repos/{repository}/actions"
    reasons = []
    for file in json.loads(ask(f"{api}/artifacts?name=Tested-{tree}&per_page=100"))["artifacts"]:
        number = file["workflow_run"]["id"]
        try:
            run = json.loads(ask(f"{api}/runs/{number}"))
            jobs = json.loads(ask(f"{api}/runs/{number}/jobs?per_page=100"))
            with zipfile.ZipFile(io.BytesIO(ask(f"{api}/artifacts/{file['id']}/zip"))) as packed:
                note = json.loads(packed.read("tested.json"))
            accept(run, jobs, note, tree)
            return (run["html_url"], note["commit"], note["tests"]), reasons
        except Unclear as reason:
            reasons.append(f"Run {number} does not count: {reason}.")
    return None, reasons


def main(repository, tree):
    try:
        found, reasons = find(repository, tree, ask_github)
    except Exception as problem:  # Whatever it is, the answer is to test.
        found, reasons = None, [f"The search failed: {type(problem).__name__}: {problem}"]
    for reason in reasons:
        print(f"- {reason}")
    if not found:
        print(f"\nNo green Windows run of the tree {tree} was found, so this run tests everything.")
        return
    link, commit, tests = found
    print(f"\n**The tests are left out here.** All {tests} ran in {link}, which built the same files: "
          f"commit {commit}, tree {tree}.")
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        output.write(f"tested_in={link}\n")


if __name__ == "__main__":
    main(*sys.argv[1:]) if len(sys.argv) == 3 else sys.exit(__doc__)
