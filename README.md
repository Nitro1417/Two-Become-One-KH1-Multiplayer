# Two Become One: Kingdom Hearts 1

Online co-op for Kingdom Hearts Final Mix (PC, Steam). The host plays Sora, the friend plays Riku or Kairi.
Early version: story, enemies, bosses, spells, summons, EXP, munny and drops are shared, each player walks around freely and F6 brings you together. Played between two games on one PC so far, not yet on two PCs; what is still open: [docs/KH1_FEATURES.md](docs/KH1_FEATURES.md).

You don't install this by itself: the Two Become One launcher downloads and updates it when you pick Kingdom Hearts.
The launcher comes with the [KH2 mod](https://github.com/Nitro1417/Two-Become-One-KH2-Multiplayer).

No pictures or other mods ship with this one. The launcher gets the KH2-style camera and Kairi's drawn face from their makers' GitHub pages, and helps with Critical mode
and the HD textures, which are only on Nexus. Kairi's face is from [Playable Kairi](https://www.nexusmods.com/kingdomheartsfinalmix/mods/107) by Napstio
(portraits by lucas_lincognito and KataKazai): see [dll/CREDITS.md](dll/CREDITS.md).

Build: `dll\build.ps1`, then `python tools\make_release.py v0.1.0`. How it works: [docs/KH1.md](docs/KH1.md).

GPL-3.0 ([LICENSE](LICENSE)). Some code comes from TCM-Murray's KH2 co-op mod: [dll/CREDITS.md](dll/CREDITS.md).
