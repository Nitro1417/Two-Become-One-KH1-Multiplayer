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
| A black wait says why: "Waiting for <name> to load in / to finish the scene / to come here too" | wait_screen | load wait only: works against a stand-in friend 2026-12-30 |
| The two players are set a step apart after a load, so they don't push each other | spawn_step | works against a stand-in friend 2026-12-30 |
| Names and notices in the game: joined, left, went down, at a story event | notices | part: not "went down" |
| Smooth movement of the other player | avatar_link, puppet | seen |
| The other player's own weapon, in this world's look | copy_blade | - |
| Their HP on the HUD with their face; KO face when down | party_hud | - |
| Their box and model on the pause menu's top screen | menu_sora | - |
| Their voice in battle | roxas_voice | - |
| Only the **combat pause** is shared. The full menu stays each player's own and stops nobody else | pause_sync | works against a stand-in friend 2026-12-30 |
| Connection lost: a screen with Continue Alone / Title Screen, closes by itself when they are back | link_watch, link_menu | works against a stand-in friend 2026-12-30 |

## Story

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| A cutscene starts in both games together; the faster player waits at its end | load_barrier, scene_sync | - |
| Only the host skips; the friend's game skips with it. Both can pause it | skip_sync, pause_sync | - |
| The other player stands next to you in story scenes (option) | cutscene_twin | - |
| Apart: "<name> is at a story event: press F6 to join", for 60 s | free_roam | part: shown once; a long talk may count as an event |
| Events a player accepts (a talk, a world's entrance, a challenge) wait until both accepted | scene_sync | - |
| A story fight that ends or fails for one ends for both; its timers and counters are the host's | scene_sync, mission_sync | - |
| Story either player makes reaches the other's save; a save from another playthrough is asked about, not overwritten | story_sync | - |

## Fights

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| Same room: one set of enemies, run by the host's game. Either player's hits count, and either sets off a spawn | world_sync, world_mirror, spawn_sync | - |
| Walking into the other's fight: it goes on as it was, killed enemies stay dead (the host's game takes it over) | world_sync (handover) | - |
| Different rooms: each game runs its own enemies | world_sync | as the game is |
| Enemies and bosses go for the nearer player | aggro | - |
| A boss's grab or special move plays on the player it caught; some moves play for both | grab_sync, shared_move, reaction_sync | - |
| The other player's spells, special attacks and summons are seen, with effects | motion_mirror, limit_sync, summon_sync | part: normal attacks |
| Donald and Goofy: one shared pair, the host's; same gear in both games; they heal the other player too | world_sync, gear_share, companion_heal | - |
| The other player is in the target list for Cure and items | target_row | - |
| 0 HP = down: up after 30 s or 6 s after the fight, with 26% HP; at once with a Cure or an item | downed | - |
| Boss fights: no timer, someone has to heal you | downed | - |
| Both down = Game Over; the host picks Continue / Load for both | game_over | - |
| Mickey's rescue | mickey_sync | KH1 has none |
| Enemy HP in the game's settings menu: Normal, x2, x3; the host's choice counts for both | coop_menus | - |

## Items and saves

| KH2's rule | KH2 file | KH1 |
| --- | --- | --- |
| A chest either player opens gives its item to both and stays open in both | story_sync | - |
| EXP from a kill goes to both, whoever landed it. **KH1: not to a player who has EXP Zero on** | world_sync | - |
| Munny either player picks up goes to both; spending it only costs the one who spends (KH1: user's rule) | savesync.py (classic mode) | - |
| Drops either player picks up go to both (KH1: user's rule) | savesync.py (classic mode) | - |
| Each player's own: level, equipment, abilities, and what they buy, sell or make | story_sync, savesync.py | as the game is |
| "Buy 4 Partner" in the shop: you pay, they get it | coop_menus | - |
| NEW GAME > Co-op: starts for both once both said Yes ("1/2"), with the host's difficulty | new_game_menu | - |
| LOAD (CO-OP) on the title screen; co-op saves are a file of their own | title_menu, coop_save | own file: works against a stand-in friend 2026-12-30; no title entry |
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
| F3: panel with ping, loss and enemies | diag_hud | - |
| Steam achievements off while co-op is set up (option) | kh2coop | - |
| Straight to the title screen, no intro logos | intro skip | - |
| Crash notes in the log | crash_log | done |
| A stuck sound engine is restarted | sound_guard | - (check whether KH1 needs it) |

## What only KH1 has

- **Riku and Kairi on their own player's screen**: needs a model swap. Decided: host Sora, friend Riku or Kairi.
- **Worlds that change Sora** (Atlantica, Halloween Town) and flying in Neverland: Riku and Kairi need a look and motions.
- **The story's own Riku and Kairi** in scenes and fights while the friend plays them: open.
- **Trinity Marks** need Donald and Goofy: with one shared pair, a mark one player uses opens for both.
- **Special attacks** (Sonic Blade, Ars Arcanum, Strike Raid, Ragnarok) and dodge roll, guard, glide.
- **Olympus cups**, the Final Mix bosses, the 100 Acre Wood and Deep Jungle's games: one by one, after bosses.
- **Gummi flights**: KH2 flies both together (gummi_flight). KH1's come last; until then each flies their own.

Not needed: Drive Forms, reaction commands and Limits as KH2 has them.
