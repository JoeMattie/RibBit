#!/usr/bin/env python3
"""Signs the Mac app of a release and has Apple check it, so that other Macs open it after a download.

  ICONSEQUENCE_NOTARY_PROFILE=<name> sign_app.py <RibBit.app> <version> <commit>

It never holds a release. When something is missing, goes wrong or takes too long, the app stays exactly as it
was, and one line says why. That is why all of this happens to a copy, which takes the place of the app at the end.

It needs a certificate "Developer ID Application" in the keychain, and a login for Apple's check that was stored
there with "xcrun notarytool store-credentials <name>". Both stay there. The name of their owner and the number of
the team are cut out of everything that is printed.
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
REPOSITORY = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY / "app/standalone"))
import check_app  # noqa: E402

PROFILE = "ICONSEQUENCE_NOTARY_PROFILE"
CERTIFICATE = "Developer ID Application"

# Seconds.
STEP_LIMIT = 60
SIGNATURE_LIMIT = 300  # macOS may ask the owner of the Mac for a password, and nobody else may answer.
APPLE_LIMIT = 900


class KeepLocalSignature(Exception):
    """Says why."""


def without_owner(text):
    text = re.sub(r"(Developer ID \w+|Apple \w+): .*?\(\w{10}\)", r"\1", text)
    text = re.sub(r"\b([A-Z0-9]{10}|[A-F0-9]{40})\b", "...", text)
    return re.sub(r"\S+@\S+", "...", text)


def run(step, *command, limit=STEP_LIMIT):
    try:
        ended = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=limit)
    except subprocess.TimeoutExpired:
        raise KeepLocalSignature(f"{step} took longer than {limit} seconds") from None
    if ended.returncode != 0:
        raise KeepLocalSignature(f"{step} failed. {' '.join((ended.stdout + ended.stderr).split())}")
    return ended


def check_build(app, version, commit):
    try:
        check_app.check_build(check_app.read_build_info(app / "Contents/MacOS/RibBit"), commit, version)
    except SystemExit as stopped:
        raise KeepLocalSignature(stopped) from None


def check_commit_is_on_main(commit):
    def git(step, *command):
        return run(step, "git", "-C", str(REPOSITORY), *command).stdout

    # In a copy of a copy, main can be anything.
    if "github.com" not in git("Looking up where main is", "remote", "get-url", "origin"):
        raise KeepLocalSignature(f"{REPOSITORY} does not get its main from GitHub")
    git("Getting main from GitHub", "fetch", "--quiet", "origin", "+refs/heads/main:refs/remotes/origin/main")
    if not git("Looking for the commit", "branch", "--remotes", "--list", "origin/main", "--contains", commit):
        raise KeepLocalSignature(f"commit {commit} is not on main")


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
    check_build(app, version, commit)
    check_commit_is_on_main(commit)
    certificate = find_certificate()
    if not os.environ.get(PROFILE):
        raise KeepLocalSignature(f"{PROFILE} does not name the login for Apple's check")
    login = ["--keychain-profile", os.environ[PROFILE]]
    # Without a login there is no need to bother anyone for the signature.
    run("Logging in for Apple's check", "xcrun", "notarytool", "history", *login)

    with tempfile.TemporaryDirectory(prefix=".signing.", dir=app.parent) as folder:
        signed = Path(folder, app.name)
        copytree(app, signed, symlinks=True)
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
                 " ".join(without_owner(str(reason)).split()))
    print("Signed for other Macs, and checked by Apple.")


if __name__ == "__main__":
    main()
