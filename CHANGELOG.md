# Changelog: BeatFork for SailfishOS

Newest first. The SailfishOS versions of the `sailfishos` branch; the
AsteroidOS watch app has its own versions on `master`. Tagged releases are
`sfos-v<version>` on GitHub; 1.7.0 to 1.8.1 were not released on their
own, 1.8.2 brings them.

## 1.8.2 (2026-12-20)

Nothing changes on screen.

- One component for the metronome's four corner buttons (`BeatToggle.qml`).
- The loaded root is `id: beatfork`, no longer a second `id: app`.
- The unused `DeviceSpecs` stand-in is gone.
- Stale comments and the watch's staircase indentation fixed.
- Licence lines for the host tools; `tests/test_static.py`; the review hints,
  this changelog and a Credits section in the README.

## 1.8.1 (2026-10-17)

- The tuning picker's list opens below the text, without the highlight
  flash over the whole picker.

## 1.8.0 (2026-10-17)

- Tuner: the Tuning Fork tab has Play and Detect modes. Tunings for concert
  pitch, guitar (6, 7 and 8 strings), bass, violin and ukulele; aubio
  yinfast pitch detection with a cents graph and Snap to nearest note.
- Low notes play with overtones so a phone speaker can reproduce them.
- Tab order Detect BPM, Tuning Fork, Metronome; the swipe hints are gone.

## 1.7.0 (2026-10-17)

- The three pages are tabs with a tab bar, as in Jolla Clock (private
  Silica `TabView`); needs SailfishOS 4.5 or later.
- Bundled Noto Sans Condensed for the BPM number.
- New layouts for Detect BPM, Metronome and Tuning Fork; the cover shows
  the tempo.

## 1.6.0 (2026-10-06)

- Tempo detection from the microphone or from what the phone plays (aubio
  0.4.9 built in), with ½ and ×2 for the detected tempo.
- Last version for SailfishOS 3.4 and the Jolla 1.

## 1.5.1 (2026-10-05)

- Round launcher icon.

## 1.5.0 (2026-10-05)

- First SailfishOS build of the AsteroidOS watch app 1.5: tap BPM,
  metronome with an audible tick through the app's own audio stream and
  vibration, tuning fork tone.
