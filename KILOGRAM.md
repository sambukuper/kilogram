# KiloGram project facts

Fixed facts about this fork. Do not re-decide them per change; update this file when they change.

- **Name:** KiloGram (exact capitalization). The GitHub repo stays `sambukuper/kilogram`; lowercase identifiers (URLs, `com.kilogram.desktop`, file names) do not change.
- **Base:** Telegram Desktop 7.3.5 exactly, via AyuGram Desktop. Do not pull in newer upstream code during a rebase without the owner's explicit say.
- **Version scheme:** year.month.patch (Nztool style). First KiloGram release: 26.12.1. The fork version lives in `AppForkVersionStr` in `Telegram/SourceFiles/core/version.h`; the base version stays in `AppVersionStr`. Releases are tagged `v<fork version>`.
- **Logo:** a white kettlebell with a paper-plane cutout. Default colorway is deep navy. Variants: navy (default), blue, black, green, purple, inverted, coral. Built assets live in `Telegram/Resources/art/ayu/<variant>/` (app.png + app_icon.ico) and in `Telegram/Resources/art/icon*`; sources are kept outside the repo by the owner.
- **Links:** KiloGram's own sections (About box, Settings - KiloGram links, support text) point to the owner's GitHub only: the repo, `/issues` and `/releases`. No AyuGram Telegram links there.
- **Support wallets (owner's):** Solana `CyAcEFouumgnAqm4Z24frQVgwuRDapLK3FnMtVPRLYKN`; Ethereum (same address on all EVM chains) `0x064532f115223298bd34551cea3b5563c101a115`; Bitcoin SegWit `bc1ql8k70eavvyllcxafxq6jvsgf47zepzl7d3qegu`; Bitcoin Taproot `bc1pdqzfvxfwwrsn63c96dqzcxsekmufe52hrwgskwxmm64uep7mphuqmafdel`. AyuGram's Boosty/TON/Tron and wallets are removed.
- **Owner's call features that must survive rebases:** deafen in one-to-one calls with global hotkeys (`ayu/features/call_hotkey`), per-peer call volume (`ayu/features/call_volume`), the noise suppression toggle, and the mutex fix for the call volume ADM wrapper race (the silent in-call crash fix from the 7.3.5 update).
- **Release mechanics:** GitHub Actions builds run on pushes to `dev` and on `v*` tags; the Windows publish step needs `GH_REPO` set (the TBuild layout breaks git discovery). The Linux build needs the expat guard in `changelog2appstream.py`. macOS builds are broken upstream and are ignored.
