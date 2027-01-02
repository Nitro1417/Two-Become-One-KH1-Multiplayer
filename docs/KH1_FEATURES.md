# KH1 co-op: the KH2 mod's features, one by one

Made from the KH2 mod itself (2026-12-29: every `dll/src/dll` module, README, launcher options). KH1 follows KH2's rule
unless a line says otherwise. **Check this list before planning or building a KH1 feature**, and read the KH2 file named.

State: `seen` = works in the real game (solo test); `done` = built, not yet seen in the real game; `part`; `-` = not built.

## Being together

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| Free roam: each player goes anywhere, in any world. A door never takes the other one along | free_roam, follow | done |
| F6 loads the other player's room (KH1: the version of it your own story is at) | free_roam | seen |
| Loading into the same room together: both leave the black screen at once (5 s at most) | load_barrier | done |
| A black wait says why: "Waiting for <name> to load in / to finish the scene / to come here too" | wait_screen | all three built; "come here too" (end of the Dive) not seen yet |
| The two players are set a step apart after a load, so they don't push each other | spawn_step | works against a stand-in friend 2026-12-30 |
| (KH1 only) Riku moves with his own animations | - | works between two real games on one PC 2027-01-02 (kh1_riku.cpp): stance, run, jump, combo, trail; roll, hits and other Keyblades not seen yet |
| Names and notices in the game: joined, left, went down, at a story event | notices | built: joined, left, story event seen; "is down" and "Knocked out" with the other player's name played 2026-12-31 (against a boss it also says to heal them: that line not yet seen) |
| Smooth movement of the other player | avatar_link, puppet | seen |
| The other player's own weapon, in this world's look | copy_blade | done and played 2026-12-31 (kh1_blade.cpp) |
| Their HP on the HUD with their face; KO face when down | party_hud | works between two real games on one PC 2026-12-30: HP, MP, faces of Riku, Kairi and Sora, hurt and KO face |
| Their box and model on the pause menu's top screen | menu_sora | works between two real games on one PC 2026-12-31 (kh1_menu.cpp) |
| Their voice in battle | roxas_voice | works between two real games on one PC 2026-12-31 by the log (kh1_voice.cpp); nobody has listened yet. Riku has his own lines; the game has no battle lines of Kairi's, so she is quiet |
| Only the **combat pause** is shared. The full menu stays each player's own and stops nobody else | pause_sync | works against a stand-in friend 2026-12-30 |
| Connection lost: a screen with Continue Alone / Title Screen, closes by itself when they are back | link_watch, link_menu | works against a stand-in friend 2026-12-30 |

## Story

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| A cutscene starts in both games together; the faster player waits at its end | load_barrier, scene_sync | works between two real games on one PC 2026-12-30; the Dive too since 2027-01-01 (own picks, its fights and finds are shared) |
| Only the host skips; the friend's game skips with it. Both can pause it | skip_sync, pause_sync | works between two real games on one PC 2026-12-30 |
| The other player stands next to you in story scenes (option) | cutscene_twin | seen in both real games 2026-12-31 (kh1_twin.hpp, kh1_partner.cpp): Riku or Kairi, unless the scene has its own |
| Apart: "<name> is at a story event: press F6 to join", for 60 s | free_roam | part: shown once |
| Events a player accepts (a talk, a world's entrance, a challenge) wait until both accepted | scene_sync | done 2026-12-31 (`SceneGate`): every scene that can be skipped waits at its start, black, until both are there; Circle goes back to the last room. The other one reads "<name> waits to start an event" (KH2's words), again every 15 s, in the Dive "is waiting for you: choose and go on". A plain talk is each player's own. Challenges: - |
| A story fight that ends or fails for one ends for both; its timers and counters are the host's | scene_sync, mission_sync | part: the Olympus cups, played 2026-12-31: rounds, a defeat, coming to one that goes on (F6), one cup to its end and prize. Other cups, solo and time matches, other timed fights: not yet played |
| Story either player makes reaches the other's save; a save from another playthrough is asked about, not overwritten | story_sync | works between two real games on one PC 2026-12-30; since 2026-12-31 also right before a scene is joined, so both see the same version of it. What a scene gives: see Items |

## Fights

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| Same room: one set of enemies, run by the host's game. Either player's hits count, and either sets off a spawn | world_sync, world_mirror, spawn_sync | differs: run by whoever was in the room first. works between two real games on one PC 2026-12-30 (Agrabah) |
| Walking into the other's fight: it goes on as it was, killed enemies stay dead (the host's game takes it over) | world_sync (handover) | works between two real games on one PC 2026-12-30; who was there first keeps running it |
| Different rooms: each game runs its own enemies | world_sync | works between two real games on one PC 2026-12-30 |
| Enemies and bosses go for the nearer player | aggro | about 60 enemies' scripts only ever went for the player whose game runs them: now they pick one of the two (kh1_prey.cpp). The others: the game's own choice (exe+0x2B8250) counts the other player like one of the party: checked 2026-12-31 on the game's code, the nearer one, never one knocked out. How often it takes the nearest, second or farthest is each enemy's own, as in the plain game |
| A boss's grab or special move plays on the player it caught; some moves play for both | grab_sync, shared_move, reaction_sync | done 2026-12-31 (kh1_grab.cpp, kh1_cast.cpp): tried between two real games on one PC with the test switch; not yet seen by chance in a fight |
| The other player's spells, special attacks and summons are seen, with effects | motion_mirror, limit_sync, summon_sync | part: normal attacks, all seven spells, Donald's and Goofy's spells and enemies' shots work between two real games on one PC 2026-12-31 (kh1_cast.cpp); all five special attacks and all six summons too |
| Donald and Goofy: one shared pair, the host's; same gear in both games; they heal the other player too | world_sync, gear_share, companion_heal | part: one shared pair and its healing works between two real games on one PC 2026-12-30; it is the pair of who runs the room; same gear: - (needs KH1's equipment menu seen running first; KH2's rules at the top of gear_share.cpp) same gear and abilities in both games played 2026-12-31 (kh1_gear.cpp) |
| The other player is in the target list for Cure and items | target_row | works between two real games on one PC 2026-12-30: Cure, Potion, Ether, Elixir, the Mega items, getting them up |
| 0 HP = down: up after 30 s or 6 s after the fight, with 26% HP; at once with a Cure or an item | downed | works between two real games on one PC 2026-12-31, in any room; floating as on the Continue screen |
| Boss fights: no timer, someone has to heal you | downed | done |
| Continue keeps what came from the other player, and a scene gone through again gives nobody anything twice; a loaded save takes nothing over from before | game_over, story_sync | works between two real games on one PC 2026-12-31 (kh1_over.cpp) |
| Both down = Game Over; Continue needs both, the count is in the option itself ("Continue (1/2)"); Load is the host's alone (the friend's menu has no Load) and opens the friend's list too; alone there = own pick | game_over | works between two real games on one PC 2026-12-31 (kh1_over.cpp) |
| Mickey's rescue | mickey_sync | KH1 has none |
| Enemy HP in the game's settings menu: Normal, x2, x3; the host's choice counts for both | coop_menus | works between two real games on one PC 2026-12-31 (kh1_config.cpp) |

## Items and saves

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| A chest either player opens gives its item to both and stays open in both | story_sync | works between two real games on one PC 2026-12-31; the found line has the finder's name |
| What a scene, a talk or a boss gives (items, abilities, munny) goes to both, once each; a key item handed over goes from both | - | built 2026-12-31 (kh1_drops.cpp), tested on the game's code, not yet played |
| EXP from a kill goes to both, whoever landed it. **KH1: not to a player who has EXP Zero on** | world_sync | works between two real games on one PC 2026-12-30, also in different rooms or knocked out |
| Munny either player picks up goes to both; spending it only costs the one who spends (KH1: user's rule) | savesync.py (classic mode) | works between two real games on one PC 2026-12-31 |
| Drops either player picks up go to both (KH1: user's rule) | savesync.py (classic mode) | works between two real games on one PC 2026-12-31: enemies' items, pots; what rooms' scripts drop: tested on the game's code only |
| Each player's own: level, equipment, abilities, and what they buy, sell or make | story_sync, savesync.py | as the game is |
| "Buy 4 Partner" in the shop: you pay, they get it | coop_menus | works between two real games on one PC 2026-12-31: the partner's name in the shop's "who is it for" list |
| NEW GAME > Co-op: starts for both once both said Yes ("1/2"), with the host's difficulty; the host's difficulty (Critical mod too) counts for both the whole time | new_game_menu | works between two real games on one PC 2026-12-31 (kh1_title.cpp) |
| LOAD (CO-OP) on the title screen; co-op saves are a file of their own | title_menu, coop_save | works between two real games on one PC 2026-12-31 |
| Solo saves can't be written while co-op is on | save_guard | works against a stand-in friend 2026-12-30 |

Sharing pickups needs **one set of drops** for both games (the host's), gone for both once taken: with a set in each game,
as KH2's DLL has it, everything would count twice. A sale or a purchase must not look like a pickup (`savesync.py` tells
them apart by the item count changing with the munny). HP and MP orbs heal the player who takes them, as in KH2.
Whether a player has EXP Zero on is read in that player's own game when the kill's EXP arrives.

## Around the game

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| Launcher: PLAY, lobby with Ready, Steam friend or code, names, INSTALL, updates, Copy logs | launcher | done |
| Only the same co-op version plays together | avatar_link | done |
| F3: panel with ping, loss and enemies | diag_hud | built 2026-12-31 (kh1_diag.cpp; `DIAG_HUD=1` shows it from the start), drawn to a picture, not yet seen over the game |
| Steam achievements off while co-op is on (option `ACHIEVEMENTS=1`); single player counts as always | kh2coop | built 2026-12-31 (kh1_steam.cpp), tested against a stand-in for Steam, not yet played |
| Straight to the title screen, no intro logos | intro skip | works in the real game 2026-12-31 (kh1_title.cpp) |
| Crash notes in the log | crash_log | done |
| A stuck sound engine is restarted | sound_guard | built 2026-12-31 (kh1_sound.cpp), not yet tried in the game |

## New in the KH2 mod since this list was made (looked through again 2026-12-31, KH2 v1.0.9)

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| Whoever joins later, or missed a scene, still gets what the story gave without them (items, boss bonuses) | late_rewards | done, played 2026-12-31 (kh1_late.hpp) |
| A small sign over a player whose menu is open | menu_tag | seen in the game 2026-12-31 (kh1_tag.cpp) |
| The other player's page on the Status screen: level, EXP, HP, MP, AP, stats | status_peer | seen in the game 2026-12-31 (kh1_menu.cpp) |
| The other player on the room map | map_marker | not needed: KH1 has no room map |
| Messages drawn in the game's own picture, so they show in real Fullscreen too | screen_text | done, played 2026-12-31 (kh1_screen.cpp); real Fullscreen itself not tried |

## What only KH1 has

- **Riku and Kairi on their own player's screen**: needs a model swap. Decided: host Sora, friend Riku or Kairi.
- **Worlds that change Sora** (Atlantica, Halloween Town) and flying in Neverland: done and played 2026-12-31, the Phantom too.
- **The story's own Riku and Kairi** in scenes and fights while the friend plays them: open.
- **Trinity Marks** need Donald and Goofy: with one shared pair, a mark one player uses opens for both.
- **Special attacks** and **summons** are seen by both, played 2026-12-31. Dodge roll, guard and glide come with the motions.
- **Olympus cups**: one played from start to prize 2026-12-31, also defeat and coming to one that goes on. The Final Mix bosses, the 100 Acre Wood and
  Deep Jungle's games: open.
- **Gummi flights**: played between two real games on one PC 2026-12-31 (kh1_gummi.cpp). The start waits for the other player, and their ship as they built it
  flies along with its HP bar. Kills, score and PAUSE count for both, and you see them fire.

Not needed: Drive Forms, reaction commands and Limits as KH2 has them.
