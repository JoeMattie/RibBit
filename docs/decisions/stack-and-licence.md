# Decision: app framework, audio engine and licence

Status: **accepted by the owner on 2026-12-23**.

## What was decided

1. **App framework and audio engine: JUCE 9** (C++), used under JUCE's own free "Starter" terms.
2. **Licence for our code: Apache-2.0.** It covers our code only, not JUCE.
3. **No throwaway sound test.** Work goes straight to the playable grid, and the sound risks are [checked during that build](#how-the-sound-risks-get-checked).

JUCE also offers an open-source licence, the AGPL. We can't use it for the iPad app, because [it conflicts with Apple's terms](#why-apache-20-and-not-the-agpl).

## JUCE terms: accepted

**Done on 2026-12-23:** the owner accepted the [JUCE 9 Starter terms](https://juce.com/legal/juce-9-licence/), held by them personally, and confirmed that no paid JUCE plan is in use. Starter has no sign-up step, so this note is our record.

JUCE can now be downloaded for the grid build, from its [public GitHub page](https://github.com/juce-framework/JUCE).

## What the owner still has to do

1. **Send JUCE the [drafted question](#question-to-send-to-juce)** about volunteers. Until they answer, don't merge outside changes to code that uses JUCE.
2. **Track all revenue and funding from using JUCE**, including donations, as set out in [the money limit](#the-money-limit-what-to-track). Decide what to do before it passes $20,000 in any 12 months.

Don't take out a paid JUCE plan for another project without checking first: one holder [can't mix Starter with a paid plan](https://juce.com/legal/juce-9-licence/) (section 1.13).

## Is there a reason not to choose JUCE?

**No, not for this project as planned: one owner, coding agents and a free app.** The strongest case against it is:

- **Volunteers are the weak spot.** JUCE's terms are written for companies with staff. They don't clearly say how someone who sends a free contribution is covered.
- **Success could cost money.** Past the limit, the price is per person who works on the JUCE code: [$800 once for one person](#what-passing-the-limit-would-cost). If volunteers count, the bill grows with them.
- **One company sets the terms.** Starter is permanent for JUCE 9, but [the next major version is not included](https://juce.com/legal/juce-9-licence/) (section 1.15). JUCE can also end the licence if a breach isn't fixed within 14 days, and we would then have to stop distributing the app (sections 8.4 and 8.5).
- **It can't be handed over.** Your rights under the licence are not transferable (section 11.2), so a new owner would need their own.

If attracting many volunteer programmers were the main goal, I would choose differently.

**Cost of changing later (judgement):** all the screens, the sound-device code and the build setup would be rewritten. The sequencer, synth and song files could survive, but only if they never depend on JUCE. We should therefore keep them in a separate, JUCE-free part from day one. That also makes testing easier and gives volunteers something safe to work on.

## JUCE Starter terms in brief

Facts here come from the [JUCE 9 licence](https://juce.com/legal/juce-9-licence/), including its 10 December 2026 changes.

| Topic | What it says |
|---|---|
| **Limit** | Up to $20,000, checked every day over the previous 12 months (1.2.1). See [what to track](#the-money-limit-what-to-track). |
| **What counts for us (personal holder)** | All revenue and funding from your use of JUCE: sales, donations, sponsorship, advertising and other indirect income. Other income, such as a salary, does not count. |
| **What would count for a company** | Everything the company and its affiliates receive, whether or not JUCE is involved. |
| **Going over** | Buy the right plan or stop developing and distributing at once (1.14). See [what it would cost](#what-passing-the-limit-would-cost). |
| **Going over and carrying on** | You owe the missed fees plus costs of at least £1,000 (3.6). |
| **Records** | Keep track of who is licensed and where copies of JUCE are (1.8, 2.5). If JUCE asks for proof, we have 30 days from the request to send the records and a signed statement that they are complete and correct (10.3). |
| **Publicity** | JUCE may name you as a user. You can opt out by email (10.2). |

### The money limit: what to track

The [rules](https://juce.com/legal/juce-9-licence/) are in section 1.2.1. Keep one list with the date, amount and currency of all revenue and funding from the owner's use of JUCE, which today means only this app. Funding counts even if it isn't booked as revenue. Don't subtract costs.

- **Every day, the total covers the last 12 months**, not a calendar year.
- **Other currencies are converted again every day.** Use that day's US dollar spot rate for the whole 12 months, not the rate on the day the money arrived. If none is published that day, use the latest one before it.
- **Take every rate from the same recognised source**, such as one central bank.

So the total can pass $20,000 on a day when no money comes in, just because the dollar fell. **Judgement:** while income is zero or tiny, the list is enough. Once it is more than trivial, use a spreadsheet that updates the rates daily, and decide what to do at $15,000 to leave room for currency swings.

### What passing the limit would cost

[Prices](https://juce.com/get-juce/) are per person who works on the JUCE code, before tax (3.5):

| Plan | Income limit | Monthly | Least you can pay monthly | Pay once |
|---|---|---|---|---|
| **Indie** | $300,000 | $40 | 1 month, $40 | $800 |
| **Pro** | None | $175 | 12 months, $2,100 | $3,500 |

**Paying for one month to make a release is not enough.** The subscription must stay active for as long as we develop the app or offer it for download. If it is cancelled, both must stop at once unless we buy the same number of pay-once licences (1.10). Copies people already have keep working (8.5.3).

- **Real cost for one person on Indie:** $480 for every year the app stays available, or $800 once. Paying once is cheaper after 20 months and covers all of JUCE 9, but not JUCE 10. **Judgement:** pay once.
- **Pro:** stopping early still means paying for all 12 months (8.3), unless we buy the same number of pay-once licences (1.2.2).
- **More people:** Indie seats can later be cut to the number still needed, but never below one. Pro seats can be cut only when moving to the next major JUCE version (1.10).
- **If income falls again:** section 1.14 lets a subscriber convert to a plan with a lower limit. We read that as including Starter, but it doesn't say so by name. Ask JUCE before relying on it.

### What the app must show

We found no required JUCE logo, credit or splash screen, and no wording that our own user terms must contain. These duties remain:

- Keep JUCE's copyright notices in its code (2.9).
- Give everyone who receives the app the [licences and notices](#licences-and-notices-inside-the-app) of the code inside it.
- Don't use JUCE's logo [without its agreement](https://juce.com/legal/juce-icons-and-logos/).

An app aimed at children must also meet children's privacy law (1.16).

## How other people can work on the project

| Who | What applies | How sure |
|---|---|---|
| **Volunteer changing JUCE-free code** | No JUCE licence. Section 1.7 covers code that depends on JUCE. | Fairly sure |
| **Volunteer changing code that uses JUCE** | **Unclear**, see below. | Not sure |
| **Someone who forks only our source** | No JUCE licence, as long as they don't download or use JUCE. | Fairly sure |
| **Someone who builds their own version with JUCE** | They own that version (1.5). They need the JUCE plan that fits their own income, or must follow the AGPL. | Fairly sure |
| **Tester who only runs the app, such as Louie** | No licence. They simply receive the product. | Sure |
| **Coding agents** | Not mentioned. **Judgement:** they work under the owner's licence, as the owner's tools. | Fairly sure |
| **Hosted build machines** | No extra licence if used only to build and test (1.7). | Sure |

**Why volunteers are unclear.** Section 1.7 requires a licence for every "Framework User" who changes JUCE-dependent code, and section 1.6 says the product's owner must supply it. But 1.6 defines that user as someone working for the licence holder. It adds that when the holder is an individual, the user is the holder alone. A volunteer could therefore be outside the rule, or not allowed at all. JUCE staff said in 2024, about similar JUCE 8 wording, that [only users associated with your entity need licences](https://forum.juce.com/t/amendments-to-the-juce-end-user-licence-agreement-for-juce-8/61265/47). That is helpful but not binding.

**Can a volunteer use the AGPL while our releases use Starter?** For their own copy, yes, as far as we can tell:

- The paragraph added on 10 December says the Starter terms [do not apply to use under the AGPL](https://juce.com/legal/juce-9-licence/). Section 1.13 bars mixing only Starter, Indie and Pro.
- The [AGPL](https://www.gnu.org/licenses/agpl-3.0.txt) (section 2) lets people build and change private copies freely, and Apache-2.0 code [can be used in GPLv3 projects](https://www.apache.org/licenses/GPL-compatibility.html).
- If they give a built app to others, that whole app must follow the AGPL.

**Still unclear:** whether we can merge such a volunteer's JUCE-related change into a Starter release without a licence for them. Until JUCE answers, take outside changes only for JUCE-free code. Bug reports and ideas are always fine.

### Question to send to JUCE

JUCE's FAQ gives [sales@juce.com](https://juce.com/get-juce/#licensing-faq) for licence questions, though JUCE says it [can't confirm compliance or give legal advice](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md).

> I am an individual using JUCE 9 under the Starter licence for a free app. My own source code is public under Apache-2.0. The repository links to JUCE but does not contain it. I publish the finished app under Starter terms, including on the App Store.
>
> 1. An unpaid volunteer sends me a change to my code that uses JUCE. Are they a "Framework User" under sections 1.6 and 1.7? If so, how do I supply their licence under Starter, and is it free?
> 2. May that volunteer build and test their own copy with JUCE under the AGPLv3, and offer me only their own changes under Apache-2.0? May I then include those changes in my Starter release?
> 3. If I later need Indie or Pro, must I buy a licence for every past volunteer, or only for people still working on the app?
> 4. Are AI coding agents that I direct covered by my own licence?

## How JUCE gets into our repository

**Use a Git submodule pinned to one exact JUCE release.** A submodule is a link: Git [records which commit to fetch, not the files](https://git-scm.com/book/en/v2/Git-Tools-Submodules). JUCE's own [build guide](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md) describes this setup. **Judgement:** it beats a download at build time because the Android tools can use the same copy.

- Never commit JUCE files, or files generated from them, to our repository.
- Never attach JUCE's source to a release.

**What our files should say:**

- **LICENSE:** the unmodified Apache-2.0 text.
- **NOTICE and README:** both say that Apache-2.0 covers only the code in this repository, that JUCE is not included and is not covered, that it is fetched separately from its makers, who offer it under the AGPLv3 or the JUCE licence, that anyone who builds this app must choose one and follow it, and that our released apps use JUCE under the JUCE 9 Starter licence. In NOTICE, the sentences about the name, the frog and the logo stand among these.
- **NOTICE alone:** that Apache-2.0 does not cover the name RibBit, the frog and the logo, and when a copy may carry them. The owner decided this on 2026-12-25.
- **CONTRIBUTING:** the volunteer rule above.

These files cover the source. People who only get the finished app need [their own copy of the notices](#licences-and-notices-inside-the-app).

**Does publishing our source fit section 2 of the JUCE licence? Yes, in our judgement:**

| Clause | Concern | Why it fits |
|---|---|---|
| 1.17, 2.10 | No distributing JUCE on its own | We publish a link, not JUCE |
| 2.1, 2.2 | No copying JUCE or combining it with other programs | Sections 1.3, 1.4 and 1.9 expressly allow this for our own product |
| 2.3 | Nothing that puts JUCE under a licence demanding open source, changeable or free-of-charge code | [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0.txt) demands none of these from software combined with it |
| 2.9 | Keep JUCE's notices | We don't alter JUCE |

JUCE staff also said in 2024, while JUCE 8's terms were being drafted, that a permissively licensed open-source app on closed platforms such as the App Store [was a use the free tier made possible](https://forum.juce.com/t/juce8-license-and-open-source-projects/60987).

**Project rule: no GPL or LGPL code.** Section 2.3 is one more reason for it. JUCE's optional ASIO support is one trap: the bundled files are [GPLv3 or Steinberg's own licence](https://github.com/juce-framework/JUCE/blob/master/JUCE.spdx.json). It is [off by default](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h), we don't need it, and it should stay off.

## Licences and notices inside the app

People who only download the app never see our repository, so the licence texts must travel with the app. This applies from the first Windows build sent to Louie.

| Code in the app | What must be included |
|---|---|
| **Ours** | The [Apache-2.0 text and our NOTICE](https://www.apache.org/licenses/LICENSE-2.0.txt) (section 4). Say that they cover our code, not JUCE or the whole app. |
| **Other people's code inside JUCE** | The licence text and copyright notice of each part we build in, plus its NOTICE if it has one. JUCE's [list](https://github.com/juce-framework/JUCE/blob/master/JUCE.spdx.json) names the parts and licences but doesn't contain the texts. Copy those from each part's folder or source files in our pinned JUCE version. |
| **JPEG code inside JUCE**, if built in | This [exact sentence](https://github.com/juce-framework/JUCE/blob/master/modules/juce_graphics/image_formats/jpglib/README): "this software is based in part on the work of the Independent JPEG Group". |
| **Any encoder we add later** | Whoever adds it must collect every licence and notice from the exact version shipped, including those inside its source files. The build must put them in the app. |
| **Encoders built into Windows, iPad or Android** | Nothing, because we don't ship them. |

**Where they go:**

- **Windows zip:** `LICENSE.txt`, `NOTICE.txt` and `THIRD-PARTY-NOTICES.txt` next to the app.
- **iPad and Android apps:** the same full texts on an "About > Licences" screen that works offline. A link to our repository is not enough. Android also needs the notices for Oboe, the sound library inside JUCE, and for any library its build tools add.

**Judgement:** build that screen once and show it on Windows too. Each release should have its own list, made from what was really built in, and checked again whenever JUCE or an encoder is updated.

## Android later

JUCE 9's command-line build (CMake) [still does not support Android](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md). The realistic route is JUCE's own project tool, the Projucer, which [creates an Android Studio project](https://github.com/juce-framework/JUCE/blob/master/README.md). JUCE staff [confirmed this in June 2026](https://forum.juce.com/t/clion-cmake-for-ios-android-audio-app-not-plugin/68952) and suggested CMake for everything else.

**What to do now:**

- Use CMake for Windows, Mac and iPad.
- Arrange our app code as a [JUCE module](https://github.com/juce-framework/JUCE/blob/master/docs/JUCE%20Module%20Format.md), as JUCE staff suggested, so both tools find the same files.
- Don't create the Android project yet.

**How sure:** very sure this is the official route. Fairly sure agents can run it, because the Projucer [can regenerate projects from the command line](https://github.com/juce-framework/JUCE/blob/master/extras/Projucer/Source/Application/jucer_CommandLine.cpp). We haven't tried it, and JUCE's Android tutorial is dated.

## Exporting songs: WAV and MP3

**WAV:** JUCE [writes it itself](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_formats/codecs/juce_WavAudioFormat.h), on every platform.

**MP3:** JUCE has no encoder of its own. Its MP3 class [only reads](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_formats/codecs/juce_MP3AudioFormat.h), and its LAME class [needs a separate LAME program](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_formats/codecs/juce_LAMEEncoderAudioFormat.h). No single encoder is a safe pick for all three platforms today.

| Platform | Recommendation |
|---|---|
| **Windows, now** | **The [MP3 encoder built into Windows](https://learn.microsoft.com/en-us/windows/win32/medfound/mp3-audio-encoder)** (Windows 8 and later, up to 320 kbps). We ship no encoder, so there is no extra licence to fit with Apache-2.0 or JUCE. |
| **iPad and Android, later** | **Try [rusty_mp3](https://docs.rs/crate/rusty_mp3/latest) first.** Its Apache-2.0 licence fits our code, JUCE section 2.3 and the App Store, and the app must [include its notices](#licences-and-notices-inside-the-app). It was first published in July 2026, so it has little track record, and being written in Rust it adds a second language to the build. Test its sound first. |
| **If that fails** | **M4A (AAC)**, using the encoders in [iPad](https://developer.apple.com/library/archive/documentation/AudioVideo/Conceptual/MultimediaPG/UsingAudio/UsingAudio.html) and [Android](https://developer.android.com/media/platform/supported-formats). |

- **Windows "N" editions** leave out Media Foundation, the Windows component this encoder belongs to, until the user adds Microsoft's free [Media Feature Pack](https://support.microsoft.com/en-us/windows/experience/platform-variants/media-feature-pack-for-windows-n). The app should detect this, explain it and still offer WAV.
- **Apple and Android have no built-in MP3 encoder** that we could find. Neither [Apple's list](https://developer.apple.com/library/archive/documentation/AudioVideo/Conceptual/MultimediaPG/UsingAudio/UsingAudio.html) (an old page) nor [Android's](https://developer.android.com/media/platform/supported-formats) shows one.
- **LAME and Shine are ruled out** by the project's no-GPL, no-LGPL rule. Both use the LGPL ([LAME, read from a modified version's repository](https://github.com/marcoarment/flame/blob/main/COPYING); [Shine](https://github.com/toots/shine/blob/master/COPYING)). This includes shipping them as a separate library or program.
- **Older permissive option:** a [BSD-licensed encoder from 1998](https://github.com/lieff/mp3-enc-bsd) exists, but we found little sign of current use.
- **MP3 patents:** the Technicolor and Fraunhofer licensing programme [ended on 23 April 2017](https://www.iis.fraunhofer.de/en/ff/amm/consumer-electronics/mp3.html). That page does not say every patent has expired, though we found no current programme asking for fees.
- **AAC patents:** a [paid programme still exists](https://www.via-la.com/licensing-programs/aac/) for makers of AAC encoder products. Whether an app using the device's own encoder needs it is unclear. Check before choosing M4A.

## How the sound risks get checked

The risk is unchanged: notes that drift, or sound that crackles or lags on an ordinary PC. **Judgement:** JUCE's mature sound-device code makes this less likely.

1. **Automatic note-timing test.** The sequencer plays into memory with no sound device. The test checks that every note starts on the exact expected sample, at several speeds and buffer sizes. It runs on Windows at GitHub for every change, and on our Mac before a change is merged and before a test build is made.
2. **Automatic export test.** An exported song must have the right length and note positions. For MP3, allow for the small gap the format adds.
3. **Louie tries the first Windows build.** Play for 10 minutes on speakers, then headphones, while dragging, resizing and unplugging. The app shows the buffer size and JUCE's [count of sound dropouts](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/audio_io/juce_AudioDeviceManager.h), which is an estimate if the sound driver doesn't report them.

**Pass:** exact timing, no audible crackle, no dropouts at a buffer of about 10 ms, and taps that feel immediate. Fix any failure before adding more features. An early iPad build on the owner's Mac should get the same check.

## Windows builds and the tester

- **Cost:** Public repositories pay nothing for standard hosted machines. For a private repository, GitHub charges [$0.010 a minute](https://docs.github.com/en/billing/reference/actions-runner-pricing) for a standard Windows machine; the free plan's [$12 a month](https://docs.github.com/en/billing/concepts/product-billing/github-actions) covers 1,200 minutes.
- **Warning on first run:** the builds are unsigned, so Louie must choose ["Run anyway"](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation) for each new version.
- **Possible blocker:** Windows 11's Smart App Control [can block unsigned apps completely](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation). Check whether it is on first.
- **Later:** the Microsoft Store avoids these warnings, and [individual registration is free](https://learn.microsoft.com/en-us/windows/apps/publish/whats-new-individual-developer).

## Why Apache-2.0 and not the AGPL

- **Apache-2.0** [lets the finished app carry different terms from the source](https://www.apache.org/licenses/LICENSE-2.0.txt) (section 4), covers contributions (section 5) and gives no right to our name (section 6). The trade-off is that others may make closed-source versions.
- **The AGPL** forbids extra restrictions, while [Apple's standard terms](https://www.apple.com/legal/internet-services/itunes/dev/stdeula/) bar users from redistributing apps and [TestFlight's](https://www.apple.com/legal/internet-services/itunes/testflight/sren/terms.html) bar copying betas. The Free Software Foundation says [the conflict covers every GPL and AGPL version](https://www.fsf.org/blogs/licensing/more-about-the-app-store-gpl-enforcement). Only a copyright holder [can grant an exception](https://www.gnu.org/licenses/gpl-faq.html), and JUCE's code isn't ours.
- **Google Play:** its [agreement](https://play.google/developer-distribution-agreement.html) (section 5.3) lets us set our own user terms. **Judgement:** no conflict.

## The option not taken

The original recommendation was **Flutter for the screens with our own C++ audio engine on the miniaudio library**, also under Apache-2.0. The owner chose JUCE instead. This summary is our judgement, with key sources linked.

| | Flutter + miniaudio | **JUCE (chosen)** | Rust: Slint + cpal | Godot + C++ add-on |
|---|---|---|---|---|
| **Windows, iPad, Android** | [All three](https://docs.flutter.dev/reference/supported-platforms) | [All three](https://github.com/juce-framework/JUCE/blob/master/README.md), Android by a separate route | All three, least proven on [iPad](https://docs.slint.dev/latest/docs/slint/guide/platforms/mobile/ios/) | [All three](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_ios.html) |
| **Sound output** | [WASAPI, Core Audio, AAudio](https://miniaud.io/docs/manual/index.html) | [WASAPI, Core Audio, Oboe](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h) | [WASAPI, Core Audio, AAudio](https://github.com/RustAudio/cpal/blob/master/README.md) | WASAPI, Core Audio, OpenSL ES |
| **Exact note timing** | Yes, in our engine | Yes | Yes, in our engine | Only with our own add-on |
| **Touch and mouse** | Yes | [Yes](https://docs.juce.com/master/classjuce_1_1MouseInputSource.html) | Yes | Yes |
| **Synth and effects** | We write them | **Best:** [building blocks included](https://docs.juce.com/master/classjuce_1_1Synthesiser.html) | We write them | We write them |
| **Windows builds** | Hosted machine | Hosted machine | Hosted machine | Hosted machine |
| **Agent testing** | **Best**, especially [screens](https://docs.flutter.dev/testing/overview) | Good for sound, more work for screens | Good for sound, [early tools for screens](https://github.com/slint-ui/slint/blob/master/internal/backends/testing/README.md) | Weaker for app screens |
| **Licence** | [BSD](https://github.com/flutter/flutter/blob/master/LICENSE) and [public domain or MIT-0](https://github.com/mackron/miniaudio/blob/master/LICENSE) | [AGPLv3 or JUCE's terms](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md) | [GPLv3, paid, or free with credit](https://github.com/slint-ui/slint/blob/master/LICENSE.md) | [MIT](https://github.com/godotengine/godot/blob/master/LICENSE.txt) |

Its advantages were simpler licensing for volunteers and better automatic testing of screens. Its main weakness was that we would have had to tune the sound-device side ourselves. Qt was left out because its free licence [may conflict with app stores](https://www.qt.io/development/open-source-lgpl-obligations).

## What we could not confirm

- **Volunteers under JUCE's terms**, as explained above. Only JUCE or a lawyer can settle it.
- **Real sound on every computer.** The timing and export tests and test builds now exist (see above), but they cannot prove that sound will keep up on every PC.
- **MP3 on hosted build machines.** This was open when the page was written. Since 2026-12-25 we know that their Windows Server has the encoder: a test made an MP3 with it there.
- **Apple's view of Apache-2.0.** We found no statement naming it. Apple's [developer agreement](https://developer.apple.com/support/terms/apple-developer-program-license-agreement/) says open-source terms must be followed and must not conflict with app signing.
- **Name and design.** Apple [rejects copycat apps and names](https://developer.apple.com/app-store/review/guidelines/) (section 4.1). Ours need a review before the iPad release.

## About the sources

Every link was read on 2026-12-23, and each sits beside the claim it supports. Linked statements and cited JUCE sections are facts from the source. Text marked **Judgement**, and the "how sure" ratings, are our opinion. JUCE was at [version 9.0.7](https://github.com/juce-framework/JUCE/releases). This is not legal advice.
