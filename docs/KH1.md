# Kingdom Hearts 1 co-op

Early version. Host = Sora, friend = Riku or Kairi. Each player sees the other walk, jump and attack when both are in the
same room. First run in the real game 2026-12-30, by the solo test (one PC, no friend): see "Seen in the real game".
*Harness* below = run against the game's own code, but without its graphics, camera and rooms.

## How it fits together

| Part | File |
| --- | --- |
| Launcher: KH1/KH2 switch, characters, PLAY | `launcher.pyw`, `launcher_ui/`, `kh1_mode.py` |
| Connection outside the game (lobby code) | `dll_bridge.py`, as for KH2 |
| Connection through Steam | `dll/src/dll/steam_link.cpp`, our own copy of KH2's |
| In the game | `dll/src/kh1/` -> `dll/out/kh1coop.dll`, loaded by Panacea from `<openkh>/mod/kh1/dll` |

The DLL needs no Mods Manager mod, no Build and no extracted files. It works on one game version only (Steam 1.0.0.2) and
checks the first bytes of every game function it uses; on any other version it does nothing and the launcher says so.

- `kh1_proto.hpp`: the packet, the smoothing, which motion stands for which. No game needed.
- `kh1_link.cpp`: Steam or signed UDP.
- `kh1_partner.cpp`: loads the character's own model and motions into memory of ours, has the game's spawn function build
  it from a placement record of ours (a copy of the scripted Kairi of the Secret Place: no AI, no battle numbers), then
  sets its place, facing and motion every frame. The game asks two small functions for records and motions; those are
  hooked to answer for ours. A room change throws every character away: it is loaded again in the next room.
  The game takes ours for someone who stands still and gives them the standing motion again one frame later, so the
  three functions that give an actor a motion (exe+0x29F980, 0x29F7C0, 0x29FA30) are hooked: for ours, only we choose.
- `kh1_roam.cpp`: F6, the shared load, the messages (below).
- `kh1_game.hpp`: every address, with where it came from.

`kh1coop.ini` next to the game's exe holds the settings (written by the launcher, listed in `kh1_main.cpp`). The log is
`kh1coop_<pid>.log` next to the DLL.

## Changing rooms (`kh1_roam.cpp`)

- **F6, same world:** the game's own door function (exe+0x17D530) with an entrance number, and the "scripts stop" bit the
  door scripts set after it. An entrance belongs to a world's table; each game sends the one it came in by, checked
  against its room, or another one of the same room.
- **F6, other world:** a landing, as from the gummi ship (values read by exe+0x1707B0). The game refills HP and MP on a
  landing. Not in a scene, a menu, a room change or at 0 HP; fights don't stop it, as in KH2.
- **Loading together:** the last step of a load (exe+0x192520) is asked once a frame and has its own "not yet" for a fade
  that still runs. The mod gives the same answer while the other game loads the same room and isn't ready: 5 s at most,
  and not for a player who is silent for 2 s. Neither game leads; the states travel in every pose packet.
- **Messages:** the level-up box (exe+0x272540) with text of ours. One at a time, after the game's own, for 4 s. Its "LEVEL
  UP!" is a picture of its own (`level_up_s`), see-through while the message is ours. A refused F6 is dropped after 3 s.
- In the solo test F6 goes back to the room you were in before.

## Keeping KH2 as it is

- The two DLLs live in separate Panacea folders (`mod/kh1`, `mod/kh2`): each game loads only its own. Each has its own ini.
- The launcher remembers KH2's role and same-PC choice while it is on KH1, and gives them back.
- Only one of the games at a time: they use the same UDP ports. PLAY refuses while the other one is open.
- Each game has its own file list for the lobby's version check (`lobby.py`).
- Shared code: `steam_link.cpp` (its two texts are macros, KH2's by default), `dll_bridge.py`, `steam_watch.py`.

## Testing

- `dll/build.ps1 -Targets kh1coop,kh1_proto_test` and run `kh1_proto_test.exe`: packets, smoothing, motions.
- `python tools/test_kh1_launcher.py` (in the launcher's folder, after `tools/make_release.py --into <it>`): what the launcher writes and starts, with nothing really started.
- `kh1_harness.exe` (*harness*): maps the player's exe without starting it and runs the DLL against it. Covers loading,
  spawning, moving, the game's animation step, queueing for drawing, a room change. Left out: textures, drawing, camera.
  With `KH1_ROAM` two of them, linked, test F6, the shared load, the 5 s limit and the messages: the real door function
  and wait, but the rooms themselves aren't loaded.
  Needs the model and motion files: `python tools/re/kh1pkg.py get <name> <out>`.
- In the game, alone: the launcher's arrow menu > *Solo test*: a copy follows you, 1.5 s behind.

- `python tools/re/kh1_probe.py 20 out.txt` while that runs: how well the copy follows, and its motions.

- `python tools/re/kh1_bg.py start`, then `do "down .15; wait 1; A .15; shot x"`, `log`, `stop`: play tests behind the
  user's other windows, muted, at low priority. **Always test this way, never with a screen-control tool: that one hides
  the user's windows.** The script sets `KH1COOP_VPAD=27901`, which turns on `src/kh1/kh1_background.cpp`: the game
  believes it is in front, hears no real keyboard, mouse or controller, and has one made-up Xbox pad. Pad: A = confirm and
  attack, B = jump, left stick = W S Q E. Y saves on a save point and deletes a file on Load, so the script has no Y.

### Seen in the real game (solo test, 2026-12-30)

- Riku and Kairi stand there with the right textures and light, in Final Rest, the room before it and Traverse Town.
- **Riku and Kairi do all of Sora's moves** on their own bodies: running, the somersault of the jump, landing, the attack combo, also
  after a room change. Same 8 motions as Sora in the measured stretch (4.4 and 2.6 units off on average). Riku's
  Soul Eater points where the Keyblade points.
- They follow smoothly (1.5 units off on average in an open room).
- They come back about 2 s after every room change, also in a room full of enemies.
- F6 within a world, out of a fight, and between two worlds; refused in the menu and at 0 HP, with the message.
- Dying and Continue. No crash; the saves were the same byte for byte afterwards.

Still to see: two PCs, the shared load with a real friend, a cutscene, a boss, a long talk, the gummi ship.

- **They relax after a fight as Sora does** (protocol 3). One slot holds several motions (slot 0: 0 = at ease, 1 = battle
  stance) and the game picks by the actor's bit 0x40000 at +0x374 and by whether it holds something (exe+0x2A01E0,
  hooked for ours). Both bits are sent. Before this they stayed crouched after the first attack. Seen with Riku in Final Rest.

## Its own project (2026-12-30)

- This folder is KH1's mod; the launcher and the KH2 mod are the other project. The launcher holds ours as its `kh1` folder
  (`kh1_mode.py`, `kh1coop.dll`, `version.txt`), which INSTALL downloads and which updates from our own GitHub releases
  (`KH1_REPO` in `launcher_classic.pyw`). KH2 releases never touch it, and the other way round.
- `LAUNCHER_API` in `kh1_mode.py`: raise it when we need something only a newer launcher has.
- `dll/src/dll` is what we took over from KH2. A fix there (Steam connection, join code) has to be copied over by hand.

## With other mods (the user's own, seen working together 2026-12-30; none of them ship with ours)

| Mod | Where | Notes |
|---|---|---|
| TieuLink's HD textures 3.0 | the game's packages, by KHPCPatchManager | its console waits for Enter: with input that ends it quits before patching. `xs_dh.dat` (empty) is skipped by it. |
| Re:Form Difficulty (Critical) + Weapon Stats | `<openkh>/mod/kh1/dll` | never its `winmm.dll` in the game's folder: KH2 would load it. `WakeReForm()` starts it. Changes some weapons in every save. |
| Title Screen Skip, KH2 Tracking Camera (Lua) | `<openkh>/mod/kh1/scripts` | camera lock-on itself not tried in a fight |
| Open Chest in Battle | same | KSX's 1.0.0.8 is for an old Epic version and writes even when its check fails: not used. Our own script sets the one byte (exe+0x2B5AA3) after checking the code there. Not tried in a fight. |

Both players need the same difficulty and weapon mods once enemies are shared.

## The safe base (step 1, 2026-12-30)

- **Co-op saves** (`kh1_save.cpp`): `Documents\My Games\KINGDOM HEARTS HD 1.5+2.5 ReMIX\KH1 Coop\KHFM_WW.png`, empty at
  first, with a `.bak` of how it was before each session's first save. KH1 keeps its save file in memory behind one pointer
  (exe+0x22C9DB0; opened by exe+0x11DF40, written by exe+0x11F7B0, one entry stored by exe+0x11F2E0): we open our file as a
  second one and put the pointer on it. While co-op is on, the Steam save can't be written, whatever fails.
- **When it is co-op**: with `START=launcher` in the ini, only if PLAY left `kh1coop.start` (used once, ten minutes) or Steam's
  Join Game started it (`+kh1coop`). Any other start is the plain game with the player's own saves. Until the title menu has
  its own co-op entries (step 7) this decides which saves are used. The solo test uses the player's own saves.
- **Shared PAUSE** (`kh1_pause.cpp`, rule `PauseShare`): PAUSE is a loop in exe+0x17F590, which the game only enters in a fight
  or an event. To follow the other player we call it ourselves with Start "pressed", so it works outside a fight as well.
  Same room only; either player ends it; the full menu stays each player's own.
- **Connection lost** (`kh1_watch.cpp`): 3 s of silence. PAUSE is held up, and a panel of ours (`kh1_screen.cpp`) has Continue
  Alone and Title Screen; no pick in the first 1.5 s. Gone by itself when they are back. The same panel says "Waiting for ... to
  load in" when the black screen has waited a second.
- **A step apart** (`StepApart`): out of the same door, each goes half the way to 110 apart, 8 a frame, 45 frames and
  110 in all at most. Nobody in the room or on the way to it: no step.
- Tried in the real game with a stand-in friend: all of the above. Not yet: PAUSE in a real fight or event, the panel seen
  on the screen (background tests don't show it), two PCs.
- Test: `kh1_friend <port> <code> <file>` stands in for the friend against a real game; `kh1_screen_test` draws the panels.

## Known limits

- Sora's motions exist in versions per world (`xa_ex_0010_pp/pc/tz/he/ew_lb.mset`); ours always uses the full one. The
  same slot mostly holds the same clip under another number (attack 0xC9 is 0x63 in ours, 0x5E in `_pp`: same bytes).
  Slots missing in ours: `_pp` and `_ew_lb` 0x75 0x7A 0x7B 0x8B 0x8C, `_tz` 0xBF, `_pc` 13 (0xA7, 0xE6-0xEB, 0xF0-0xF3,
  0xFA, 0xFB). By the code the partner stands during those moves; not tried in those worlds.

- The friend's own screen still shows Sora as themselves; only the host sees Riku or Kairi.
- Neither blinks or moves the mouth; their hair doesn't swing by itself. Kairi's hands are empty in Sora's sword swings.
- Riku always has Soul Eater (`xa_ex_1560.mdls`), also on the islands; `xa_ex_1010.mdls` is him with the wooden sword,
  `xa_ex_1011.mdls` probably another version of that. All three have the same skeleton.
- Enemies, damage, items, story and doors are each player's own. F6 brings you to the other player.
- A wall or a big object pushes the copy aside in the solo test, because it stands a step beside where you were.

## Roadmap

The goal: it plays like the KH2 co-op. Menus may look like KH1's own. **[KH1_FEATURES.md](KH1_FEATURES.md) has every
KH2 rule and what KH1 has of it**; this is only the order. Built so far: F6, the shared load, joined / left / event messages.

1. Two PCs, by Steam and by lobby code (the solo test is done).
2. The waiting message on the black screen, the step apart, the combat pause,
   the connection-lost screen. Co-op saves in a file of their own come here too: before anything changes a save.
3. Cutscenes together, story progress to both saves, events both accept.
4. Enemies, Donald and Goofy, the other player's HP on the HUD, healing each other, down instead of dead, Enemy HP.
5. Bosses.
6. Chests for both, Buy 4 Partner.
7. NEW GAME > Co-op and LOAD (CO-OP) on the title screen.
8. Cups, extra bosses, the worlds' own games, Gummi flights.

Alongside: the friend as Riku or Kairi on their own screen (their skeletons differ from Sora's: 227 and 221 joints
against 293, so his motions must be adapted), a weapon in Kairi's hand.

## Riku and Kairi with all of Sora's moves (built)

How others do it (looked up 2026-12-30):

- *Re:Form* (KH1 online PvP by Xendra and FoundHart, not released) credits GuidingHeart's "Reverse Rebirth Riku" mod and
  Napstio's "Playable Kairi" for its characters. *Re:Union* (StuckInTime) is split-screen for 3, not released; how its
  characters are made isn't public.
- Napstio's public repo replaces Sora's HD mesh (`xa_ex_0010.mdls/-c0.cvbl`), textures and motion files (`.mset`), but not
  his `.mdls`: Kairi's mesh sits on Sora's skeleton, so his moves work on her. A script sets the player's scale to 0.89.
- No licence on that repo: **don't copy or ship its files** without the author's yes. The method is free to use.

Our way (`src/kh1/kh1_retarget.hpp`, `kh1_partner.cpp`): the game animates a Sora for the partner; when it is drawn, the hook
on the draw function (exe+0x1D4070) hands over a skeleton of our own with Riku's or Kairi's model instead. Each joint gets the turn
Sora's has made from his rest pose, on the body's own bone lengths; hip height is scaled to its legs and the feet are kept on the
ground; Kairi's skirt goes along with the thighs. If a joint table doesn't match the model, the log says "shown as Sora".
Only pair joints of Sora's that hold skin: the game doesn't work out the others (101, the weapon's 102...), they are
leftovers. Riku's sword is part of his model and follows his hand.

Measured with `tools/re/kh1skel.py`: all three
rest in the same T-pose with hips, spine, legs, arms, hands and fingers in the same order. Sora has 293 joints (107 with skin),
Riku 227 (79), Kairi 221 (74). Hair, skirt and Riku's clothes have no partner on Sora and must follow their parent joint or
keep their own motion. Limb lengths differ (upper arm: Sora 19, Riku 24, Kairi 18), so turn joints, don't move them.

## HD textures

The user's HD textures (TieuLink's) are patched into the game's own packages with KHPCPatchManager, not an OpenKH mod. On
2026-12-30 KH2 and BBS had them and KH1's five `kh1_*.pkg` were still the originals. KH1's version:
https://www.nexusmods.com/kingdomheartsfinalmix/mods/4 (a `.kh1pcpatch`). The DLL loads its characters through the game's own
file loader, which finds HD textures in the packages, so patched ones should show without a change here: not seen yet. We
don't ship that mod; it is TieuLink's.

## Credits

Addresses and method: [KHPCSpeedrunTools](https://github.com/Denhonator/KHPCSpeedrunTools) (Unlicense),
[KH1-LUA-LIBRARY](https://github.com/gaithern/KH1-LUA-LIBRARY) (MIT; how to load and spawn a character),
[KH1FM-Memory-Map](https://github.com/HydroSulphide/KH1FM-Memory-Map) (GPL-3.0),
[diptych](https://github.com/TristanAdams03/diptych) (GPL-3.0-or-later). Package format: OpenKH (Apache-2.0).
