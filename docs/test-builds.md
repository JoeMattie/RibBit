# Builds for testers

Every build for testers comes out for Windows and for Mac, made from the same commit. Either half can be handed out first, but a build is done only when both exist.

1. **Choose one commit** whose tests pass. Its message must not contain `[skip ci]`, because GitHub then builds nothing.

2. **Make the Windows half.** Push the commit to a branch of its own. That starts the hosted build, which takes about 10 minutes. The page of its run then holds the app and a picture of it for 14 days.

   ```sh
   git push origin <commit>:refs/heads/windows-build/<name>
   ```

3. **Make the Mac half** from the same commit, on our own Mac with Apple silicon. There is no hosted Mac build, because those minutes cost much more. This takes a few minutes and saves the app, a picture and a list of what is in it in a new folder in `~/Applications/iConsequence Test Builds`.

   ```sh
   git fetch origin
   app/mac/make_app.sh --keep <commit>
   ```

4. **Check both halves.** **About** must show the first 7 characters of the commit in each app, and each app must open and play a few notes. The hosted build proves that the Windows app opens, but nobody hears it there, so the first tester on Windows checks the rest.

5. **Hand it out** with these:

   | | Windows | Mac |
   |---|---|---|
   | The app | The link to the run, and the commit | The folder |
   | Picture | `Picture-of-the-app-on-Windows`, on the page of the run | `iConsequence-on-Mac.png`, in the folder |
   | What is in it | What is new since the last build, what is missing and what is known to be wrong. `What is in this build.txt` in the Mac folder lists the commits. | The same |
   | Steps for the tester | [Test it on Windows](../README.md#test-it-on-windows) | Double-click the app, on the Mac that made it. Another Mac refuses a downloaded copy, because the app is not signed with an Apple account. |
