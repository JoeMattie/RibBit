#!/usr/bin/env python3
"""Signs the Mac app of a release and has Apple check it, so that other Macs open it after a download.

  ICONSEQUENCE_NOTARY_PROFILE=<name> sign_app.py <RibBit.app> <version> <commit>

It never holds a release. When something is missing, goes wrong or takes too long, the app stays exactly as it
was, and one line says why. That is why all of this happens to a copy, which takes the place of the app at the end.

Only an app gets the signature that lies in the checkout that it was made from, has not changed since, and comes from
a commit that GitHub has on main of our repository.

It needs a certificate "Developer ID Application" in the keychain, and a login for Apple's check that was stored
there with "xcrun notarytool store-credentials <name>". Both stay there. The name of their owner and the number of
the team, the login name and the home directory are cut out of failure messages.
"""

import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from shutil import copytree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "standalone"))
import check_app  # noqa: E402

PROFILE = "ICONSEQUENCE_NOTARY_PROFILE"
CERTIFICATE = "Developer ID Application"
# No setting, variable or option may change this, and what a checkout calls "origin" or "main" does not count.
OUR_REPOSITORY = "JoeMattie/RibBit"

# Seconds.
STEP_LIMIT = 60
SIGNATURE_LIMIT = 300  # macOS may ask the owner of the Mac for a password, and nobody else may answer.
APPLE_LIMIT = 900


class KeepLocalSignature(Exception):
    """Says why."""


def without_owner(text):
    text = " ".join(text.split())
    home = " ".join(str(Path.home()).split())
    text = text.replace(home, "~")
    text = re.sub(r"(Developer ID \w+|Apple \w+): .*?\(\w{10}\)", r"\1", text)
    text = re.sub(r"\b([A-Z0-9]{10}|[A-F0-9]{40})\b", "...", text)
    text = re.sub(r"\S+@\S+", "...", text)
    profile = " ".join(os.environ.get(PROFILE, "").split())
    return text.replace(profile, "...") if profile else text


def run(step, *command, limit=STEP_LIMIT):
    try:
        ended = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=limit)
    except subprocess.TimeoutExpired:
        raise KeepLocalSignature(f"{step} took longer than {limit} seconds") from None
    if ended.returncode != 0:
        raise KeepLocalSignature(f"{step} failed. {ended.stdout} {ended.stderr}")
    return ended


def check_build(app, version, commit):
    try:
        check_app.check_build(check_app.read_build_info(app / "Contents/MacOS/RibBit"), commit, version)
    except SystemExit as stopped:
        raise KeepLocalSignature(stopped) from None


def check_source(app, version, commit, checkout):
    """The app names its commit itself, so its seal and the files that it was made from have to agree with that."""
    run("Looking for changes in the app", "codesign", "--verify", "--strict", "--deep", str(app))
    check_build(app, version, commit)
    made_from = run("Looking up the source", "git", "-C", str(checkout), "rev-parse", "HEAD").stdout.strip()
    if made_from != commit:
        raise KeepLocalSignature(f"the app says commit {commit}, but it lies in a checkout of {made_from}")
    if run("Looking for changes in the source", "git", "-C", str(checkout), "status", "--porcelain").stdout:
        raise KeepLocalSignature("the source of the app has changes that are not in the commit")


def check_commit_is_on_main(commit):
    if not re.fullmatch("[0-9a-f]{40}", commit):
        raise KeepLocalSignature(f"'{commit}' is not a whole commit name")
    place = f"repos/{OUR_REPOSITORY}/compare/refs/heads/main...{commit}"
    answer = run("Asking GitHub for the commit", "gh", "api", "--hostname", "github.com", place, "--jq", ".status")
    # Seen from main. Every commit that is not there has something of its own.
    if answer.stdout.strip() not in ("behind", "identical"):
        raise KeepLocalSignature(f"GitHub does not have commit {commit} on main of {OUR_REPOSITORY}")


def find_certificate():
    listed = run("Looking for the certificate", "security", "find-identity", "-v", "-p", "codesigning").stdout
    found = re.search(rf'\b([A-F0-9]{{40}}) "{CERTIFICATE}: ', listed)
    if not found:
        raise KeepLocalSignature(f"there is no valid certificate '{CERTIFICATE}' in the keychain")
    return found[1]


def run_notarytool(step, *command, limit=STEP_LIMIT):
    said = run(step, "xcrun", "notarytool", *command, limit=limit).stdout
    try:
        return json.loads(said)
    except ValueError:
        raise KeepLocalSignature(f"{step} gave an answer that cannot be read. {said}") from None


def ask_apple(app, login):
    archive = app.with_suffix(".zip")
    run("Packing the app for Apple", "ditto", "-c", "-k", "--keepParent", str(app), str(archive))
    answer = run_notarytool("Apple's check", "submit", str(archive), *login, "--wait", "--timeout", f"{APPLE_LIMIT}s",
                            "--output-format", "json", limit=APPLE_LIMIT + STEP_LIMIT)
    if answer.get("status") != "Accepted":
        report = run_notarytool("Getting Apple's reasons", "log", answer.get("id", ""), *login)
        reasons = "; ".join(issue["message"] for issue in report.get("issues") or [])
        raise KeepLocalSignature(f"Apple's check says {answer.get('status')}. {reasons}")


def sign(app, version, commit):
    with tempfile.TemporaryDirectory(prefix=".signing.", dir=app.parent) as folder:
        signed = Path(folder, app.name)
        copytree(app, signed, symlinks=True)  # First of all, so that nothing else is signed than what is checked.
        check_source(signed, version, commit, checkout=app.parent)
        check_commit_is_on_main(commit)
        certificate = find_certificate()
        if not os.environ.get(PROFILE):
            raise KeepLocalSignature(f"{PROFILE} does not name the login for Apple's check")
        login = ["--keychain-profile", os.environ[PROFILE]]
        # Without a login there is no need to bother anyone for the signature.
        run("Logging in for Apple's check", "xcrun", "notarytool", "history", *login)

        run("Signing", "codesign", "--force", "--sign", certificate, "--options", "runtime", "--timestamp", str(signed),
            limit=SIGNATURE_LIMIT)
        check_build(signed, version, commit)  # The signature forbids the app some things, so it has to start again.
        ask_apple(signed, login)
        run("Adding Apple's ticket", "xcrun", "stapler", "staple", str(signed))
        run("Checking Apple's ticket", "xcrun", "stapler", "validate", str(signed))
        verdict = run("Asking this Mac", "spctl", "--assess", "--type", "execute", "-vv", str(signed)).stderr
        if "source=Notarized Developer ID" not in verdict:
            raise KeepLocalSignature(f"this Mac does not see Apple's check. {verdict}")
        app.rename(Path(folder, "before.app"))
        signed.rename(app)


def main():
    if len(sys.argv) != 4:
        sys.exit("Use: sign_app.py <RibBit.app> <version> <commit>")
    app, version, commit = Path(sys.argv[1]).resolve(), *sys.argv[2:]
    try:
        sign(app, version, commit)
    except (KeepLocalSignature, OSError) as reason:
        sys.exit("NOT SIGNED FOR OTHER MACS. The app keeps its local signature: " +
                 without_owner(str(reason)))
    print("Signed for other Macs, and checked by Apple.")


if __name__ == "__main__":
    main()
