# Decision: app framework, audio engine and licence

Status: proposed, waiting for the owner's approval. Date: 2026-12-23.

## Recommendations

1. **App framework: Flutter.** One codebase for the screens on Windows, iPad and Android.
2. **Audio engine: our own small C++ engine, using the free miniaudio library to reach each device's sound output.** The sequencer, synth and effects live here, separate from the screens.
3. **Licence for our code: Apache-2.0.** Anyone may use, change and share the code, and nothing in it blocks a free App Store release.

**Biggest risk:** the sound may crackle or lag on ordinary Windows PCs, because we would be building and tuning the audio engine ourselves. A small throwaway app on the tester's PC would show this before real work starts ([details below](#biggest-risk-and-cheapest-test)).

**Runner-up:** JUCE, the standard toolkit for music software. Its audio code is more proven, but its licence is awkward for an open-source app on the App Store.

*How to read this:* a linked statement is a sourced fact, and every link was read on 2026-12-23. Text marked **Judgement** is our opinion. This is not legal advice.

## The options compared

All four can play notes at exact positions if the sequencer runs inside the audio engine and counts audio samples, instead of relying on a screen timer. **Judgement:** that design matters more to steady timing than the choice of framework. The sound buffer adds a short delay between a tap and its sound, but it does not make the pattern uneven.

| | **Flutter + C++ and miniaudio** (pick) | **JUCE** (C++) | **Rust: Slint + cpal** | **Godot + C++ add-on** |
|---|---|---|---|---|
| **Windows, iPad, Android** | [All three supported](https://docs.flutter.dev/reference/supported-platforms) | [All three supported](https://github.com/juce-framework/JUCE/blob/master/README.md), but its command-line build system [does not cover Android](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md) | [iPad](https://docs.slint.dev/latest/docs/slint/guide/platforms/mobile/ios/) and [Android](https://docs.slint.dev/latest/docs/slint/guide/platforms/mobile/android/) guides exist. **Judgement:** least proven on iPad | All three documented: [Windows](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_windows.html), [iPad](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_ios.html), [Android](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_android.html) |
| **Audio output and timing** | [WASAPI on Windows, Core Audio on iPad, AAudio on Android](https://miniaud.io/docs/manual/index.html). Exact timing: yes, in our engine | [WASAPI, Core Audio, Oboe](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_devices/juce_audio_devices.h). Exact timing: yes | [WASAPI, Core Audio, AAudio](https://github.com/RustAudio/cpal/blob/master/README.md). Exact timing: yes, in our engine | [WASAPI](https://github.com/godotengine/godot/blob/master/drivers/wasapi/audio_driver_wasapi.cpp), [Core Audio](https://github.com/godotengine/godot/blob/master/drivers/apple_embedded/os_apple_embedded.h), and the older [OpenSL ES](https://github.com/godotengine/godot/blob/master/platform/android/audio_driver_opensl.cpp) on Android. Built-in playback is [mixed in chunks](https://docs.godotengine.org/en/stable/tutorials/audio/sync_with_audio.html), so exact timing needs our own add-on |
| **Touch and mouse** | [Both, told apart](https://api.flutter.dev/flutter/dart-ui/PointerDeviceKind.html) | [Both, including multi-touch](https://docs.juce.com/master/classjuce_1_1MouseInputSource.html) | [Both](https://docs.slint.dev/latest/docs/slint/reference/gestures/toucharea/); [pinch gestures arrived in 2026](https://github.com/slint-ui/slint/blob/master/CHANGELOG.md) | [Both, including multi-touch](https://docs.godotengine.org/en/stable/classes/class_inputeventscreentouch.html) |
| **Synth and effects** | We write them. Free parts exist, such as [DaisySP (MIT)](https://github.com/electro-smith/DaisySP/blob/master/LICENSE) | **Best:** [synth building blocks](https://docs.juce.com/master/classjuce_1_1Synthesiser.html) included | We write them. **Judgement:** fewer ready-made parts than C++ | We write them in the add-on |
| **Windows builds without a PC** | Hosted Windows machine required: Flutter [refuses to build Windows apps elsewhere](https://github.com/flutter/flutter/blob/master/packages/flutter_tools/lib/src/commands/build_windows.dart) | Hosted Windows machine; [needs Visual Studio](https://github.com/juce-framework/JUCE/blob/master/README.md) | Hosted Windows machine is the safe route | Hosted Windows machine for the add-on |
| **Agents building and testing** | **Best:** command-line builds, [simulated taps and drags](https://docs.flutter.dev/testing/overview), [screenshot comparison](https://api.flutter.dev/flutter/flutter_test/matchesGoldenFile.html); engine tested by [running it with no sound device](https://miniaud.io/docs/manual/index.html) and writing audio to a file | Good for audio, with a [test runner](https://docs.juce.com/master/classjuce_1_1UnitTestRunner.html) and [screen snapshots](https://docs.juce.com/master/classjuce_1_1Component.html). **Judgement:** interface tests need more of our own tooling | Good for audio. Slint calls its interface-testing tools ["preliminary"](https://github.com/slint-ui/slint/blob/master/internal/backends/testing/README.md) | [Runs from the command line without a screen](https://docs.godotengine.org/en/stable/tutorials/editor/command_line_tutorial.html). **Judgement:** app-style interface tests are weaker |
| **Its licence** | [Flutter: BSD](https://github.com/flutter/flutter/blob/master/LICENSE). [miniaudio: public domain or MIT-0](https://github.com/mackron/miniaudio/blob/master/LICENSE) | [AGPLv3 or JUCE's own terms](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md) | Slint: [GPLv3, paid, or free with a credit](https://github.com/slint-ui/slint/blob/master/LICENSE.md) | [MIT](https://github.com/godotengine/godot/blob/master/LICENSE.txt) |

**Why Flutter (judgement).** This app is mostly a detailed touch interface with a modest synth behind it. Flutter gives agents the best way to build and check that interface unaided, and its licence adds no conditions that worry us. The cost is two languages: Dart for the screens and C++ for sound. Flutter has a [documented way to bundle C and C++ code](https://docs.flutter.dev/interop/bind-native-code). Keeping the engine free of Flutter code also means we could move it to JUCE later.

**Left out:**

- **Qt:** its free option for most parts is the LGPL, and Qt itself warns that [app store rules may conflict with it](https://www.qt.io/development/open-source-lgpl-obligations).
- **React Native, .NET MAUI, Tauri and Electron (judgement):** each still needs the same separate audio engine and offers no clear gain over Flutter here.
- **Separate native apps (judgement):** three codebases to write and test.

## Windows builds and the tester

- **Cost:** GitHub charges [$0.010 a minute](https://docs.github.com/en/billing/reference/actions-runner-pricing) for a standard Windows machine on a private repo. The free plan includes [$12 of use a month](https://docs.github.com/en/billing/concepts/product-billing/github-actions), which is 1,200 Windows minutes, or 80 builds if each takes 15 minutes (our assumption). These machines are free for public repos.
- **Unsigned builds:** the tester will see "Windows protected your PC" and must choose "Run anyway". [Each new unsigned version starts again with no reputation](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation).
- **Possible blocker:** on Windows 11, Smart App Control [can block unsigned files entirely](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation). Check whether it is on before sending the first build.
- **Later fixes:** the Microsoft Store avoids these warnings, and [individual registration is free](https://learn.microsoft.com/en-us/windows/apps/publish/whats-new-individual-developer). Microsoft's signing service [starts at $9.99 a month](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation), though new signed apps can still show a warning at first.

## Licence

**Why Apache-2.0.** Its [text](https://www.apache.org/licenses/LICENSE-2.0.txt) covers our four needs:

- **Our own engine and framework:** Flutter and miniaudio are permissively licensed, so we only need to include their notices.
- **App Store and TestFlight:** section 4 lets the finished app carry different terms from the source code. **Judgement:** the app can therefore go out under Apple's standard terms while the source stays open.
- **Outside contributors:** section 5 puts contributions under the same licence unless the contributor says otherwise, so no separate agreement is needed to start.
- **The app's name:** section 6 gives no right to use our name on copies.

The trade-off is that someone could make a closed-source version. If that is unacceptable, choose [MPL-2.0](https://www.mozilla.org/en-US/MPL/2.0/): changes to our files must be shared, but section 3.2 still allows the finished app to carry other terms. MIT would also work, but it is silent on contributions and names.

**Why not GPL or AGPL.** These licences forbid adding restrictions. Apple's [standard app terms](https://www.apple.com/legal/internet-services/itunes/dev/stdeula/) bar users from redistributing an app, and [TestFlight's terms](https://www.apple.com/legal/internet-services/itunes/testflight/sren/terms.html) bar copying a beta. The Free Software Foundation, which writes the GPL, says [App Store terms conflict with every GPL and AGPL version](https://www.fsf.org/blogs/licensing/more-about-the-app-store-gpl-enforcement). That article is from 2010, but the redistribution limit is still in Apple's terms.

- **If all the code were ours,** we could grant an exception. Once others contribute, each of them would have to agree. When VLC changed its engine's licence, [one developer refused to answer and their code had to be rewritten](https://www.videolan.org/press/lgpl-libvlc.html).
- **If the code is someone else's,** we cannot grant an exception, because [only the copyright holders can](https://www.gnu.org/licenses/gpl-faq.html). This rules out JUCE under the AGPL on the App Store.

**Could we use JUCE's free tier instead?** Probably, but with strings attached. The terms are in the [JUCE 9 licence](https://juce.com/legal/juce-9-licence/), last changed on 10 December 2026:

- **Price and limit:** "Starter" is free up to $20,000 in any 12 months. An individual counts only income from using JUCE, including donations. A company counts all its income.
- **Open-source apps:** they are not excluded. However, section 2.3 forbids anything that would put JUCE under a licence requiring its source to be shared. **Judgement:** Apache-2.0 for our code would fit, and GPL would not.
- **Contributors:** everyone working on JUCE-dependent code needs a licence supplied by the product's owner. How that applies to volunteers is unclear.

**Google Play.** Its [developer agreement](https://play.google/developer-distribution-agreement.html) (section 5.3) has us grant users a licence to use the app and lets us add our own terms. **Judgement:** Apache-2.0 fits.

**ASIO is not needed.** ASIO is a separate low-delay driver system for studio sound cards. Windows' own WASAPI [defaults to buffers of about 10 ms and can go lower](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio) if the sound driver allows it, and miniaudio [supports that mode](https://miniaud.io/docs/manual/index.html). **Judgement:** that is enough for a sequencer. ASIO's kit is [GPLv3 or a signed agreement with Steinberg](https://github.com/audiosdk/asio/blob/main/LICENSE.txt), so adding it later would need its own licence decision.

## Biggest risk and cheapest test

**Risk (judgement):** JUCE has years of fixes for odd sound cards, headphones being unplugged and similar problems. With miniaudio we get less of that, and any crackle or lag is ours to solve.

**Test:** build a throwaway app with the 8 by 32 grid, a moving playhead and simple tones. Then:

1. **Automatically:** write the audio to a file and check that every note starts on the exact expected sample.
2. **On the tester's PC:** install it from the hosted Windows build and play it for 10 minutes on speakers, then on headphones, while dragging, resizing and unplugging. The app counts late audio and shows the buffer size in use.
3. **On an iPad:** run the same app from the owner's Mac, to prove the C++ part builds and plays there.

**Pass:** exact notes in the file, no audible crackle, no late audio at a buffer of about 10 ms, and taps that feel immediate to the tester. If tuning cannot fix a failure, reconsider JUCE before building features.

## What we could not confirm

- **Real-world sound:** nothing has been built or measured yet, on any device.
- **iPad build:** miniaudio must be compiled as Objective-C for iPad. Flutter's build tool [lists that language](https://github.com/dart-lang/native/blob/main/pkgs/native_toolchain_c/lib/src/cbuilder/language.dart), but we have not tried them together.
- **Bundled code in Flutter:** we checked Flutter's main licence, not every third-party part inside it. Do that before the first public release.
- **Apple and licences:** we found no Apple statement approving Apache-2.0 by name. Its [developer agreement](https://developer.apple.com/support/terms/apple-developer-program-license-agreement/) says open-source parts must have their terms followed and must not conflict with app signing. A lawyer should confirm our reading if the stakes grow.
- **JUCE and volunteers:** we would need legal advice. JUCE [says it does not confirm compliance](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md).
- **Similarity to iSequence HD:** Apple [rejects copycat apps and names](https://developer.apple.com/app-store/review/guidelines/) (section 4.1). We did not assess our name or design against this. It needs a look before the iPad release.

## Sources

All read on 2026-12-23. Versions current that day: [JUCE 9.0.7](https://github.com/juce-framework/JUCE/releases), [Flutter 3.50](https://docs.flutter.dev/release/release-notes), [miniaudio 0.11.26](https://github.com/mackron/miniaudio/releases), [Slint 1.19.1](https://github.com/slint-ui/slint/releases), [cpal 0.18.2](https://github.com/RustAudio/cpal/releases), [Godot 4.8](https://github.com/godotengine/godot/releases). Every other source is linked beside the claim it supports.
