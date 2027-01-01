# Two Become One: Kingdom Hearts 1

[![Discord](https://img.shields.io/badge/Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/CtEfZQmGVh)
[![Twitch](https://img.shields.io/badge/Twitch-9146FF?style=for-the-badge&logo=twitch&logoColor=white)](https://www.twitch.tv/nitro14)
[![YouTube](https://img.shields.io/badge/YouTube-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://www.youtube.com/@nitro2596)

Online co-op for Kingdom Hearts Final Mix (PC, Steam). The host plays Sora, the friend plays Riku or Kairi.
Early version: story, enemies, bosses, spells, summons, EXP, munny and drops are shared, each player walks around freely and F6 brings you together. First played on two PCs 2026-12-31; what is still open: [docs/KH1_FEATURES.md](docs/KH1_FEATURES.md).

You don't install this by itself: the Two Become One launcher downloads and updates it when you pick Kingdom Hearts.
The launcher comes with the [KH2 mod](https://github.com/Nitro1417/Two-Become-One-KH2-Multiplayer).

No pictures or other mods ship with this one. The launcher gets the KH2-style camera and Kairi's drawn face from their makers' GitHub pages. [Critical mode](https://www.nexusmods.com/kingdomheartsfinalmix/mods/346) by Re:Form
and the [HD textures](https://www.nexusmods.com/kingdomheartsfinalmix/mods/4) by TieuLink come from a release of ours, unchanged and with their makers' permission,
and so do Re:Form's [Save Warp](https://www.nexusmods.com/kingdomheartsfinalmix/mods/310) and [Anti-Sora fix](https://www.nexusmods.com/kingdomheartsfinalmix/mods/324) and, under its MIT licence, Mariano's [Modern Camera](https://www.nexusmods.com/kingdomheartsfinalmix/mods/304). Kairi's face is from [Playable Kairi](https://www.nexusmods.com/kingdomheartsfinalmix/mods/107) by Napstio
(portraits by lucas_lincognito and KataKazai): see [dll/CREDITS.md](dll/CREDITS.md).

Build: `dll\build.ps1`, then `python tools\make_release.py v0.1.0`. How it works: [docs/KH1.md](docs/KH1.md).

GPL-3.0 ([LICENSE](LICENSE)). Some code comes from TCM-Murray's KH2 co-op mod: [dll/CREDITS.md](dll/CREDITS.md).
