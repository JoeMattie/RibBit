# The Mac app

One command makes `iConsequence.app` for Macs with Apple silicon, signs it for this Mac and checks it. It has the same code and screens as the Windows app.

```sh
app/mac/make_app.sh                   # Makes build/mac/iConsequence.app from the files as they are now
app/mac/make_app.sh --keep [commit]   # Saves a copy of this commit, or of the newest one
```

- **Opening it:** double-click it on the Mac that built it. The signature is local and needs no Apple account, so another Mac will refuse a copy that was downloaded.
- **Kept copies** are for [testers](../../docs/test-builds.md). Each goes into a new folder in `~/Applications/iConsequence Test Builds`, named with the date and commit, with a picture and a list of what is in it. They are built from a separate checkout, so changes that are not in the commit never get in. This takes a few minutes. An earlier copy is never replaced.
- **The icon** is made from `icon.svg` during the build.
