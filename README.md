# KiloGram Desktop

KiloGram is a fork of [AyuGram Desktop](https://github.com/AyuGram/AyuGramDesktop), which is itself based on [Telegram Desktop](https://github.com/telegramdesktop/tdesktop). The current base is Telegram Desktop **7.5.1**.

KiloGram versions follow the Telegram base version with a `-kg<n>` suffix (for example, 7.5.1-kg1). The base Telegram version is shown in the app next to the KiloGram version.

## Download

Ready builds for Windows and Linux are published on the [Releases](https://github.com/sambukuper/kilogram/releases) page. Releases are tagged `v<version>`, for example `v7.5.1-kg1`.

## What KiloGram adds

On top of everything AyuGram already provides (ghost mode, anti-recall, message history, a translator, local Premium and more), KiloGram focuses on calls and everyday ergonomics:

- **Deafen in one-to-one calls** - silence incoming audio and mute your microphone in one action, with a global hotkey.
- **Global call hotkeys** - toggle mute or deafen from anywhere, even when the call window is not focused.
- **Call volume slider** - upstream Telegram 7.5.1's own slider in the call audio menu, per peer, stored locally.
- **Noise suppression toggle** for calls, right in the KiloGram settings.
- **Voice cues for mute and deafen** - TeamSpeak-style sounds on toggle, with adjustable volume and an option to use your own sound files.
- **Centered call controls** and a fixed Deafen button icon in the call window.
- **Kettlebell app icons** - a set of icon color variants (navy by default) in Settings - KiloGram - Appearance.

## Support the project

If KiloGram is useful to you, you can support its development:

- **Solana:** `CyAcEFouumgnAqm4Z24frQVgwuRDapLK3FnMtVPRLYKN`
- **Ethereum** (also works for other EVM chains): `0x064532f115223298bd34551cea3b5563c101a115`
- **Bitcoin (SegWit):** `bc1ql8k70eavvyllcxafxq6jvsgf47zepzl7d3qegu`
- **Bitcoin (Taproot):** `bc1pdqzfvxfwwrsn63c96dqzcxsekmufe52hrwgskwxmm64uep7mphuqmafdel`

Questions, bug reports and suggestions: [GitHub Issues](https://github.com/sambukuper/kilogram/issues).

## Building

KiloGram builds the same way as Telegram Desktop; see the building instructions in [docs](docs) (for example, `docs/building-win.md` for Windows). Release builds are produced by GitHub Actions from version tags.

## License

KiloGram is licensed under the GNU General Public License v3, the same license as Telegram Desktop and AyuGram Desktop. The kettlebell logo and icon set are part of this project.
