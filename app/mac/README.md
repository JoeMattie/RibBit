# The Mac app

One command makes `RibBit.app` for Macs with Apple silicon, signs it for this Mac and checks it. It has the same code and screens as the Windows app.

```sh
app/mac/make_app.sh                          # Makes build/mac/RibBit.app from the files as they are now
app/mac/make_app.sh --keep [commit]          # Saves a copy of this commit, or of the newest one
app/mac/make_app.sh --release 0.1.0-test.2   # Adds the Mac app to this release on GitHub
```

- **Opening it:** double-click the app on the Mac that built it. Local copies use a local ad hoc signature and need no Apple account. A release app is signed with a Developer ID and checked by Apple; a copy downloaded from the release page has not been opened yet, so the Mac zip is [not for testers yet](../../docs/test-builds.md#why-the-mac-zip-is-not-for-testers-yet).
- **Kept copies** each go into a new folder in `~/Applications/RibBit Test Builds`, named with the date and commit, with a picture and a list of what is in it. They are built from a separate checkout, so changes that are not in the commit never get in. This takes a few minutes. An earlier copy is never replaced.
- **For a release,** the script does the same with the commit of that release, and names the copy with the version. [Builds for testers](../../docs/test-builds.md) has all the steps.
- **The icon** comes from [`app/logo`](../logo/README.md). It has a plain tile of its own, because macOS puts a grey one behind an icon that has none.
