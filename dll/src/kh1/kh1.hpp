#pragma once
// KH1 co-op DLL: what its files share. kh1_main.cpp starts everything; kh1_link.cpp talks to the other game;
// kh1_partner.cpp shows the other player; kh1_roam.cpp is F6, waiting for each other on loads and the messages.
#include <cstdint>
#include <cstring>
#include <string>

#include "kh1_game.hpp"
#include "kh1_proto.hpp"

namespace kh1coop {

void Log(const char* fmt, ...);
std::uintptr_t Exe();                                         // the exe's base, 0 = not a KH1 we know: do nothing
bool Setting(const char* key, char* out, unsigned size);      // [kh1coop] key= in kh1coop.ini, false = not there
void KeepSetting(const char* key, const char* value);          // what the player chose in the game, in kh1coop_player.ini
bool Hook(const game::Function& f, void* detour, void** original);

template <typename T>
T Read(std::uintptr_t at) {
    T v;
    std::memcpy(&v, reinterpret_cast<const void*>(at), sizeof(T));
    return v;
}
template <typename T>
void Write(std::uintptr_t at, T v) {
    std::memcpy(reinterpret_cast<void*>(at), &v, sizeof(T));
}
template <typename F>
F Call(const game::Function& f) {
    return reinterpret_cast<F>(Exe() + f.at);
}

Pose LocalPose(std::uint32_t nowMs);      // what this game's own player is doing (kh1_main.cpp)

void LinkInit(Character mine, bool host);
void LinkFrame(const Pose& mine, std::uint32_t nowMs);
bool LinkPartner(std::uint32_t nowMs, Pose* out);  // the other player's pose to show now; false = not connected
const Pose* LinkNewest();                          // the last thing heard of them, not smoothed; null = not connected
std::uint32_t LinkPeerAgeMs();
bool LinkHost();
void LinkUse(bool on);                              // off: nothing is sent or heard
void LinkSend(const void* data, int len);  // signed, may get lost
const LinkMeter& LinkQuality();
bool LinkSteam();
bool LinkSetUp();                          // the settings are complete and the connection could be opened
const char* PeerName();   // also after they left

// Puts `to` where the exe has a function of another DLL; returns the one before, null = it has none of that name.
void* PatchImport(const char* dll, const char* name, std::uint16_t ordinal, void* to);
void AchievementsInit();         // none are unlocked in co-op (kh1_steam.cpp)
void DiagInit();                 // the F3 panel (kh1_diag.cpp)
void DiagFrame(const Pose& mine, std::uint32_t nowMs);
struct FoeCount { int here, copies; };
FoeCount FightCount();

bool BackgroundF6();    // its F6
void BackgroundInit();  // test mode without window focus or real input (kh1_background.cpp); off in normal play

bool PartnerInit();
void PartnerFrame(const Pose* partner, const Pose& mine, std::uint32_t nowMs);  // null = nobody to show

bool PlaysInScene();             // a scene to the game, but our player runs around in it (kPlayed)
bool SpotPlays();                // that wait is for the start of one
bool PlayWaits();                // ours is over, theirs isn't
bool InScene();                  // a story scene is running, or a talk
bool StoryTalks();  // to somebody, which is each player's own
std::uint32_t JustTouched();  // the thing of the room our player has walked into in the last second, 0 = none
struct Matrix;
void TagInit();
void TagOpen(bool open);          // every frame: their menu is open
void TagSeen(std::uintptr_t actor, const Matrix* joints, int count);  // they are being drawn
void TagDraw();                   // into the picture, before our lines
void ScreenLetters(const char* text, int x, int y, int size, std::uint32_t colour);  // the game's, x their middle
bool SceneTogether();
void GummiInit();
void GummiDraw();                  // only while the game draws
void PictureFill(float left, float top, float right, float bottom, std::uint32_t colour);  // likewise; of 512 by 448
void PictureTitle(const char* text, float left, float right, float middle, float high, float light, std::uint32_t above, std::uint32_t below);  // slanted capitals (TagFont)
void NoticeDraw();                 // likewise
void PictureLetters(const char* text, float x, float y, int size, std::uint32_t colour);   // their middle; size 14 = small
bool FlightPaused();
bool FlyingTogether();             // both fly the same course
void GummiFrame(std::uint32_t nowMs);
bool GummiHeard(const void* data, int len);
void VoiceInit();
void VoiceTell(Pose* mine);
void VoiceFrame(const Pose* partner);  // null = not connected
struct Body {
    Character who;
    std::uintptr_t file;  // what it comes from
};
Body OwnBody();      // what they see themselves as: Sora until the other's file is there
Body PartnerBody();
void SoundFrame();                // a stuck sound engine is started again
void MenuInit();
void MenuFrame(std::uint32_t nowMs);
bool MenuHeard(const void* data, int len);
bool MenuFigure(std::uintptr_t skeleton);  // the other player's, in the main menu            // a story scene, with the other player in the room
bool InMatch();                  // a match in the arena
bool InRound();                  // ... or one of the first ones there, before the cups
bool ChestOpens();               // our player is at a chest: the game takes the controls, as in a scene
void GearFrame(const Pose& mine, std::uint32_t nowMs);  // Donald's and Goofy's gear is one set (kh1_gear.cpp)
bool GearHeard(const void* data, int len);
bool BladeInit();
std::uint8_t BladeOurs();         // which Keyblade our player wears, from 1; 0 = none (kh1_blade.cpp)
void BladeFrame(std::uint8_t theirs, std::uint32_t room, std::uint32_t nowMs);
std::uintptr_t BladeEffects();    // and what makes its trail
void TrailEnd();                  // (kh1_partner.cpp) the trail of their swing is taken away
std::uintptr_t BladeTheirs();     // its mesh once it is loaded, 0 = the same as ours or not there
bool Holds();                    // our player has the Keyblade out
// A second character shown the same way, for kh1_summon.cpp: its files' and its record's places in our memory.
struct Extra {
    static constexpr std::uint32_t kExtraId = 0x00027FF1;
    std::uintptr_t record = 0, model = 0, motions = 0, actor = 0, first = 0, second = 0;  // of a creature: its two bundles,
    std::uintptr_t effects = 0, calling = 0;                                     // and the effects in the second and in the first
};
inline Extra g_extra;
bool MakeReady(std::uintptr_t file, std::uint32_t size, bool motions);  // a file that just came in; false = not one we know
std::uintptr_t SpawnShown(std::uint32_t id, std::uintptr_t record, std::uintptr_t model, const Pose& p);  // 0 = refused
void MoveShown(std::uintptr_t actor, const Pose& p);
void PlayShown(std::uintptr_t actor, std::uint16_t motion, float blend);
// Whom an enemy goes for (kh1_prey.cpp).
void PreyInit();
class PreyScope {  // whose script runs now, 0 = no enemy's
public:
    explicit PreyScope(std::uintptr_t foe);
    ~PreyScope();
    PreyScope(const PreyScope&) = delete;
    PreyScope& operator=(const PreyScope&) = delete;

private:
    std::uintptr_t before_;
};
bool PreyThem(std::uintptr_t foe);              // the other player rather than ours
void PreyTold(std::uintptr_t foe, bool them);   // the other game says so
// Attacks that take hold of a player (kh1_grab.cpp).
enum class Grab { kNo, kPlays, kAgain };  // the figure gets the pose's motion; it has the right one already; as if it had none yet
bool GrabInit();
std::uint32_t GrabbedBy();                                        // Pose::lender
Grab GrabFrame(std::uintptr_t actor, const Pose& p, std::uint16_t before);
bool GrabMoves(std::uintptr_t actor, std::uint32_t motion);       // a script may give the figure this motion
void GrabHeard(const void* data);
void GrabTest(std::uintptr_t by, std::uintptr_t victim);         // for tests only
void GrabLate(std::uint32_t nowMs);                               // each frame
void GrabEnds(std::uintptr_t actor);                              // their own motions again
std::uintptr_t PartnerActor();   // their character in this room, 0 = none
bool RoomCloses();               // nothing may be spawned any more
bool IsPartner(std::uintptr_t actor);  // that one, or its image
std::uintptr_t PartnerImage(const Pose& mine);  // what their gauge and face look at, also while that one is away or in another room; 0 = nobody
void PartnerNumbers(const Pose& p);  // its battle numbers, to be hit by
std::uintptr_t PartnerSpace();   // 0x4000 bytes the game can have handles of, 0 = none

void FightInit(bool solo);      // one set of enemies for both (kh1_fight.cpp)
void FightPlace(Pose* mine);
void FightFrame(const Pose& mine, std::uint32_t nowMs);
void FightLastHit(std::uintptr_t actor);  // one that nobody survives
int EnemyHp();                              // 1 to 3 times: the host's choice
void SetEnemyHp(int times);
int FightGroup();     // of the room's groups of enemies the one the other player fights, 0 = none; -1 = others are still here
bool FightFollows();  // the other player's game runs the enemies here
bool FightCastHere(); // everybody in their room is in ours too, or we have waited long enough: a scene with them can begin
bool FightMateStands(int who);  // Donald (1) or Goofy (2) in our room
bool FightCameLate(); // our player came into this fight after a scene that changed it: our room doesn't know how it ends
bool FightBoss();                           // a boss fight in our room: knocked out, one has to be healed
bool FightCatchesUp();                      // we came into the second half of a fight, and our room is still on its way there
void RoamContinued();                       // Continue after a Game Over: both are to go on in the same place
bool FightTheirBoss();  // the other player's game tells of a boss in its room
void FightHeal(int hp);                    // the other player gets HP from us
void FightMp(int mp);                      // or MP
bool FightHeard(const void* data, int len);  // a packet that is no Pose; false = not ours

bool FightTogether();                       // both players are in this room
bool FightRuns();                           // our game runs its enemies
void FightTell(std::uint32_t kind, const void* data, int size);  // surely, once: kDropped to kSceneGave

// Who somebody is, for the other game: the sender's player and the other one, Donald and the others by who they are, enemies by id.
constexpr std::uint32_t kNameMe = 1, kNameYou = 2, kNameSummoned = 3, kNameMates = 0x10;  // summoned: by the sender
std::uint32_t FightName(std::uintptr_t actor);   // 0 = nobody both games know
std::uint32_t FightWithEffects(std::uintptr_t data);  // the enemy whose file of effects that is
std::uintptr_t FightNamed(std::uint32_t name);   // a name from the other game

void CastInit();                // the other player's spells are seen (kh1_cast.cpp)
void CastFrame(const Pose& mine, std::uint32_t nowMs);
void CastHeard(const void* data);
void LimitInit();               // ... and the blaze of their special attacks (kh1_limit.cpp)
void LimitFrame(const Pose& mine, std::uint32_t nowMs);
bool LimitHeard(const void* data, int len);
void LimitDropCreature();
std::uint32_t LimitAction(std::uint32_t(__fastcall* step)(std::uintptr_t), std::uintptr_t task);  // a script of somebody's, a frame: its effects are told
void LimitCut(std::uint32_t owner);  // that enemy's scripts are cut off here
void SummonInit();
void SummonFrame(const Pose& mine, std::uint32_t nowMs);  // whom they have summoned (kh1_summon.cpp)
bool SummonHeard(const void* data, int len);
bool CastShows(std::uintptr_t actor);  // what this one does is a spell we have begun for the other game
std::uint32_t CastStep(std::uintptr_t actor, std::uint32_t(__fastcall* step)(std::uintptr_t), std::uintptr_t task);
bool CastBusy(std::uintptr_t actor);   // that script is running this moment: its motions are left out

void DropsInit();               // drops and chests count for both (kh1_drops.cpp)
void DropsFrame(const Pose& mine);
void DropsHeard(std::uint32_t kind, const void* data);

void ShopInit();                // buying something for the other player (kh1_shop.cpp)

void ConfigInit();              // Enemy HP in the game's settings menu (kh1_config.cpp)

void DownInit();                // knocked out instead of a Game Over (kh1_down.cpp)
void DownFrame(const Pose& mine, std::uint32_t nowMs);
bool Down();                    // we are
void GiveHp(int hp);            // to our Sora, knocked out or not
void GiveMp(int mp);

constexpr std::uint32_t kLies = 0x43, kFloats = 0x140;  // motions: the game's own of somebody knocked out; ours
void FloatFrame(const Pose& mine, std::uint32_t nowMs);  // gets the second one (kh1_float.cpp)
bool HasMotion(std::uintptr_t actor, std::uint32_t motion);  // his set here has a clip for it
bool CanFloat(std::uintptr_t actor, bool ours);         // it can be played now; ours: our player's Sora, not the other's

void TargetInit();              // the other player in the PARTY list for Cure and items (kh1_target.cpp)
bool ItemForAll();              // one for everybody is being used, them included

void GaugeInit();               // the other player's HP beside the party's (kh1_gauge.cpp)
void GaugeFrame(const Pose& mine);
void GaugesBack();               // the party's light up again
bool GaugeAlarm();              // it warns: their HP are low
void FaceInit();                // the face in it (kh1_face.cpp)
void OwnFace(Character who);    // each frame: our own player's
void OwnName(Character mine);   // each frame: "Sora" in the menus
void GiveFace(std::uintptr_t actor, Character who);  // each frame, to the other player's character
std::uint32_t FaceAway(Character who);  // handle of their picture while they are elsewhere, 0 = none

void SaveInit(bool coop);  // the co-op save file instead of the player's own (kh1_save.cpp)
void SaveFrame();
bool SaveUse(bool coop);     // on the title screen: from now on these; false = the co-op ones can't be used

struct Matrix;
struct FileJoint;
namespace riku { class Figure; }
std::wstring RecomPackage();                        // its .hed among the player's own files, or nothing
void RikuInit();                                    // his own moves, out of Re:Chain of Memories (kh1_riku.cpp)
void RikuBody(const FileJoint* joints, int count);  // his body is here
bool RikuPose(riku::Figure* figure, std::uintptr_t actor, std::uintptr_t skeleton, Matrix* joints);  // his own move instead of Sora's pose; false: left as it was

struct Screen;
bool CoopOn();             // false: LOAD or a single player game was picked, everything is as without us
bool OverTheirs();         // the other player is at a Game Over
bool OverLoading();        // the save list is open at a Game Over: the story in memory may be half another save's
void StoryLoaded();        // our player loaded a save out of a Game Over: the game never leaves the room for that
void StoryContinued();     // Continue has put the copy of the save back
void StoryForget();        // co-op is off from now on: nothing of the other player's may still come
void FightCopied();        // the game has copied the save: a room is entered
void FightContinued();     // and Continue has put that copy back
void FightForget();
void DropsCopied();        // as FightCopied, FightContinued
void DropsContinued();
void DropsForget();
void DropsLate(const std::uint8_t* before, const std::uint8_t* after);  // our story, and as it came from the other game: its gifts
void DropsLoaded();                                                    // another save from here on
void TitleInit();          // co-op on the title screen (kh1_title.cpp)
void TitleFrame(std::uint32_t nowMs);
bool TitleHeard(const void* data, int len);
bool TitleScreen(Screen* s);  // it has something to show
bool TitleWaits(Screen* s);   // the same for what is in the NEW GAME window
const std::uint8_t* TitleText(int id);  // our words for one of the menus' texts, or null
void OverInit();           // one Game Over for both (kh1_over.cpp)
void OverFrame(const Pose& mine, std::uint32_t nowMs);
bool OverHeard(const void* data, int len);
const std::uint8_t* OverText(int id);  // as TitleText, for the Game Over menu's options
bool GummiScreen(Screen* s);

void FrameWork();          // everything we do in a frame (kh1_main.cpp)

bool PauseInit();
void PausePlace(Pose* mine);
void PauseFrame(const Pose* peer, const Pose& mine);
void PauseHold(bool on);        // keeps the game paused, whatever Start does
bool PauseHeldUp();             // it is, because of that
std::uint32_t TakeButtons();    // what was pressed since the last call

void WatchFrame(std::uint32_t nowMs);  // the waiting message and the connection-lost screen (kh1_watch.cpp)
bool WaitsForBoss();  // our game stands still in a boss fight until the other player is in the room
std::uint32_t LoadHeldMs();            // how long the black screen has waited for the other player, 0 = it doesn't
void GoToTitle();                      // now, or nothing if it can't be done yet: ask again

void StoryInit(bool solo);
void StoryPlace(Pose* mine);
void StoryFrame(const Pose& mine, std::uint32_t nowMs);
void StoryHeard(const void* data, int len);  // a packet that is no Pose
std::uint32_t SceneHeldMs();                 // how long we have waited at a scene's end for the other player, 0 = we don't
std::uint32_t SpotHeldMs();                  // ... at a scene's start (SceneGate)
bool SpotAfterPick();                        // ... the other player is still choosing their weapons: nobody goes on alone
void SpotLeave();                            // our player doesn't want to wait: back to the last room, or on alone if there is none
void CloseSigns();                          // a place's name by a door: our player is taken away from there, without its script
bool RoamCanGoBack();
bool RoamGoBack();                           // to the room we were in before this one
std::uint32_t ComingMs(const Pose* peer);    // at a load: they aren't here yet but will come; for how long to wait
bool StillInScene(const Pose* peer);
bool StoryJoinAsked();                       // the other player started a scene in our room and waits (JoinAsk)
bool StoryJoin();                            // our player joins it; false: nobody asked
bool StoryAsks();                            // our save is further than the host's: the player has to agree (StoryAgree)
void StoryAgree();

void RoamInit(bool solo);
void RoamPlace(Pose* mine, std::uint32_t nowMs);   // fills in flags and entrance
void RoamFrame(const Pose* peer, const Pose& mine, std::uint32_t nowMs);
constexpr char kKnockedOutTitle[] = "Knocked out";
void Notice(const char* title, const char* line1, const char* line2 = nullptr, std::uint32_t until = 0);  // shown once the player can see it

}  // namespace kh1coop
