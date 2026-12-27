# Builds for testers

A build for testers is a pre-release on [Releases](../../../releases), with one zip for Windows and one for Mac. Both are made from the same commit and carry the same version. You can cut one without touching any code.

## When to cut one

Every change that testers can see gets a release of its own, as soon as it is ready. No change waits for another.

- **The branch `next-release`** on our Mac can be released at any time. Only finished parts join it, one after the other, and `main` joins with them.
- **After each part,** what [AGENTS.md](../AGENTS.md#rules) asks for before a merge is done, and somebody who did not write the part uses the app briefly.
- **A part that takes longer to join** gets a branch of its own, and moves to `next-release` when it is ready.
- **Each commit to release** is pushed to a branch named after its version, such as `test-release/0.1.0-test.2`. That starts no hosted run. The number follows the order in which parts are ready.
- **With the commit** goes a text for testers: what is new, what to try, and what is known to be wrong. Use the words they see in the app.

## Cut a release

1. **Choose the commit.** This is the release candidate. It is on a branch on GitHub. Before a release, it needs two results for exactly the commit that ships: a full hosted Windows run, and the complete Mac test suite. A green run of **Mac tests** at GitHub counts as the complete Mac suite when its page names exactly this commit: `gh workflow run mac.yml --ref <branch>`. That hosted Mac run may be reused for the release and need not be repeated on a local Mac. The release run in step 4 is separate: it builds the Windows app, checks that it starts, and publishes the release.

   The memory check, with the preset `memory-check` in all three commands, and the planted faults run at night on the newest `main`. They do not hold up a release.

2. **Choose the version:** the next free one, such as `0.1.0-test.2`. A version is used only once, even if its release turns out to be bad.

3. **Write the notes** in a file, here `notes.md`: what is new, what is missing and what is known to be wrong. Testers read them on the release page. The version and the commit are added for you. Say in them that the Mac zip is [not for testers yet](#why-the-mac-zip-is-not-for-testers-yet) and that reports go to the [issues page](../../../issues). Also say that security holes should be reported privately through GitHub's private vulnerability reporting, not in public issues, as [SECURITY.md](../SECURITY.md) says.

4. **Make the Windows half** and the release itself:

   ```sh
   gh workflow run release.yml -f version=0.1.0-test.2 -f commit=<all 40 characters> -F notes=@notes.md
   ```

   `git rev-parse <commit>` prints all 40 characters.

   Hosted machines build that commit, run every test, shared among three of them, and start the app from the unpacked zip on one more Windows machine. The folder in the zip is always `RibBit`, without the version. It holds the app and its licence texts and nothing else, so a new release can be unpacked over the one before without touching anybody's songs. Only then does the release appear. This takes about half an hour. If a green Windows run of the last three days has already tested exactly the same files, the tests are left out here, and the page of the release run names that run, its commit and its tree. Follow it with `gh run list --workflow release.yml`.

   If the run turns red, look at its page and at [Releases](../../../releases) before you try again. An answer from GitHub can get lost, so the release or its tag may be there all the same. Usually nothing was published, and the page of the run names the reason:

   - The version does not look like `0.1.0-test.2`, or already has a tag.
   - The commit is not on a branch here, or you gave fewer than 40 characters of it.
   - No branch has the commit's workflow files any more, so GitHub would refuse the tag. The page gives the command that solves this.
   - The notes are empty.
   - The commit is from before this way of making releases, so it has no `.github/scripts/share_tests.py`. Join `main` into its branch.
   - It does not build, or a test fails. Repair that on `main`, or take back the merge that caused it, and start again with the new commit.
   - The zip is not right: it holds more than the app and its licence texts, such as a song, or the app does not start from it, or shows another version or commit.

5. **Add the Mac half** when the release is there, on our own Mac with Apple silicon. The hosted Mac runs the tests and makes no zip.

   ```sh
   app/mac/make_app.sh --release 0.1.0-test.2
   ```

   Set `ICONSEQUENCE_NOTARY_PROFILE` to the name of the login for Apple's check first. The script then signs the app, and Apple checks it. If that does not work, it says NOT SIGNED FOR OTHER MACS with the reason, and the zip has the local signature. Run it again with `--replace` when the reason is gone.

   This takes a few minutes. It reads the commit from the release, and stops if the tag and the text of the release name different ones. It builds that commit with that version, unpacks its own zip and checks the app in it, and adds the zip to the release. It also keeps a copy in `~/Applications/RibBit Test Builds`. It does not run the tests again.

   It changes nothing else in the release. If a Mac zip is already there, it stops. Add `--replace` only if you want that one gone: it is deleted before the new one is uploaded. If that upload fails, the release has no Mac zip until you run the command again.

6. **Try both apps.** **About** must show the version and the first 7 characters of the commit, and each app must play a few notes. Nobody hears the Windows app on the hosted machines, so the first tester on Windows checks that.

7. **Send testers the link** to the release.

Never move a release's tag, and never delete it to use the version again. Testers could then have two different apps with the same name.

## How a tester gets the app

- **Windows:** follow [Test it on Windows](../README.md#test-it-on-windows).
- **The Mac that made it:** open the copy in `~/Applications/RibBit Test Builds`, in the folder with the version in its name. Do not download the zip there.
- **Any other Mac:** not yet, for the reason below.

### Why the Mac zip is not for testers yet

The Mac zip is signed with a Developer ID and checked by Apple. Nobody has opened a copy downloaded from the release page yet, so its first launch from a download is still unconfirmed. Until that is confirmed, the Mac zip is not for testers and only keeps both halves of a build together. Please don't ask testers to work around any warning they see.

## Without a release

If the release run is not available, hand out a single run instead:

1. Choose and test the commit as above, push it to a branch of its own, and start the run for that branch.

   ```sh
   git push origin <commit>:refs/heads/windows-build/<name>
   gh workflow run build.yml --ref windows-build/<name>
   ```

2. Make the Mac half from the same commit with `git fetch origin` and `app/mac/make_app.sh --keep <commit>`.

3. Send testers the link to that exact run, the commit and your notes. Under **Artifacts** they download **RibBit-Windows.zip**, which is there only when every test passed and is deleted after 14 days. They check that the page names the `windows-build/` branch and that commit, because other runs hold unreviewed work under the same name. From there they follow [Test it on Windows](../README.md#test-it-on-windows) from step 3 on, but **About** shows the commit you sent and only the plain version, such as `0.1.0`.
