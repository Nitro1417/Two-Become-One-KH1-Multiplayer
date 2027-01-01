# Origin of this folder

The in-game DLL in this folder starts from **Kingdom Hearts II Co-op Multiplayer** by TCM-Murray
(https://github.com/TCM-Murray/Kingdom-Hearts-II-Coop-Multiplayer, commit 0927f0d), licensed under the
GNU General Public License v3.0. Their copyright and license notices are kept; our changes are under the same
license (see ../LICENSE). Both projects were started independently in October 2026.

Changes made here for Two Become One are listed in git history; systems where our own version is kept
(free exploring, Buy 4 Partner, our Roxas model, same-form Drives, the boss-fight down rule, Final Xemnas
targeting either player) are marked in the code where they differ.

This is the KH1 mod: src/dll holds the files it took over from the KH2 mod (Steam connection, join code, shared types);
src/kh1 is written for KH1.

# Pictures

No pictures ship with this mod. The faces in the HP gauge are read from the player's own Kingdom Hearts Re:Chain of Memories.
The drawn Kairi face the mod can show instead (`kairi.dds`) comes from **Playable Kairi** by Napstio
(https://www.nexusmods.com/kingdomheartsfinalmix/mods/107), portraits by lucas_lincognito and KataKazai. It is theirs and is not
included here: the launcher downloads it to the player's PC from Napstio's own GitHub page (https://github.com/Napstio/KH1KairiMod-KairiKH1).

# Other mods

None of these ship with this mod. The launcher downloads them from their makers, or takes them from the player's own download:

- **KH2-Style Camera** by camochase (MIT, https://github.com/Camochase/KH2-Style-Camera)
- **LuaBackend** by Sirius902 and others (GPL-3.0, https://github.com/Sirius902/LuaBackend), which runs it
- **Re:Form Difficulty** (Critical mode, https://www.nexusmods.com/kingdomheartsfinalmix/mods/346)
- **Re:Form Save Warp** (https://www.nexusmods.com/kingdomheartsfinalmix/mods/310) and **Re:Form Anti-Sora Black Screen Fix**
  (https://www.nexusmods.com/kingdomheartsfinalmix/mods/324)
- **KH1 Modern Camera** by Mariano (MIT, https://www.nexusmods.com/kingdomheartsfinalmix/mods/304)
- **HD Textures** by TieuLink (https://www.nexusmods.com/kingdomheartsfinalmix/mods/4)

Opening chests during a fight is our own code, after the idea of KSX's *Open Chest in Battle*.
