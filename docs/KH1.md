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
- `kh1_story.cpp`, rules in `kh1_story.hpp`: scenes together, skipping, one story for both saves (below).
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
  UP!" is a picture of its own (`level_up_s`), see-through while the message is ours: the username stands there in slanted letters
  (`NoticeDraw`, `TagFont`), and the character's name on the right, where the game has "Sora". A name with a letter we don't draw stands on the right as it is.
  A refused F6 is dropped after 3 s. Changed gear of Donald or Goofy gives no message (the user's wish, 2026-12-31).
- In the solo test F6 goes back to the room you were in before.

## Keeping KH2 as it is

- The two DLLs live in separate Panacea folders (`mod/kh1`, `mod/kh2`): each game loads only its own. Each has its own ini.
- The launcher remembers KH2's role and same-PC choice while it is on KH1, and gives them back.
- Only one of the games at a time: they use the same UDP ports. PLAY refuses while the other one is open.
- Each game has its own file list for the lobby's version check (`lobby.py`).
- Shared code: `steam_link.cpp` (its two texts are macros, KH2's by default), `dll_bridge.py`, `steam_watch.py`.

## Testing

- `dll/build.ps1 -Targets kh1coop,kh1_proto_test,kh1_story_test` and run both tests: packets, smoothing, motions; scenes and story.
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
  attack, B = jump, left stick = W S Q E. `KH1_BG_BESIDE_KH2=1` allows it beside a running KH2 (the user's wish, 2026-12-31). Y saves on a save point and deletes a file on Load, so the script has no Y.

### Seen in the real game (solo test, 2026-12-30)

- Riku and Kairi stand there with the right textures and light, in Final Rest, the room before it and Traverse Town.
- **Riku and Kairi do all of Sora's moves** on their own bodies: running, the somersault of the jump, landing, the attack combo, also
  after a room change. Same 8 motions as Sora in the measured stretch (4.4 and 2.6 units off on average). Riku's
  Soul Eater points where the Keyblade points.
- They follow smoothly (1.5 units off on average in an open room).
- They come back about 2 s after every room change, also in a room full of enemies.
- F6 within a world, out of a fight, and between two worlds; refused in the menu and at 0 HP, with the message.
- Dying and Continue. No crash; the saves were the same byte for byte afterwards.

Still to see: two PCs, the shared load with a real friend, a long talk, the gummi ship.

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
| True HD 3.0, 2D World Art | - | in the user's Downloads only, not seen installed |
| Open Chest in Battle | same | KSX's 1.0.0.8 is for an old Epic version and writes even when its check fails: not used. Our own script sets the one byte (exe+0x2B5AA3) after checking the code there. Not tried in a fight. |

The difficulty is the host's for both; for Critical both need that mod. The launcher gets them (`kh1_mode.py`): the camera, LuaBackend and
Kairi's face from their makers' GitHub by themselves, by SHA-256; Critical mode and the HD textures from the player's own Nexus download
(Nexus hands files out after a click only). It puts the textures in `<openkh>/mod/kh1/remastered` as loose files, so the game's own files
stay as they are. Chests, talks and Trinity Marks during a fight are built in (`OpenInBattle`), and so is the title skip (`SkipLogos`).

## The safe base (step 1, 2026-12-30)

- **Co-op saves** (`kh1_save.cpp`): `Documents\My Games\KINGDOM HEARTS HD 1.5+2.5 ReMIX\KH1 Coop\KHFM_WW.png`, empty at
  first, with a `.bak` of how it was before each session's first save. KH1 keeps its save file in memory behind one pointer
  (exe+0x22C9DB0; opened by exe+0x11DF40, written by exe+0x11F7B0, one entry stored by exe+0x11F2E0): we open our file as a
  second one and put the pointer on it. While co-op is on, the Steam save can't be written, whatever fails.
- **When it is co-op**: with `START=launcher` in the ini, only if PLAY left `kh1coop.start` (used once, ten minutes) or Steam's
  Join Game started it (`+kh1coop`). Any other start is the plain game with the player's own saves. Within a co-op start the title
  menu decides (below). The solo test uses the player's own saves.
- **Shared PAUSE** (`kh1_pause.cpp`, rule `PauseShare`): PAUSE is a loop in exe+0x17F590, which the game only enters in a fight
  or an event. To follow the other player we call it ourselves with Start "pressed", so it works outside a fight as well.
  Same room only; either player ends it; the full menu stays each player's own.
- **Nobody fights a boss alone** (`BossWait`, `BossFrame` in `kh1_watch.cpp`, asked for 2027-01-01): the scene before a boss waits for both, and with
  a boss alive here and the other player not in this room for 1.5 s (their game closed, the title, elsewhere) ours stands still under "Waiting
  on ... to come here too", with Continue Alone for this fight. Theirs hears it as kAtEvent in battle stance without a scene (`WaitsAtBoss`)
  and says "waits for you at a boss, press F6 to join". Before, the host went on as soon as the closed game was back at the title.
- **Back into Clayton's second half** (`Halves`, `CatchUp` in `kh1_fight.hpp`): the room's script (tz12 set 1) knows the steps 73 and 80 only; at 83
  it fades in and never listens for his end (100, 1), as the game itself never loads the room then. So a latecomer's room loads at step 80, hears the
  word of the first half (101, 1) from us until the scene between the halves starts, that scene is skipped and writes 83 itself. Meanwhile the
  friend sends no story changes, and `field` is false: the other game's boss waits. Played with either player leaving, through to the scenes after the win.
- **Continue and F6**: each game goes back to its own copy, made where its player last came in by a door, so whoever had come by F6 may be in another
  world. If both went down in one room, the one who joined last (`WhoJoined`) goes to the other (`TogetherAgain`), about 5 s later. Down in different rooms:
  both stay. Played at Jafar with the friend as the one who had joined; the host as that one only in the unit tests.
- **Connection lost** (`kh1_watch.cpp`): 3 s of silence. PAUSE is held up, and a panel of ours (`kh1_screen.cpp`) has Continue
  Alone and Title Screen; no pick in the first 1.5 s. Gone by itself when they are back. The same panel says "Waiting for ... to
  load in" when the black screen has waited a second.
- **A step apart** (`StepApart`): out of the same door, each goes half the way to 110 apart, 8 a frame, 45 frames and
  110 in all at most. Nobody in the room or on the way to it: no step.
- Tried in the real game with a stand-in friend: all of the above. Not yet: PAUSE in a real fight, the panel seen
  on the screen (background tests don't show it), two PCs.
- Test: `kh1_friend <port> <code> <file>` stands in for the friend against a real game; `kh1_screen_test` draws the panels.

## Our messages in the game's picture (built and played 2026-12-31)

`kh1_screen.cpp`, as the KH2 mod's screen_text.cpp, so they show in a real Fullscreen game too.

- exe+0xFBBC0 hands a finished picture over, in play, on the title and in PAUSE's own loop: our lines are drawn right before it, above
  the fade to black. exe+0x2CFBF0 draws a text by itself (how, colour A B G R, x, y, letters, size; 512 wide, x 256 is the middle).
  exe+0x17BFE0 darkens the whole picture by 0x4DC718; we lend it for what is behind our lines.
- Only once the letters are loaded (0x2E16BE0). Until then, or if the game doesn't draw, the old panel window says it.
- The game's signs, looked at one by one: 0x5F ! ? & % + - x / * . , (middle dot) : ; ... - (long -) ~ ' " (low ") ( ) [ ] < > (stars, arrows).
- Seen: Connection lost, Waiting on ... to load in (the friend's game slowed down), the title. Not tried: real Fullscreen itself,
  "Your story is further", the Game Over lines in the new look.

## What a late joiner missed (built and played 2026-12-31)

`kh1_late.hpp` (the table: about 150 gifts of scenes, bosses, clams, books, postcards, each with the story mark that proves it) and
`DropsLate` in `kh1_drops.cpp`, as the KH2 mod's late_rewards.cpp. When a story comes over that is further than ours, what it gave
on the way is owed: paid in the field, unless the player has it or it is on its way by itself. Things handed over are taken as well.

- Played: the host's story moved on by seven marks, the friend got 10 things and lost 2 stones at the next load; nothing twice later.
- **The Keyblade** (`MissedKeyblade`): it is in every bag from the start, the script of the town's arrival (command 0x1E5) only puts it in the hand. Whoever
  came later with a save from the islands kept the wooden sword; `GearFrame` has them wear it once Traverse Town has begun (2027-01-01).
- Not covered: things on the floor from Trinity Marks, potions from talks, Pooh's pages, the raft's parts, the journal, the owl's
  presents, a few clams without a mark of their own.

## The title screen (built and played 2026-12-31)

`kh1_title.cpp`, as in the KH2 mod: NEW GAME / LOAD / LOAD (CO-OP) / BACK.

- The title is one function (exe+0x38D9B0) with a step number (0x2EE8BB8) and a row (0x2EE8BB0). It has a fourth row of its own,
  THEATER, once the game has been finished (0x22EC08C). We have it always and it is ours, so **no Theater with the mod on**.
- **LOAD** = the player's Steam save, co-op off: nothing sent or heard, Enemy HP x1, no ninth settings row, the Steam save can be
  written again. The other player's story, EXP and gifts still on their way are thrown away, or they would end up in that save.
- **LOAD (CO-OP)** = the same press for the game's code, with the co-op container in place (`SaveUse`).
- **NEW GAME** asks Single Player / Co-op and waits for the other player **inside the game's own NEW GAME window** (asked for
  2026-12-31). The window (exe+0x30B9F0) goes by a step number (0x2E9C1C8; the one before it at 0x2E9C1CC): 1 difficulty, 2 camera,
  3 vibration, 6 "Proceed?", 7 Yes, 0 back; 4 and 5 have no page. Our question is the vibration's page (exe+0x30B220) with other words
  (`TitleText`) and wider buttons, before step 1; the player's vibration setting is put back. After Yes we hold the window at a step
  with no page and draw its frame and our lines (`DrawWait`) until the other said Yes too (`StartTogether`, "1/2", "2/2"). Circle:
  one page back. Triangle: start alone. The friend takes the host's difficulty before step 7, which gives what Proud gives.
  Somebody who plays already isn't waited for. Who has started goes on saying "ready" until the game runs, or the other waits again.
- **Never hook exe+0x30B740** (the difficulty page): the Critical mode mod checks its code and stays off if it is changed (its
  Difficulty.log says so). "Back" from there is seen in the window instead (step 0 after step 1).
- The row's picture is drawn by us (`kh1_label.hpp`, five languages) and goes to the card instead of `??_title_img140.dds` (the
  THEATER label) in exe+0xF9DB0. No file of the game is changed or shipped.
- Tests: `kh1_title_test` (the rule with lost packets, the pictures; a folder as argument writes them there), `kh1_drops_game`
  (the game's own title code). Seen in two real games: the row's picture, both starting together (0.03 s apart, "1/2" and
  "2/2"), the friend getting the host's difficulty, going back from the wait and from the difficulty.
- **The host's difficulty counts for both**, in a new game and all the time both play (`TakeDifficulty`, `StartPacket.difficulty`, 0.5 s).
  The Critical mode mod keeps Critical as Proud (2) plus one byte of its own, which goes along as difficulty 3. `FindCritical` finds that
  byte by the mod's code, not by a fixed place; a version with other code isn't shared (the log says so). A friend without the mod
  plays on Proud and is told once. Played between two games 2026-12-31: every level, Critical on and off, the friend changing it.

## One Game Over for both (built and played 2026-12-31)

`kh1_over.cpp`, the KH2 mod's rules (its game_over.cpp): Continue starts once both have picked it, Circle takes it back until
both know; Load is the host's, and once the host has loaded a save the friend's own list opens; the friend has no Load then. If the other one plays on, or is gone for 2 s, each picks alone.

- exe+0x18B9B0 opens the menu, 0x18BA00 is asked each frame until its window (0x2E98EE0) is closed and acts on the row (0x2E98EE4:
  0 Continue = mode 0xC, 1 Load = the save list), 0x18BA60 waits for the list (loaded = mode 0x11). We hold 0x18BA00.
- **Continue** puts back the copy of the whole save (exe+0x2DE9360, 0x16C00 bytes) the game makes as a room is entered
  (0x2CF3E0 copies, 0x2CF3C0 puts back). What came from the other player since then goes into that copy too (`kh1_copy.hpp`):
  the story, chests, gifts, what scripts gave, what they picked up in another room. Their EXP from elsewhere is owed again
  (`OwedExp`). What either did in this very room is gone: the room starts again, for both.
- **A scene gone through again** after a Continue gives our player its gift once more, and tells the other game with `Given::again`:
  they take it only if a Continue took theirs back as well (`SceneGifts::Continued`).
- **A save loaded** from the list: the game doesn't leave the room for it, so `StoryLoaded` says it. What was still owed from
  before is dropped if both load. While the list is open no story is sent or taken: the save is in memory before it is closed.
- The option itself says it (`OverText`, text number 0x63): "Continue (0/2)", "Waiting on <name> (1/2)", "Continue (2/2)". The friend's menu
  has no Load while both are down (`HookRows`). The menu stays open meanwhile: a pressed row sets 0x2E98EF8 to 1, which we take back.
- Played: both down in the same room and in different ones (menus 0.0 to 0.1 s apart), Continue together with the same EXP and
  munny after it, the host's Load and then the friend's.

## The story (step 2, 2026-12-30)

- **What a scene is.** A room's script file has numbered programs: 0 is the room itself, the others are scenes, started by
  exe+0x1A38A0; exe+0x2382524 is the one running. Not every scene has a number: a room's own program plays one when it
  opens, and examining something (exe+0x1A1A10, kind 4) can start one. Those count as scenes once PAUSE offers Skip Scene
  (bit 0 of exe+0x2382594). A talk with somebody is each player's own, also if it can be skipped (`OnesOwnTalk`): joined, it put the other
  player beside Tidus, and once into a wall (first playtest). What it changes in the story goes to both as ever.
- **Together:** in the same version of the same room a scene that starts in one game starts in the other within half a
  second, with what it was started at (exe+0x238252C), which scripts ask for. A room's own scene runs in both by itself.
- **The scripts' camera:** a scene started for the other player skips what the touched thing's script did before it. One part matters: taking
  the camera (command 0x201, exe+0x1A75B0, bit 0x400 of exe+0x2382594). Without it the scene stood for ever at its first move of the camera:
  the mushroom in the Secret Place (first playtest), and 54 starts in rooms of di, he, aw, tw. `Pose::holds` bit 6 says it was taken, bit 7 that the gauges were hidden.
- **Waiting:** the script instruction that gives the controls back (exe+0x1A7660) may answer "again next frame", and so does
  ours until the other player has come to the same place (a minute at most). The end of a numbered scene waits as well,
  and a load waits up to 30 s for someone who is still in the scene that led there.
- **Nobody sees a scene alone** (`SceneGate`, built 2026-12-31 after the first playtest, seen between two real games the same day): once a scene says it can be skipped, its
  scripts stand still behind a black screen until the other player has come to its start too (they are told, F6 brings them). Circle goes back to the last
  room, with the story put back to just before the scene. The other player reads "<name> waits to start an event" for as long as it lasts (`WaitedFor`). Not in the Dive, not for a match; on alone if the other one is gone, or is there for 10 s without it.
- **A scene started by talking or examining** (`JoinAsk`, `Pose::reads` bit 1) doesn't pull the other player in from the same room: the
  starter waits, the other one reads "press F6 to join" and joins with F6 or within 300 units. They then talk to the same one themselves (`g_talksFor`):
  one number can be several scenes, by whom it was started at (Riku and Kairi on the beach are both scene 2). After 1.5 s without, by its number.
- **The wait at a scene's end** holds the player (`StandStill`, sora+0x444), and gives up once in all, after a minute (`SceneShare::gaveUp_`).
- **Reading alone** (`Pose::reads` bit 0, `StandsHere`): the other player stays to be seen. All of this played between two games 2027-01-01.
- **Skipping:** the host only. PAUSE's choice sets exe+0x232DF89, taken by the scripts' step (exe+0x1A2320); the friend's
  game sets it when the host's did. Together, the friend's PAUSE has no Skip Scene; alone it does.
- **The Dive to the Heart** is played together since 2027-01-01, scenes, lessons, Shadows and Darkside (two of him fell one after
  the other before). Each player's own, as the KH2 mod has it with the Dream Weapons: which weapon to take and give up (0/0, scenes
  4 and 5: `OwnPick`) and the three questions (room 0/5: `OwnDive`). Who has chosen first waits at scene 6, where the platform breaks, as
  long as the other takes (`AfterPick`); after the questions, on the black screen before 0/4. Each platform opens for both at once
  (`DiveFrame`), and so does the island after it, with no limit: they may be choosing. Silence (2 s) ends it. Nobody has anything to heal with, so one gets up by oneself
  even in the boss fight.
- **Locked commands:** `kCharacters` +0x874 (script commands 0x1E2 to 0x1E4; 8 magic, 0x10 items, 0x20 talk and examine: no prompt at all).
  Room 0 locks all three, room 2 opens talk when one walks up to the door oneself and items when one picks something up. `Unlock`
  does it for whoever was brought along. The green prompt (Y): exe+0x528914 is 4 before somebody to talk to, bit 3 of exe+0x528904 is clear before a thing.
- **Held after a scene:** actor +0x444 (bits 0 and 1) keeps the player still. A scene may leave it set for whatever started it, a chest's
  script say, to clear. Whoever was only brought along has no such script: `LetGo` clears it, a quarter of a second after the scene.
- What is found in it is for both, but for the weapon (`OwnFinds`). F6 doesn't
  work, and Riku or Kairi takes Sora's place in the scenes too: the lessons in fighting are one long scene. The close-ups (the sword, shield and staff taken)
  have a Sora of their own, actor 0x20003 with 408 joints for his face: `SceneOf` gives the twin of each playable joint there.
- **One story:** 0xF6C bytes: script variables (exe+0x2DE9F60, 0xA80; 0x900 on is how far each world is), what stands where,
  trinities and magic (exe+0x2DEAF60, 0x400), each room's version (exe+0x2DEB3CC, 0xEC). The host's is sent when it changes and every
  2 s. The friend's own changes go to the host, which takes a byte if it is still as the friend knew it; how far a world is
  only goes up. Written at the start of a load, or with the other player in another room and no scene running.
- **Right before a scene is joined** it is written too: a door talked about by one player alone opened for them the next time, while
  the other, brought into the "same" scene, got the talk. So at a scene's start the story from just before it goes out first
  (`StoryCalm`), and the friend's changes don't wait for the answer to earlier ones. Played both ways 2026-12-31.
- **A save that is further** than the host's is not touched: "Your story is further", Play their story or Title Screen.
- Level, items, munny and equipment aren't in it. What a scene gives: "What the rooms' scripts give" below.
- Seen in two real games on one PC: opening and its skip, walking into a scene, both final-room scenes, the shared story in both
  directions, the host's game closed and back with an older save. Not seen: the wait at the end of the Dive, a boss's
  scenes, two PCs.
- Two copies on one PC: the text at the top of `tools/re/kh1_bg.py`. `KH1COOP_STORY_LOG` logs scenes and story bytes.

### Destiny Islands (played from day one to Traverse Town between two real games on one PC, 2027-01-01)

- **Where a scene finds them:** before the other player's scene starts here, our player goes to where theirs last walked, and the two who
  talk turn to each other (`StandWhereTheyDid`). What counts for a direction is `kForward`: the game works kYaw out from it.
- **The race** (world 1, room 2, event 3; `kPlayed`) is a scene in which the players run. Both wait at its start and after the finish
  (`WaitsForTheirs`); in between each one plays as themselves. The turning points and the finish are the game's own.
- **The raft's name** (exe+0x2DEAA31, 16 bytes) is the host's. It lies behind the story bytes that both may change (`kStoryHosts`):
  merged like those, two names came out mixed.
- **A place's name by a door** is a text window that the room's script closes. Whoever is taken away by F6 or for a scene took it along, and
  it showed the next room's text of that number for good. `CloseSigns` closes it with the game's own command (exe+0x1B8100).
- **The night cave's scene with Kairi** starts by walking in, whoever does it. Put straight behind its zone, nothing starts.
- Small things left: an examine spot can stay for the other player until the room loads again (the cloth), and whoever picks something
  up doesn't see the other player for about 3 s.

### Traverse Town, first visit (played to its end, step 49, between two real games on one PC, 2027-01-01)

How far its story is: variable B04 (exe+0x2DE9F60+0x904).

- **Scenes that never say they can be skipped** (no bit 0 in kScriptMore) were not waited for: Cid's first scene ran for Sora alone.
  Now a scene also waits at its start if the room opened with it, or if `kStoryScenes` (`kh1_scenes.hpp`) has it. That list and
  `kSmallTalks` were worked out from the rooms' event programs (`.ard`): whoever writes a story variable, takes the camera and is never
  skippable; by hand, two long ones that end in another room (Leon's talk in the hotel).
- **Small talk** ("Let's chat" with Cid) stays one's own: the other player isn't fetched and keeps walking about.
- **In a menu or shop** in the same room somebody isn't late: the scene waits for them without letting go.
- **Two versions of one room are two places.** F6 and "press F6 to join" work from the old First District into the one with Leon. So do the
  enemies: `placeOf` in `kh1_fight.cpp` counts the version too. Without it the game in the old square told the other one that Leon wasn't
  there, he was taken away as a stray, and his scene waited for him for ever, in both games.
- **Status bits 30 and 31** of an actor (`C3254E4D`) come and go by themselves in both games. They don't mean that it is gone.
- **Losing to Leon** is no Game Over but scene 99, and the story goes on from it as after a win. It starts when both are down.
- **Guard Armor** (somebody 401) is three actors with the same whole body: trunk 0x3000B, 0x3000A and 0x30009 for what is off. His own script
  hides the rest of each with bit masks (`kHiddenParts`: which can't be hit, and six for how it is drawn). The copy's script doesn't
  run, so broken limbs stayed in the other player's picture. The game that runs him now tells the masks (`kBossParts`, `TellParts`, when
  they change and every 3 s), kept back as long as his movements are (`PartsLine`).
- **His feet and hands have HP of their own** (12 % and 28 % of his full 700: 84, 84, 196, 196), in his script's memory, worked out
  from his HP as he appears. So has Opposite Armor (somebody 402: 30 % and 15 % of 900). The host's Enemy HP reached only the body; `ScaleLimbs` multiplies them too, both the full
  numbers and what is left.
  All 309 enemy programs were searched for damage taken off anything but the real HP: nobody else does that.
- **Which part a hit struck** (`kHitPart`, -1: none in particular) is written into the record by the caller of exe+0x2BF330, after it has
  returned. It was neither sent nor set, so every hit of the player whose game doesn't run the enemies arrived as one on part 0. 15
  programs ask for it, among them both Armors, Cerberus, Jafar and Parasite Cage. Seen in play: both Armors' limbs, which took nothing from that player.
  `TellFresh` reads it later. The word after it (0x24) counts the victim's hits in a row and is filled in by the game that runs it.
- His script is a program of its own kind: interpreter exe+0x2CC620, commands in two tables (exe+0x529180: 58, exe+0x529530: 167, each a function
  and its number of arguments).
- **What leads to Leon** is counted for both: three rooms seen (variables 108 to 10A, part of the one story) or five enemies beaten. Those
  of this room are in 10B, those of earlier rooms in 10C, both each player's own (`OwnCount`): the rooms' scripts add them up. Beaten
  together, both games count them; beaten elsewhere, `BeatenAlone` tells the other game, which adds them to its 10C.
- **Testing:** a hardware breakpoint taken off while the threads run can stay set in one of them: the game dies later of `80000004`, and
  the crash handler's own fault in mscordacwks.dll hides that. Stop the threads first. The log names such first faults now.

### Wonderland (played from the Rabbit Hole to the keyhole, step 48, between two real games on one PC, 2027-01-01)

How far its story is: variable B07 (exe+0x2DE9F60+0x907). Its rooms' versions are `kRoomSets` 54 to 63.

- **Things of a room that change for good without a scene** (the bed pushed into the wall, a flower given a potion, the lamps) changed only in
  the game of whoever did it: each game has its own copy, and the story's bytes alone move nothing before the room is loaded anew. The other
  game now runs the same script of the same thing (`kh1_deed.hpp`, `HookPrompt` exe+0x1A4D00, `DeedFrame`), as soon as its player is free. A deed is known by
  the bit it leaves (`DeedByte`). Scripts that leave the room (drinking: each player's own size) or hand something out are left out
  (`OwnDeed`). Only for Wonderland so far (`DeedWorld`). An item given is command 0x10000 + the item, and costs only the giver.
- **Between the two hearings** the court's "scene 1" keeps running while one walks freely (`kWalks`): not a scene for us, or the friend is drawn as Sora.
- **The trial** (4/3 version 1, scene 2) is played like the race on Destiny Islands. The five boxes' order is thrown the same in both games
  (`TrialDice`), and one yes counts for both. The friend's goes to the host first, so that two at the same moment agree. Leaving a box closed holds nobody.
  Once it is chosen, what the other player still had open (a question, a text) is answered and passed by itself (`kTextPressed`): both come to the verdict together.
- **The crank tower** has no HP: what its three cranks and the tower can still take are the room script's variables A18, A1C, A20 and A08
  (exe+0x237E124 + 4 * number). `CrankShare` takes each player's hits off in both games.
- **A Continue** and a change of the friend's that the host hadn't taken yet: the friend's game forgot it, the host still took it, and
  a lamp burned in one game only until the next room. The friend takes such a change back now (`StoryFriend::Undone`), and the host drops what waits (`StoryContinued`).
- **The Trickmaster** stood at the same place in both games with the same HP; the reward and the keyhole came to both.
- **Things that ask which spell struck them** (script command 0x1D8: the two plants in the Lotus Forest, candles and fireplaces, two in Traverse Town's Third
  District) remember it in their script alone, and the other player's spell is only shown here. `StruckShare` tells each such hit, the other game runs
  it on its own copy (`kTrigger` kind 2). The plants' chests only appear once a player is near. Plants and fireplace were played; Traverse Town's two were not.
- **Losing the tower fight** is one Game Over for both; Continue goes back to before the trial. Both verdicts were seen.
- **The tea garden:** the chairs are deeds and come to both. The party starts by reading the picture twice, each player for themselves.
- **Testing:** `mem.py warp` takes hexadecimal numbers. An entrance the world doesn't have crashes the game.

### Deep Jungle (played from the arrival to the sealed keyhole, step 110, between two real games on one PC, 2027-01-01)

How far its story is: variable B05 (exe+0x2DE9F60+0x905). World 5; file `tzNN` is room NN-1. Steps: 10 Sabor in the tree house, 23 the tent, 26 to 32 the
six slides, 50 the gorillas, 60 Sabor again, 70 the black fruit, 80 Clayton, 83 the Stealth Sneak, 92 the keyhole, 110 done.

- **Its scenes have no numbers** (`NoNumbers`). A talk is a scene of both once it moves the story on (`StoryMoves`).
- **The first fight with Sabor** ends when the script reads less than 10 HP (`kAskHp`): with either player's, for both (`ScriptHp`).
- **The five gorillas:** two players who save the last two at the same time each know of four. The host's story moves on then (`AllGorillas`).
- **The black fruit** breaks at the fifteenth hit, which the script counts (variable A98): both players' hits are one count (`FruitShare`).
- **The Stealth Sneak** is only a shimmer by actor+0x394, one more of the parts that go to the other game (`kHiddenParts`).
- **No boss is put out or taken away while a scene runs** (`FollowRoom`). A skipped scene runs about 128 times as fast. The Sneak, put out early in the
  friend's game, roared every 0.1 s in it; the file loader waits for silence before it takes in sounds, and the game hung for good.
- **Clayton** can't be hit while he rides. Whoever came into the room first runs him, which may be the friend. His death ends the fight, the Sneak's doesn't.
- **Tarzan** is the party's fourth (3). The scripts count on him in the scenes 83 and 86: without him both games crashed there (exe+0x392828), as a new
  character came in over Donald's model. F6 from another world leaves a guest behind, and nothing in this world brings him back. So whoever has none
  takes the other player's after 3 s in the same world (`GuestAlong`, exe+0x284B20), but not if the story has just taken him from them.
- **Testing:** the states of `day.py` don't hold the party. `tarzan.py` puts him in.

## Fights (step 3, 2026-12-30)

`kh1_fight.cpp` (rules in `kh1_fight.hpp`), `kh1_down.cpp`, `kh1_gauge.cpp`. Seen between two real games on one PC in Agrabah.

- **Who runs a room's enemies:** whoever was in it first; if both or neither, the host. The other game places copies of them,
  100 ms behind: their own step (exe+0x2B7260) is skipped, spawning and removing follow the first game, their attack
  scripts are ended. Somebody in the Game Over menu isn't in the room.
- **Into a fight that has changed since** (`FilesHere`, `LoadLate`, 2027-01-01): 17 rooms load enemies' files one by one in the middle
  (script command 0xB5, exe+0x285EE0; 0xB6 waits for bit 0x2000 of the script state): Clayton and the Sneak, Guard Armor after his
  soldiers, Jafar, Ursula's and Oogie's rooms, the arena. Whoever comes back missed that, and had none of them. Now the game's own loader
  gets them before they are put out. The room's script doesn't know how such a fight ends either: once it is won and the other game waits
  at the next scene in the room's next version, ours goes there by itself (`FightCameLate`, `RoamFrame`).
  - *Places:* files lie in places of 256 KB (`kRecSlot`, `kRecSlots`; table exe+0x2869DD0, 0x50 each: whose it is, then the file's name). A
    record's handle stays when another file comes over its own, so `HasFile` asks the table. A freshly opened room can have people of its
    first scene where the boss goes (0x20003 and 0x20004, Donald and Goofy above Guard Armor's square): loading over them while they stood
    there crashed the game, so they go first (`StandIn`). In the arena `CatchUp` does all this.
  - *A scene in a room we have just come to* (`SceneCast`, `FightCastHere`): its script moves whoever is there, also a beaten boss. F6 into the scene
    after Guard Armor, for somebody who hadn't been in the fight, crashed (exe+0x2A0895, command 0x60: nobody there). The scene waits until
    everybody in the other game's room, beaten ones too, has come out here, 5 s at most, and only within 8 s of coming in.
    Whoever came after the boss was beaten is taken along after that scene (`left` in `RoamFrame`): their room never heard of it, and stayed black.
  - *The party:* that square's script empties the party list (+0x48E) as it opens, and the next scene lets Donald and Goofy join. Whoever
    came back had them beside him but not in the list, and their next level crashed the game (exe+0x272623, its message looks for
    their place). `MateBack` lets them join again. That script hides the party's gauges too, and the other player's goes
    by theirs: `GaugesBack` fades them in.
- **Hits:** a hit on a copy is sent to the game that runs it, and so are the enemies' hits on the other player. The hook on
  exe+0x2BF330 must never return 0: attack scripts read the record without a check (that was a crash). `ForNothing` gives them one
  with no damage and flag 0x20.
- **The end:** when theirs has no HP left, the copy gets its own step back and a last hit, again every 10 frames until it
  lands, so the game itself gives EXP and drops. One that is gone in the frame it is beaten is reported dead for 0.5 s more.
- **EXP** goes to both, in different rooms too (`kExpGift`), the bonus for a parry or a skilled hit as well (`HookAddExp`). Not with EXP Zero on. The game gives none to somebody with 0 HP: what is
  earned while one is knocked out or loading is kept until they are back.
- **Can't be hit** (bit 0x40 of an actor's first field) goes to the copies of all enemies (`WithShown`), 0x200 to bosses' parts only. A Shadow
  sets it as it comes and takes it off later; without that the one who follows hit nothing on the islands' last night.
- **Where enemies come from:** areas of the room (the game's: exe+0x2AACD0 puts them out, exe+0x2D60CA0 the areas Sora is in, a timer each at
  exe+0x2D60CB0 + 0x18 * area - 0xC). Somebody must stand in one; an entrance can lie just outside. An empty room is no fault by itself.
- **One Donald and Goofy**, those of the game that runs the room. What they heal the other player is sent. Their HP and MP go both ways:
  what the other game's pair gains or spends is passed on (`PassOn`, `TakeForMate`).
- **Hit again while falling:** between the last hit and lying there (`kKnockedOut`) exe+0x29BBD0 still takes hits, and one at 0 HP is a
  real death: a Game Over for one player alone, or scene 99 in the Dive. Seen with two Shadows at once; until he lies his hits are
  thrown away (`Falls`, actor flag 0x200). Test: `KH1COOP_TEST_HITS` with id 0 hits one's own player to death in every frame.
- **A message box when a scene starts** stays where it is, half slid in: `CloseForScene` frees it.
- **Knocked out** instead of Game Over while the other player is up, in whatever room: KH1's own knock-out (actor+0x88 bits 0x10
  falling, 0x20 down; +0x3E4 frames left; exe+0x29CA60). Sora has 0 seconds for it in the rules table (exe+0x2D22D30, +0x7C), so
  we write 200 and count ourselves: 30 s, or 6 s after the fight, up with 26 % HP. At once when somebody cures them: Cure
  (exe+0x2A4920 called from 0x2BF021), an item (exe+0x2CD5E0, which does nothing to somebody with full HP, so it is hooked itself).
  In another room nobody can heal: a notice says so.
  HP orbs don't count. Best by their name in the list (below); whoever heals **himself** heals the knocked-out one in the same room along. Both down: Game Over in both.
- **They float while they are out** (`kh1_float.cpp`), as Sora does on the Continue screen. That clip is not in his motion set (0xC8, its
  slot there, is a battle stance in play): it is in the game's own `ex00_o011.evm` (a motion set at +0x10, 300 frames, loops). Loaded
  once, and the actor gets a copy of its list (+0x1D4) and slots (+0x1D8) with it in slot 0x140, free in all of Sora's sets. A looping
  clip never ends the game's "busy" mark, so getting up is started by us (`MotionUp`): 0x44 if his set here has it, on flying (0x75) in Neverland, else the plain
  stance. Most rooms' sets have neither. The last two loop, so the busy mark is taken off as well: in v0.1.0 it stayed, and who had been
  knocked out could walk but not strike, cast or use items until the next room.
- **The last hit** when both are out is given only once he lies (not while still falling): before that the first one down got
  their Game Over 27 s late. He doesn't always feel it (once not for 43 s): after two misses `Dies` does what the game does then.
- **PARTY list** (`kh1_target.cpp`): the other player is the fourth name for Cure and items. The game writes the list anew each
  frame (exe+0x294220) and has room for exactly four actors; the name is the command of somebody who isn't in the party, whose
  text is swapped while it is drawn. Items go through exe+0x2CD780: what they add to the HP and MP of their character is sent.
  A Cure is an attack of kind 0xB, and the game takes no hits for a character of kind 2, so `HookMakeHit` sends its HP. A
  Mega-Potion, Mega-Ether or Megalixir counts for them as well, also from the main menu. The main menu's own list for one
  person's item doesn't have them.
- **The gauge** beside Donald's and Goofy's: the game has five blocks (exe+0x2811A00, 0xDF0 each, switches at exe+0x28119E0);
  the last is next to never used, so it is a copy of a party gauge about them. While they are in another room it looks at a likeness of our
  own Sora with their numbers and face (`PartnerImage`); it used to go whenever one of the two went through a door. The face is
  the picture in a model's file (actor+0x140): three faces side by side (fine, hurt, beaten), exe+0x27F470 draws one.
- **Riku's and Kairi's faces** (`kh1_face.cpp`, `kh1_faces.hpp`): their files have none. Read at each start from the player's own
  `Image/*/Recom.pkg`, nothing is shipped: Riku's three from Re:CoM's own gauge (FO0062, `UK_gauge.imz`), Kairi's portrait from its
  cards (FO0054, `card_n.imz`), cut out, with hurt and beaten shaded by us. No drawn Kairi was found in the Re:CoM and KH2
  pictures looked through. Our own texture object goes to the card with exe+0xF9DB0. 384 pixels a face, with the dark circle of the game's own faces drawn by us. Drawn at 48 instead of 64 (Kairi 42), Sora's too:
  at 64 the hair hides the end of the HP ring (the user's remark).
  `riku.dds` / `kairi.dds` beside the DLL (three faces side by side; 32 bits or DXT1-5) is used instead: for a face from a mod the
  player downloaded. The launcher does that for Napstio's Playable Kairi (`take_kairi_face` in `kh1_mode.py`): after setup
  it offers the host a button to the Nexus page (`_face_card` in launcher.pyw; Nexus gives files only to the player's own click there)
  and waits for the file; at that point and at every PLAY it looks in
  the player's Downloads for a .zip or .kh1pcpatch with "kairi" in its name and takes only her face. Whoever wants to see it needs
  that download themselves; it may not be shipped with ours without permission. Without it: the portrait from Re:CoM.
- **Enemy HP** (Normal, x2, x3; the host's, x2 until they choose, as in the KH2 mod) is a 9th row of the game's settings menu
  (`kh1_config.cpp`). The launcher writes `kh1coop.ini` anew at every PLAY, so the choice is kept in `kh1coop_player.ini` beside it
  (`[player] ENEMY_HP=1..3`; it goes before the same key in `kh1coop.ini`). An enemy already there keeps its HP.
  The screen is exe+0x2FA210 with 8 fixed rows; on another row it only calls the getter 0x2FB300 and the setter 0x2FB3D0, which we
  answer. Rows are 24+1 lines high instead of 26+2 while it runs, or the ninth would reach into the help (from line 300).
  Seen in the game: the row looks like the others; x3 counts in both games from the next enemy on.
- **Bosses** (`IsBoss`: numbers from 400 on, 325 and 329; read from every room's placements).
  - *Knocked out in a boss fight:* no timer, as in KH2: somebody has to heal you, or 6 s after he is beaten.
  - *Beaten* is bit 0x80000 of the status (+0x374), set by the boss's own battle script; he may stay at 1 HP for ever.
  - *His copy never dies by itself.* Bosses take the last hit only between two moves (Guard Armor: up to 14 s late), so the copy
    does what the real one does until that one is gone, and the EXP are sent. At 0 HP a boss may still be fighting (Behemoth),
    so only the bit counts, and the copy keeps 1 HP until then. If the player whose game runs him leaves while he falls, the
    other game's boss takes a last hit and falls by itself (`Slot::falling`); the EXP aren't given twice.
  - *Slow motion:* the boss's script writes 0.1 into exe+0x233FBE4 (`kSpeed`); the copy's game goes along (`kFoeSlow`).
  - *The story:* then he tells the room (exe+0x1A4B00, e.g. 100, 1), and the room's script, which has waited for just that, goes on
    with the scene after the fight. Nearly every boss ends like this. The words are passed on (`kRoomWord`, `RoomWords`: the room hears each
    once); without that the other player stayed behind in the fight.
  - *Testing:* a room has several versions with the same boss, and only one has the script that ends the fight. Traverse Town's Third
    District: version 2 (part 9 of tw03.ard), which starts when somebody walks down into the square. In versions 0 and 1 the
    slow motion never ends, also without the mod: that was the "dark screen".
  - *Seen from the fight to the end in two games (2026-12-30):* Guard Armor, Cave of Wonders Guardian, Cerberus, Oogie Boogie,
    Hook, Phantom, Leon, Behemoth, Chernabog, Riku, Maleficent and her dragon: beaten within 0.2 s of each other,
    positions 2 to 40 units off at about 0.1 s delay. Ursula and Opposite Armor: only the sync, not the end. Not seen:
    Sephiroth, Ice Titan, Kurt Zisa, Ansem. Forced jumps to Sephiroth and twice to Genie Jafar crash also with one
    game alone; reach them by playing.
  - *Jafar* (8/16 version 3, story step +0x908 = 63) and *Genie Jafar* (8/17 version 0, step 80), both seen to the end in two games 2027-01-01, with each
    player leaving and coming back. The Genie whom Jafar orders to attack is character 32, below every enemy: `IsFighter`.
    Genie Jafar's room plays its opening scene again for whoever comes back, as the story moves on only after him: it is skipped (`OpeningMissed`),
    the other game waits until they can move (`BackAtBoss`), and the world's guest joins before the room loads (without Aladdin: exe+0x29E865).
  - *Jumps for tests* (`mem.py warp`) from inside 8/16, 8/17 or 12/6 to the same world crash at exe+0x18316C; the game's own doors don't. Go by another world.
  - *Test switch:* `KH1COOP_TEST_HITS` = a file with "<id in hex> <damage>"; while it is there the game that runs that enemy hits him. `KH1COOP_TEST_MOVE` = a file with "<id in hex> <which script> <1 = at us, 2 = at them>": he does that move once.
    Versions from 15 on have most bosses standing ready without the story.
  - Flashes and shock waves of a boss's attacks: some scripts of his are started in the other game too (`kh1_cast.cpp`), but his main script
    runs in one game only. In the first two-PC playtest the Darkside's copy had no effect at all in 35 s of fighting. So whatever an enemy's
    script makes out of his effect file is told too (`LimitAction` in `kh1_limit.cpp`), and a copy's own are matched with those and end with
    them (`Gone`, `LimitCut`): one glow had stayed for good. Seen with the Darkside on the island 2026-12-31: every attack on both screens, nothing stays.
  - In a scene the follower's enemies are moved by the scene alone (`SceneMoves`): a boss who acts in the scene after his fight was pulled to
    where the other game's stood. Seen after the same fight.
  - The size goes along too (`Foe::scale`): a Shadow in the floor is 0.06 high by its own script, and its copy stayed flat in every attack. His orbs and munny come out there only.
- **Spells, and what enemies throw** (`kh1_cast.cpp`, played between two real games on one PC 2026-12-31). A copy only mirrors motions, so
  fire balls and breaths were missing on the other screen. Every spell of the party begins in exe+0x28F140 (`kCast`), every script an
  enemy starts beside its motions in 0x28F0A0 (`kMove`). Those calls are told to the other game (`kCastNews`) and made there again on the
  copy, a pose delay later. The copy's hits count for nothing there; what they hit is still said by the caster's game.
  - The script wants a party member's block (`+0x148`, `kFighter`), which the partner's figure hasn't: it gets a borrowed one while
    its script runs (`Lent`). There is no way to call a script off; it ends by itself when it sees its owner is gone.
  - *Aero:* the wind that stays around somebody isn't started by the copy's script (it asks for things only a party member has), so `Wind`
    starts and ends it from what the other game says (`Pose::holds` bit 1). So it is there too for a player who walks in later.
  - Seen: all seven spells, both ways, as Kairi; Donald's and Goofy's; Wyverns in Hollow Bastion, Pot Spiders in Agrabah; Hook,
    Riku, Cerberus and Oogie to the end. In a fight every hit counted once in both games.
  - Not told: a script given something outside the enemy's own file (the log says "not told"; none seen so far).
- **Special attacks** (`kh1_limit.cpp`): their effects come out of the packs of `xl_limit.dat`. The caster's game names every such effect that
  is there; the other one makes the same, moves them along, and removes what is no longer named (`kEffectGone`).
  - *Ragnarok* (played 2026-12-31, both ways): only offered while the enemy is at least 160 above the player (exe+0x28D176). Combo, sphere and the
    shots of "Impact" are seen by both; the friend's shots cost an ordinary enemy their HP once each. Riku in Hollow Bastion loses nothing to
    the shots, also when the host fires them: that is the game.
- **Summons** (`kh1_summon.cpp`, all six played between two real games on one PC 2026-12-31). The creature belongs to the game of its caller:
  it fights there, its hits count as the caller's. The other game loads the same two bundles (`xs_<name>.dat`, `.dbt`) and shows it without an AI.
  - *Which motions:* a creature changes its motion sets while it is out, so its own game says which of the four it goes by.
  - *Tinker Bell* is an effect, not an actor: she comes across with the effects.
  - *Both summoning at once:* the end of any first bundle sets the loading step (exe+0x298C8F4) back to 1, also when it is the other player's.
    The own summon then waited forever; `HookPictures` keeps the step.
- **The partner's `g_tries`** counts refusals only. It once counted every spawn: after three scenes or summons in a room nobody came back.
- **Leaving a boss's room in his slow motion:** the speed stayed at 0.1 and the screen black; `kh1_roam.cpp` sets it back to 1 and F6 waits.
- Oogie Boogie: both lose, both vote Continue, the fight starts again in both games. A forced jump into his room a second time in
  one session crashes the game, also with all of the mod's hooks but the save ones switched off.
- Not seen: two PCs. `KH1COOP_FIGHT_LOG` logs every enemy, hit and EXP.
- Testing by writing HP into the game: a value over 0 gets a knocked-out player up. Twice it looked like a bug of ours.

### Grabs (`kh1_grab.cpp`, 2026-12-31)

The engine has no grab. An enemy's attack script *lends* its victim a set of motions out of the enemy's own file (command 113,
exe+0x2BA8C0: the set is found by the victim's character number), plays the first of them (motion 0xC8) and the game gives the
victim's own set back at the first motion the lent one hasn't got. Our figure of the other player has number 200, for which the
table has nothing (it read far behind its end): it now counts as Sora there. Users: ex_2040 (Bouncywild), ex_2450, he_3010 (Ice
Titan), ex_1630 (Ansem), ex_2420 (Neoshadow).

- The copy's script runs in both games, so mostly each plays the grab by itself. A main script (Neoshadow) runs only where the
  enemy is run: that game sends `kGrabbed`, and the other puts its own Sora into it if nothing did within 250 ms.
- `Pose::lender` names the enemy whose set a player wears, so the other game's figure plays the same motion from the same set.

### Whom enemies go for (`kh1_prey.cpp`, 2026-12-31)

Most ask the game (exe+0x2B8250), which counts the figure. About 60 scripts ask for "party member 0" instead (command 4,
exe+0x2B9ED0), so only the player whose game runs them was ever attacked. Each enemy now picks one of the two for 8 s: the
nearer, one time in four the other. The pick goes along with its attacks (`Told::atYou`).

### Matches in the arena (Olympus cups, 2026-12-31)

To the game a match is one long scene (0x18 in the bits at exe+0x23AB2D0, without the "controls taken" bit): `InMatch()`. Each
round is a program of the room (1, 2, 3...), between two rounds runs program 20, which loads the next round's enemies (records
have a group, +0x58; exe+0x287DE0 loads one) and starts it. 99 and 98 are a defeat and the way out.

- Both games play the programs by themselves; at the end of 20 and before the controls come back they wait for each other.
- **Donald and Goofy** are moved by the scene itself in both games while one runs. As copies they never did their win poses, for
  whose end the scene waits: it stood for 60 s.
- **Both down** ends in the defeat in both games: straight to the function Sora's death leads to (exe+0x1C43D0), as no last hit is
  felt there. One lost game takes the other along.
- **Coming to a match that goes on** (F6): the first round starts by itself, its enemies gone; `CatchUp` loads the group of the
  round they are in and starts that. If they are between two rounds, it goes to that scene.
- If ours is through with a round and theirs isn't, it waits at the end of 20.
- **While a round's enemies load nobody is put out** (`FilesHere`, `PutOut`): records and places name the files before they are there, and a spawn then
  crashed (exe+0x1D5C0B, 2027-01-01). And only enemies of the round both are in.
- **The matches before the cups** (the room's version 0, the cups are 9): rounds 1 to 7, scenes 10 and on between them (10 the win, 12 and 14 Phil's
  talks). The game doesn't mark them as a match (`InMatch` is false), and each scene loads the files of what comes next: starting Phil's talk by
  itself crashed (exe+0x1DBE94, Phil's files weren't there). So whoever comes back plays the rounds from the first, empty ones, seconds each,
  and `MatchLate` holds the scripts of their round while the other player is between two, or they would win rounds ahead (2027-01-01).
- **A whole cup** (entrance 5) was played to its end 2026-12-31: eight rounds, the talk, Hercules, the scene after it with Riku in it, its prize in both bags.
- **The final against Hercules** is Sora's alone: after the talk the game takes Donald and Goofy out by loading the room anew. All enemies are gone at once
  then, and a copy spawned in that moment reads files that are being thrown away (a crash, 2026-12-31): nothing of ours is spawned from the moment another
  room is asked for (`RoomCloses`).
- **His barrels:** he can only be hurt after a thrown one has hit him. They have no drops, so breaking one wasn't told: `HookGone`, `kEmpty`. A barrel's
  hit counts for whoever threw it, also when the other game runs him (`IsBarrel` in `kh1_fight.cpp`). A barrel (Y lifts, A throws) leaves him 1 HP
  at least: the last hit is a weapon's. They all come back when none is left. Carried barrels are each player's own picture.
- **The gauges** fade out for the win poses (kGaugeLight, kGaugeFade) and so does the other player's (`Fade` in `kh1_gauge.cpp`). It looks at an image of
  their character (`PartnerImage`), as that one is away during scenes.

## Drops and chests (step 5, 2026-12-30; played between two real games on one PC 2026-12-31)

`kh1_drops.cpp`, rules in `kh1_drops.hpp`. Messages go on the sword hits' line, so none is lost or counted twice.

- **Enemies drop once for both.** Their scripts drop through exe+0x2ABC40 (a list: seven numbers of orbs, three items with a
  chance each). The game that runs the room rolls it, with its own party's luck abilities, and tells the other one, which
  puts out the very same. What the other game's copy of the enemy would drop is left out.
- **Munny and items either player picks up are paid to both** and vanish from both floors. Each drop has a number and both
  games keep the same books of it (`DropBooks`): both took the last one at the same moment = one each, not two.
- **HP and MP orbs** heal whoever takes them; the other player's stay on their floor.
- **Chests** (exe+0x2B58E0): the item, gummi block, munny or ability to both, open in both, and the other player's chest fades
  away if they stand in that room. With a full bag a chest stays shut, as in the game, also for the other player.
- Only the places where the game picks something up are watched, so buying, selling and using are never shared.
- **Pots, crates and barrels** (protocol 9): each game counts its own hits, whoever is first breaks the thing. All four places where
  the game breaks one call exe+0x2ABBB0; there we roll its row of the table, put it out and send it with the thing's number
  (`kBroken`). The other game puts out the same and takes its own away without a blast; one carried by its player stays and
  is empty. Both within 3 s: the host's drop counts, the friend's orbs on the floor are renamed to it (`BrokenThings`).
  Played: pots in Agrabah have the same number in both and go in both; what was in them went to both. Barrels: in the arena (above).
- **Things that hand over an item** when hit or when Sora comes near (exe+0x2C1110, 0x2C11A0) give it once as well: the other
  game's one fades or is taken too, and both get the item.
- **What a room's script puts on the floor** (command 0x22A, exe+0x1B1000: 650 places in 29 rooms, Trinity marks, Atlantica's
  clams...; built 2026-12-31, offline only) is one drop as well, matched by the script's instruction (`ScriptDrops`): the first
  game to run it puts it out in both, the other one's own run adds nothing. Second time here = second time there; a room loaded
  again starts anew. Before that both games' sets lay there and each paid both players.
  To look at in the game: a Trinity mark with both there; things both can set off by themselves.

### What the rooms' scripts give (built 2026-12-31, offline only)

A script word is the kind of instruction in its top byte (0x09 = put a number on the stack, 0x18 = call a command) and a number;
the commands are the 764 pointers at exe+0x4FA870. Searched in all 236 rooms: four of them give or take something for good.

| Command | Does | Used |
|---|---|---|
| 0x102, exe+0x1AC700 | item, how many: into the bag; less than 0 = out of it (a key item handed over) | about 130 places |
| 0x247, exe+0x1B13E0 | a reward by its number: item or ability, mostly for bosses | about 80 |
| 0x1A0, exe+0x1AEE50 | item into someone's pockets | the Dive, Deep Jungle's start |
| 0x1BC, exe+0x1AF190 | munny | 500 in Traverse Town |

`SceneGifts` (kh1_drops.hpp): in a scene together both games run the script and give their own. What only one was there for goes
to the other too, once they walk around freely (3 s later if they are in that very room: their own script may still give it).
Doing the very same thing again before the story has come over gives nothing more. What a script takes goes from both, as the
story it moves on is both's. The Dive's choices are left out (`OwnFinds`).

A gift is known by whose script gives it and at which instruction (`kThreadOf`, `kThreadAt`), not by the item alone. What is picked up
from the ground by a script vanishes in the other game too (`kPicked`), also when a long scene lies between. Two things of one kind that
lie apart (`Apart`, 150) count once each: with coconuts that fall at random, each player's own counts.

- To look at in the game: a boss's reward with both there and with one elsewhere, a key item from a talk with both in the room,
  handing one over, the found line for it.

Tests: `kh1_drops_test` (20,000 runs of crossing pickups) and `kh1_drops_game <exe>`: the real drop, pickup and chest functions
of the player's exe, mapped as data, one program being both players in turn. No game, no network.

### Buy 4 Partner (`kh1_shop.cpp`)

After an item is chosen the shop asks who it is for: Sora, Donald, Goofy, Stock, Cancel (weapons and the like: only Stock and
Cancel). While the other player is here, "Riku" or "Kairi" stands behind Stock: we pay, they get it. The list is built at
exe+0x1C9C60; our line is the game's own Stock line with other letters, and the shop's code sees the purchase as one for
Stock (exe+0x3012C0), so price, checks and sounds are its own. How many we have ourselves doesn't matter. What they have no
room for (99) comes back into the buyer's bag; the munny is not paid back. Gummi blocks can't be bought for them.

The name keeps the spaces before it, so it stands under the others; the box is made for `+0x44` lines, one more with ours (`HookOpenBox`).
Played: a Potion for Riku, the host paid 60, the bags were right.

**Whose find it was:** what comes from the other player has their name behind it in the game's found line, "Potion (Buddy)"
(`HookDrawFound`): the line's entry has a brightness of its own (a hair over 1) as its mark, and the item's text is exchanged while it is
drawn. Room for 20 letters; long names are cut. Gummi blocks have no such line: a notice says so.

Not yet played: a gift while they are in a menu, a full bag, a boss's orbs, Trinity marks.

## Around the game (built 2026-12-31)

- **F3** (`kh1_diag.cpp`, window and texts from the KH2 mod's diag_hud.cpp): connection, ping, loss, rooms, enemies, FPS. The numbers
  come from the poses themselves: each has a number and repeats the newest time heard from the other game (`LinkMeter`).
- **Achievements** (`kh1_steam.cpp`): the game gets Steam's user statistics with our table; unlocks and changes are answered
  "done" while co-op is on. Settings `ACHIEVEMENTS` and `DIAG_HUD` go under `[player]` in `kh1coop_player.ini`.
- **No logos** (`SkipLogos` in `kh1_title.cpp`): the title's steps 4 to 0x11 load and show three pictures, 300 frames each. All
  steps still run, with one frame for each picture; the last one waits until no look at the saves is under way (0x2EE8F50 = 0).
  The menu's opening (0x1A) is cut short once, the way a press does it. Only when the game starts, and only started for co-op.
- The link's version is `kVersion` in `kh1_proto.hpp`: both players need the same build.

## Worlds that change Sora (played between two real games on one PC, 2026-12-31)

- **Bodies:** `xa_nm_0000` in Halloween Town, `xa_lm_0000` in Atlantica (tail joints 3 to 39). Sora shows in them on the other screen. Riku and
  Kairi get a mer-form there: their own upper body, and Sora's tail drawn as a second drawing (`MerPairs` in `kh1_retarget.hpp`).
- **Motions:** the shown player uses the set the room has loaded for our own Sora (`RoomMotions`). He has another one in some worlds
  (`xa_ex_0010_pp/pc/tz/he/ew_lb.mset`), with moves the full set lacks: flying in Neverland is 0x75 to 0x7B.
- **Flying and swimming:** actor+0x70 = 8 (`kMoveState`), or the copy hangs one step of falling, 20 units, below its player. Sent in `Pose::holds`.
- **Floating while knocked out:** `ex00_o011.evm` has a second set for the tail (+0x4040). In the air he is knocked out with motion 0x8D, and that set has no
  "gets up" (0x44): he just flies on.
- **The main menu's figure** sits at no fixed address: it is the actor-less one with the model of the room's Sora while the menu is open.
- **A world's guest** (Ariel, Jack, Peter Pan: the fourth byte of the party, 6 to 8) stays behind when F6 goes to another world (exe+0x2856B0), as with
  the gummi ship. Back in his world he joins again if the other player has him (`GuestAlong`). With the wrong guest along, the scene in Neverland's clock tower crashed the game (exe+0x29E865), with one player and no friend too.
- **The Phantom** (clock tower, entrance 0x1F, set 1), and with him any enemy whose own program makes effects:
  - His heart, whose colour says what hurts him, the numbers of his count and the glow on who he counts for exist only in the game that runs him.
    Everything made out of an enemy's effect file (+0x68) in the actors' own step (exe+0x298940) is told to the other game (`kFoe` in `kh1_limit.cpp`).
    What an attack or a hit makes isn't: both play that. If an attack puts out something that makes effects by itself (Oogie), both have it: `MadeHere`.
  - His count takes Donald or Goofy out of the fight (exe+0x2BB310, status bit 0x10000000). The game that runs him decides, the other follows.
  - Once both are gone he counts for the player, and his script calls a Game Over by itself (exe+0x2BC7A0), whatever HP there is. The player whose game
    runs him is knocked out instead while the other is up, and can be cured.

## What they wear (played between two real games on one PC, 2026-12-31)

- **The other player's own Keyblade** (`kh1_blade.cpp`): Sora has 22, each a file (`xw_ex_5010.wpn` and on; names at exe+0x2D22D40+0x94F8, 0x58 apart). What he
  wears is the item in kCharacters+0x36; the item's record (+6) has the Keyblade's number, which is sent. Its mesh is loaded into our memory in every room and
  hung on the shown player. The game's step for a weapon's HD textures (exe+0x287360) only knows its own three places and crashes for any other: `HookTextures`.
  Riku's own sword stands for the Kingdom Key (number 1), and only while Sora has that in his hand (`RikusSword`). Any other weapon (2 to 4: the dream's, 5: the
  wooden sword, then the Keyblades) is in his hand itself, and his sword's joints (187 to 201) are shrunk to nothing; while the file is on its way he has his own.
- **Donald and Goofy have one set of gear and abilities** (`kh1_gear.hpp` the rules, `kh1_gear.cpp` the game; world guests too). The host's counts at first; then
  whatever either player changes in their menu goes to both when it closes. Two menus at once: only the pieces somebody changed are taken over.
  - Only what is worn is shared. The game counts worn pieces in the bag too, and shows max(0, bag - worn) as free (exe+0x2E8770): nothing is lost or doubled.
  - exe+0x286720 (item, done) puts a weapon in somebody's hand, as the menu does; exe+0x2A5AE0 (actor) works the numbers out anew.
  - Their item slots stay each save's own. How abilities are ordered too.
  - Tests: `kh1_gear_test` (3000 runs with lost packets and menus at any time). In the game: staff and accessory by the real menus, 80 swaps in a row.
    Not played: abilities through the menu (only the rules are tested), a guest's gear.

## Being seen and heard (built 2026-12-31; seen in the game only where it says so)

Each has a setting in `kh1coop.ini`; 0 turns it off.

- **Beside Sora in story scenes** (`kh1_twin.hpp` where, `TwinFrame` in `kh1_partner.cpp`; `CUTSCENE_TWIN`): in a scene both see, Sora
  is drawn a second time with Riku's or Kairi's body, a step beside him. The place is chosen when a shot puts Sora somewhere and kept
  until the next. Not in a scene that has a Riku or Kairi of its own within 1500 of Sora; one further away or parked at 0, 0 doesn't count
  (Kairi's talks on the islands' beach, seen in both games 2027-01-01). Seen in both games 2026-12-31 (the beach behind the last door).
- **IN MENU** (`kh1_tag.cpp`): a sign in the manner of the game's LOCK ON! (`TagSign`) over a player whose main menu is open, placed with the picture's camera (exe+0x299BB70, 0x299BBB0; kDraw's own matrix is
  the shadow's half of the time). Drawn with the routine that darkens the picture (exe+0x17BFE0),
  strip by strip. Seen in the game 2026-12-31. Heights count downwards, in the world and in the picture; the letters have a grid of their own (`LettersX`,
  `LettersY`), and the fill routine (exe+0x17A640) counts in 1/16 of real pixels.
- **In the main menu and on the Status screen** (`kh1_menu.cpp`; `MENU_FRIEND`): while one of the menu's functions runs, the party's list is one
  longer, by a character with the other player's sheet. Box, figure and Status page seen in the game 2026-12-31. Nothing of it stays when the function is done.
  Donald and Goofy are the host's (`LentMates`): the host also sends their sheets (`SheetPacket::who`), and the friend's menu has those and the
  numbers worked out from them while one of its functions runs. The friend's own sheets, which their save keeps, stay as they are. Seen
  2027-01-01 with levels 40, 35, 37 against 1, 1, 1: boxes and Status pages the same in both games.
- **Standing in the menu** (`MotionShown`): who opens the menu while running is shown standing, as in KH2.
- **Shouts** (`kh1_voice.cpp`, `kh1_voice.hpp`; `BATTLE_VOICE`): the game asks exe+0x290080 for a line by number, only for our own Sora. The number goes with
  the pose and is said for the other player here. Riku has 20 lines in `xa_ex_1560.mdls` (0-10 attacks, 11-14 hurt, 15-19 talk). Kairi has none anywhere.
  Both directions asked for and said in the game 2026-12-31 (by the log: nobody has listened yet).
  Music (exe+0x178580; `SongFrame` logs each change as "music: ..."): a room has a song for peace (slot 0) and one for fights
  (slot 1); the fight's comes on within 1200 of a live enemy. A scene can bring others: the Dive's boss room has music132 and, for
  the Shadows, the empty music137 (silent in the game itself); 132 goes on through the boss. Riku's shouts are filed under slot 0
  as well, and clearing that slot for a scene's song then ended the song: `HookClear` takes them out first (2027-01-01).
  In the Dive to the Heart the game itself has no battle voices loaded (every entry of exe+0x2D37270 is -1): nobody shouts there.
- **Sound** (`kh1_sound.cpp`; `SOUND_GUARD`): KH2's sound_guard; KH1 has the same engine (pointer at exe+0x2F11930).

- **Save points** (`HookSolid`, `NearExamined` in `kh1_roam.cpp`): the "Save" prompt reaches about 50 units, and two players push each other 60 to 90 apart,
  so only one could ever save. The other player isn't solid within 160 of something that can be examined.
- **Each kind of message has a tag of its own**, all listed in `kh1_proto.hpp`, checked by the compiler (`TagsDiffer`). Two features once shared one: flights
  never heard of each other, and the story stopped going over.

## Gummi flights (`kh1_gummi.cpp`, played between two real games on one PC 2026-12-31)

Mode 7 is the world map and the flight; mode 8 and 9 the garage. Its screens are small tasks. The flight's (exe+0x23FA30) loads the
course and waits for that load by asking exe+0x20ECF0: there we hold it until the other player has the same course loaded. Somebody
still on the world map gets 10 s to come along, and a line there says where the other one is off to.

- The ship itself only moves in x and y (exe+0x26ABB80); the course goes past it, `along` says how far. So their ship is drawn at
  their place on the course as seen from ours: a point of the path (exe+0x247570) through the course's matrix.
- exe+0x235CA0 draws the ship out of the list of blocks (exe+0x268C780) and the matrix (exe+0x26A8710), at once. It is called a second
  time with theirs in both places. Not if the frame's room for drawing might not do (`RoomFor`), or if a block isn't in our game.
- The design goes over in parts of 64 blocks (`ShipPacket`), again every 3 s.
- **Enemies:** a course numbers everything on it, the same in both games. exe+0x246360 (number, matrix, kind of shot) is the game's routine for a hit: damage,
  score, prize. Our hits go over in `FirePacket` (the last 16, repeated) and run through it there, if that enemy is there too. So a kill counts for both, and
  each game rolls its own prize, as in KH2.
- **Their shots** are effects only (`ShowShots`, up to 24 at a time): nothing is hit twice.
- **PAUSE** in a flight is a menu of its own (Continue, Select World; kind 7 at exe+0x232DFA4, its step at 0x232DFB8), not the rooms'. While both fly the same
  course it opens and closes for both: where ours differs from what is shared, `FlightPause` presses Start.
- **Their ship's HP** is a bar with their name at the bottom left (`GummiDraw`): exe+0x26A995C of 0x26A9B60, sent with each `FlightPacket`.
- Each player's own: the ship's HP, being shot down, the way out (Select World: the other one flies on). Setting: `GUMMI_TOGETHER`.
- Seen: taking off together, both ships, kills and score the same, their shots, the pause both ways, the HP bar, one leaving, arriving together.
  Not seen: two different ship designs, a mission (Y on the map).

## Known limits

- **The friend is Riku or Kairi on their own screen** (`OwnFrame`, `HookDraw` in `kh1_partner.cpp`): the game plays with Sora, and as he is drawn
  (exe+0x1D4070) his joints are carried over to the other body. Kairi's Keyblade is Sora drawn a second time with only the
  weapon's joints (280 to 292) at her hand. In story scenes the one who acts is Sora, as only he moves his face, and Riku or Kairi stands beside him ("Being seen"); at chests and in talks not. In Atlantica
  both have a mer-form (next section). The big gauge has their face too. The main menu shows Riku or Kairi
  as well, with their name in place of "Sora" (`OwnName` in `kh1_target.cpp`, `HookText` in `kh1_config.cpp`).
- Neither blinks or moves the mouth; their hair doesn't swing by itself.
- Riku's model always has Soul Eater (`xa_ex_1560.mdls`); it is shown while Sora has the Kingdom Key in his hand, and shrunk to nothing
  otherwise (`RikusSword`): empty hands before he gets it, the dream's weapon or the wooden sword as Sora holds them. `xa_ex_1010.mdls` is him with the wooden sword,
  `xa_ex_1011.mdls` probably another version of that. All three have the same skeleton.
- Doors are each player's own. F6 brings you to the other player.
- An enemy's scripts are shown in the other game ("Spells, and what enemies throw"), and so are the effects of his own program ("Worlds that change Sora", the Phantom); effects that hang on his motions alone may still be missing.
- A wall or a big object pushes the copy aside in the solo test, because it stands a step beside where you were.

## Roadmap

The goal: it plays like the KH2 co-op. Menus may look like KH1's own. **[KH1_FEATURES.md](KH1_FEATURES.md) has every
KH2 rule and what KH1 has of it**; this is only the order. Built so far: steps 2 to 4 below (4 without the target list), F6, the shared load, joined / left / event messages.

1. Two PCs, by Steam and by lobby code (the solo test is done).
2. The waiting message on the black screen, the step apart, the combat pause,
   the connection-lost screen. Co-op saves in a file of their own come here too: before anything changes a save.
3. Cutscenes together, story progress to both saves, events both accept.
4. Enemies, Donald and Goofy, the other player's HP on the HUD, healing each other, down instead of dead, Enemy HP.
5. Bosses.
6. Chests for both, Buy 4 Partner.
7. NEW GAME > Co-op and LOAD (CO-OP) on the title screen: built and played 2026-12-31 ("The title screen").
8. Cups, extra bosses, the worlds' own games, Gummi flights.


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

## Riku's own moves (built, seen in the real game 2027-01-02)

Riku used to move like Sora. Now his common moves are his own, read from the player's own *Re:Chain of Memories*
(`PL0101.ANN` and `PL0101.MDL` in `Recom.pkg`, the same package his faces come from). Nothing of it ships with the mod.
Without that package, or with `RIKU_MOVES=0` in the ini, he moves as before.

Why it fits: Re:CoM's Riku rests in the same pose as KH1's (metres there, centimetres here), so a clip needs no bending. A joint is
`rest_kh1 * (inverse(rest_recom) * now_recom)`. KH1 Sora's motions are also Re:CoM Sora's clips at twice the frame rate, and Re:CoM's
action tables list Sora's and Riku's clips row by row. So: KH1 motion -> Re:CoM Sora clip (matched by pose) -> Riku's clip in that row.

- `kh1_riku.hpp`: the table `kMoves` (motion slot, variant, clip, loops), reading the files, baking, blending. Needs no game.
- `kh1_riku.cpp`: finds the files, bakes in a thread, and is asked once for every drawn Riku.
- One-shot moves follow Sora's share of the motion, so a hit lands when Sora's would; loops run at their own pace. 100 ms blend.
- His own: standing, walking, running, jumping, falling, landing, the combo, the roll, some hits, being down.
- Still Sora's, bent onto his body: ladders, hanging, magic, guard, finishers from abilities, swimming, flying, other hits, scenes.
- Matched by length and table row only, not by pose: running, High Jump; the plain-hands walk matched loosely.

Skeleton: +0x0F0 is where he stands, +0x130 the base matrix, whose place already has the motion's own travel (+0x100) taken off.
Use the place at +0x0F0 with the base's turn, otherwise he slides backwards in attacks. Joints without skin in the draw queue are junk.

The trail of a swing (exe+0x33A430 makes it, 0x33AF90 adds to it each frame) asks 0x29EB20 where the weapon's hilt and tip are. For
its four questions (`kTrailAsks`) `HookWhere` carries the answer from Sora's hand over to Riku's, as he was last drawn. Everything
else that asks, hits among it, gets the game's own answer: what a swing reaches is still Sora's.

Seen between two games on one PC (on v0.2.9, Destiny Islands and Traverse Town): standing, running, jumping, landing, the ground combo and
an air attack, his battle stance, sword and trail; the combo in a real fight (Guard Armor), the roll (a handspring), a room change in
mid-swing, both down and Continue. Not seen yet: being hit from close by, Atlantica and Halloween Town, two PCs.
On the other player's screen: the game makes trails for party members only, so `TrailFrame` (kh1_partner.cpp) makes it for the shown
figure. It starts when its motion sets `kSaysTrail` in `kMotionSays` and fades when that goes off, with the effects of the Keyblade
that figure holds (`BladeEffects`). Nothing is sent for it (kh1_limit.cpp only names effects made in a limit or in an enemy's own step).
Seen both ways between two games on one PC 2027-01-02, on the ground and in the air, with the Kingdom Key, Jungle King and Three Wishes; not seen in a limit.

Tests: `kh1_riku_test <Recom.hed> <xa_ex_1560.mdls>`; the harness plays any motions with `KH1_SLOTS=<hex,...>` and prints the
skeleton's fields with `KH1_SKEL=1`.

## HD textures

The user's HD textures (TieuLink's) are patched into the game's own packages with KHPCPatchManager, not an OpenKH mod. On
2026-12-30 KH2 and BBS had them and KH1's five `kh1_*.pkg` were still the originals. KH1's version:
https://www.nexusmods.com/kingdomheartsfinalmix/mods/4 (a `.kh1pcpatch`). The DLL loads its characters through the game's own
file loader, which finds HD textures in the packages, so patched ones should show without a change here: not seen yet. We
don't ship that mod; it is TieuLink's.

## Credits

Kairi's drawn face, for those who put it there as `kairi.dds` (not included): [Playable Kairi](https://www.nexusmods.com/kingdomheartsfinalmix/mods/107)
by Napstio, portraits by lucas_lincognito and KataKazai.

Addresses and method: [KHPCSpeedrunTools](https://github.com/Denhonator/KHPCSpeedrunTools) (Unlicense),
[KH1-LUA-LIBRARY](https://github.com/gaithern/KH1-LUA-LIBRARY) (MIT; how to load and spawn a character),
[KH1FM-Memory-Map](https://github.com/HydroSulphide/KH1FM-Memory-Map) (GPL-3.0),
[diptych](https://github.com/TristanAdams03/diptych) (GPL-3.0-or-later). Package format: OpenKH (Apache-2.0).
