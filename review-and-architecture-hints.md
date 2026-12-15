# Review and architecture hints: BeatFork for SailfishOS

For anyone reviewing the `sailfishos` branch: where the code comes from, how it is laid out, what is worth reading and what is boilerplate.

## Where the code comes from

The app is the AsteroidOS watch app on `master`. This branch forks from it at `e3fbc5d`, and its commits are the SailfishOS port. The reliable view of what the port changed:

    git diff e3fbc5d sailfishos -- qml src rpm '*.pro' '*.desktop'

Many port edits carry a `SailfishOS:` comment, but not all of them. Each commit message says what changed, why, and what was not checked, and ends with an LLMGD line grading it. The release history is in `CHANGELOG.md`.

The port was written by an LLM (Claude), directed and tested by the author, who has not read the code. Everything here is a prototype until a reviewer owns it. That is the point of this file.

## Architecture

This is the one port with compiled code, so it ships one package per architecture. Line counts as of the Unreleased entry in `CHANGELOG.md`.

- `qml/harbour-asteroid-beatfork.qml` (97 lines): the Silica `ApplicationWindow` (`id: app`). It loads the bundled Noto Sans Condensed (`qml/game/fonts/`), sizes `Dims` from the screen width, loads the app (`game/main.qml`) and draws the cover (the tempo).
- `qml/game/main.qml` (466): the loaded root (`id: beatfork`). The app frame (a private Silica `TabView` with a `TabBar`, as in Jolla Clock), the beat clock (`beatTimer`), the settings, and the wiring to the C++ singletons.
- The pages: `BpmDetectPage.qml` (740: tap BPM, turntable nudge, auto detect controls), `TuningForkPage.qml` (561: tone and tuner, with `TunePicker.qml`, 77) and `MetronomePage.qml` (234, its four corner buttons are `BeatToggle.qml`, 66).
- `qml/game/Dims.qml`, `Label.qml`, `Icon.qml`, `CircularSpinner.qml`, `SpinnerDelegate.qml`: small stand-ins for AsteroidOS's `org.asteroid.controls` that the page content still uses. `Label` is white text sized by `Dims`, `Icon` tints an ionicons SVG with a `ColorOverlay` (the reason for `qt5-qtgraphicaleffects`).
- `src/main.cpp` (89): registers the three C++ singletons and reads the test hooks.
- `src/ToneGenerator.*` (`ToneGen` in QML):
  - The tuning fork tone comes from a one-period wavetable with a raised-cosine envelope, through `QAudioOutput`; below 250 Hz with overtones so a phone speaker can play it.
  - The metronome tick is one persistent `QAudioOutput` stream (`TickDevice`) that plays silence between ticks. A `SoundEffect` was held paused ("corked") by SailfishOS's audio policy, and a new stream per tick played only once.
- `src/BpmDetector.*` (`BpmListener` in QML): a `QAudioInput` on the microphone (`source.primary_input`) or the speaker monitor (`sink.primary_output.monitor`), at 48 kHz stereo. Whole 512-frame blocks go to the core. The clock is the sample count, not the wall clock.
- `src/BpmCore.*`: plain C++, no Qt. A port of the author's Python detector, with the steps listed in the header:
  - three aubio tempo trackers vote with median beat intervals;
  - envelope autocorrelation z-scores and family scoring pick the metrical level;
  - smoothing over 8 results, every 2 s;
  - 6 s of silence clears the result.
- `src/PitchDetector.*` (`PitchListener` in QML): the tuner's microphone input and aubio yinfast pitch detection (window 4096, hop 1024, median of 6 hops).
- `3rdparty/aubio`: aubio 0.4.9 (GPL-3.0), only the parts the trackers and the tuner need, compiled in through `aubio.pri`. See `README.SailfishOS` there.
- `tools/`: a host test harness for `BpmCore` and a generator for synthetic test tracks (`tools/README`).
- `tests/test_static.py`: static checks, run with `python3 -m pytest -q tests/` (see below).

## Read these first

1. `src/BpmCore.cpp`: the algorithm. `refine()` is an addition not in the original: a parabolic interpolation of the autocorrelation peak near the chosen tempo. It changes the value, never the pick, and brings the synthetic tracks from about 1 % off to within 0.2 BPM.
2. `src/BpmDetector.cpp`: device selection. Qt reports the speaker monitor as the default input on the C2, so the order is explicit. Format negotiation, the block assembly, and `runWav()` (a test hook).
3. `src/ToneGenerator.cpp`: the persistent tick stream and its idle handling.
4. `main.qml`: `applyDetectedTempo()` and the ½ / ×2 factor.

## Skim

Stand-ins, icons, translations, packaging, the vendored aubio sources. `i18n/` holds the watch's translations; the SailfishOS build uses `translations/harbour-asteroid-beatfork.ts` (English only).

## Worth questioning

- The detection runs on the GUI thread. On a Jolla 1 it cost about 5 % of a core, and an autocorrelation over about 1875 lags runs every 2 s. A worker thread would be cleaner.
- `BpmDetector.cpp` and `PitchDetector.cpp` repeat the device choice, the format negotiation, start/stop and `onReadyRead()`. A shared audio-input helper would remove that.
- `onReadyRead()` removes consumed bytes from the front of a `QByteArray` on every read.
- `beatTimer` runs whenever the beat offset is not locked, also in the background with sound, vibration and pulse off.
- Settings use two dconf roots: the tempo and colour keep the watch's `/asteroid/apps/beatfork/...`, the tuning choice is under `/apps/harbour-asteroid-beatfork/...`. Moving the first two needs a one-time copy.
- The pages use the watch's fixed colours (white text, black button fills), not `Theme`, so they are hard to read on a light ambience.
- Licences: the watch files (`main.qml`, the three pages, `BeatToggle.qml`, `ToneGenerator.*`) are LGPL-2.1-or-later, the port's own files GPL-3.0-or-later, and the package is GPL-3.0-or-later because of aubio. The LGPL headers end with the GPL's "see the GNU General Public License" line, as in the watch template.
- Test hooks read environment variables and are in the release binary on purpose; the device test scripts run them on installed packages:
  - `SFOS_SELFTEST_BPM_WAV=<wav>`: tempo detection over a file, silent, exits;
  - `SFOS_SELFTEST_PITCH=<Hz>[,<Hz>...]`: the tuner over sines, silent, exits;
  - `SFOS_SELFTEST_AUDIO=1`: one tick, ticks and a second of tone (audible);
  - `SFOS_SELFTEST_LISTEN=<source>`: listens at once and logs the level;
  - `SFOS_SELFTEST_SHOT=<file>` (with `SFOS_SELFTEST_DELAY`): saves a window grab.
- Jolla Store: the app is not meant for it. The validator refuses the `Sailfish.Silica.private` import (the `TabView`) and the `qt5-qtfeedback` Requires (the haptic tick). The spec states no SailfishOS 4.5 minimum, though 1.7.0 and later need it.
- That the Microphone permission also covers the speaker monitor in the sandbox is inferred, not tried from the launcher (see the README).

## How it was tested

What the commit messages and the README record:

- 1.5.0 to 1.6.0: the author used the app on a Jolla C2 (5.1). The WAV self-test gave the same numbers on the C2 (aarch64) and a Jolla 1 (armv7hl, 3.4). The BPM detector was also checked on the host against the original Python, using synthetic tracks (`tools/`).
- 1.7.0 and 1.8.0: the author used all three tabs on a Jolla C2 (5.1) and set the layout; the pitch self-test hits 41.2 to 659.25 Hz within 0.1 cent. Not checked on the Jolla Tablet (4.6). 1.7.0 and later cannot run on 3.4.
- 1.8.1: installed on the C2 and the tablet; the fix itself not yet looked at on a device.

`tests/test_static.py` checks without building: qmllint (Qt 5) on every QML file, no ES6+ or Qt 5.15 syntax, `Sailfish.Silica.private` only in `main.qml`, every `qsTrId` with its `//%` text and the `.ts` in step, a licence header in every source file, every QML and C++ file named in this file, and the `.desktop`, sailjail, `.pro` and spec names in agreement with `main.cpp`. There are no QML behaviour tests; the on-device checks are listed in the commit messages.
