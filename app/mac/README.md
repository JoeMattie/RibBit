# The Mac app

One command makes `iConsequence.app` for Macs with Apple silicon, signs it for this Mac and checks it. It has the same code and screens as the Windows app.

```sh
app/mac/make_app.sh          # Makes build/mac/iConsequence.app
app/mac/make_app.sh --keep   # Also keeps a copy in ~/Applications/iConsequence Test Builds
```

- **Opening it:** double-click it on the Mac that built it. The signature is local and needs no Apple account, so another Mac will refuse a copy that was downloaded.
- **Kept copies** go into a folder named with the date and commit, with a list of what is in the build. An earlier copy is never replaced.
- **The icon** is made from `icon.svg` during the build.
