# The Mac app

One command makes `iConsequence.app` for Macs with Apple silicon, signs it for this Mac and checks it. It has the same code and screens as the Windows app.

```sh
app/mac/make_app.sh          # Makes build/mac/iConsequence.app from the files as they are now
app/mac/make_app.sh --keep   # Saves a copy of the newest commit in ~/Applications/iConsequence Test Builds
```

- **Opening it:** double-click it on the Mac that built it. The signature is local and needs no Apple account, so another Mac will refuse a copy that was downloaded.
- **Kept copies** go into a folder named with the date and commit, with a list of what is in the build. They are built from a separate checkout, so changes that are not in the commit never get in. This takes a few minutes. An earlier copy is never replaced.
- **The icon** is made from `icon.svg` during the build.
