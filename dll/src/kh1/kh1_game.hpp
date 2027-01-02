#pragma once
// KH1 Final Mix, Steam Global 1.0.0.2: every address we use, as offsets from the exe's base. How each was found and
// what is proven in the running game: docs/KH1.md.
// Sources: the globals are from Denhonator's KHPCSpeedrunTools (Unlicense) and gaithern's KH1-LUA-LIBRARY (MIT), which
// also showed how a character is loaded and built (spawn_enemy.lua); the rest is read from the exe.
#include <cstddef>
#include <cstdint>

namespace kh1coop::game {

constexpr char kExe[] = "KINGDOM HEARTS FINAL MIX.exe";
constexpr std::uint32_t kImageSize = 0x2F91000;

constexpr std::uintptr_t kWorld = 0x233FE84;       // u32, what the room loader reads
constexpr std::uintptr_t kRoom = 0x233FE8C;        // u32
constexpr std::uintptr_t kInCutscene = 0x23AB2D0;  // u32, not 0 also while talking and in a room change
constexpr std::uintptr_t kInGummi = 0x5075A8;      // u32
constexpr std::uintptr_t kAppMode = 0x233FBC0;     // u32: 5 = in a room, 3 title, 7 and 9 gummi
constexpr std::uintptr_t kMenuOpen = 0x232DFA0;    // u32
constexpr std::uint32_t kEventBit = 2;             // of kInCutscene: a script has taken the controls away
constexpr std::uint32_t kMatchBits = 0x18;         // of kInCutscene: a match in the arena, which is one long scene to the game; the player plays
constexpr std::uintptr_t kScriptState = 0x2382590; // u32; bit 0x100 = the scripts have asked for another room and stop
constexpr std::uint32_t kScriptsStop = 0x100;
constexpr std::uintptr_t kFading = 0x2340744;      // u32: the end of a load waits for this to be 0

// Where a room load goes. An entrance is a number in its world's own table (0x40 bytes each, first the room, u32).
constexpr std::uintptr_t kLoading = 0x232DF38;       // u32: 1 from a load's start to its last step
constexpr std::uintptr_t kLoadedWorld = 0x233FE94;   // u32: whose table is in memory
constexpr std::uintptr_t kEntrance = 0x232DF18;      // u32: the one we came in by
constexpr std::uintptr_t kEntrances = 0x232DF10;     // pointer
constexpr std::uintptr_t kEntranceCount = 0x232DE04; // u32
constexpr int kEntranceSize = 0x40;
constexpr std::uintptr_t kRoomsOf = 0x4DCBE0;        // u8 per world
constexpr std::uint32_t kWorlds = 17;
// Landing in a world, as from the gummi ship: the game's own countdown does the rest (exe+0x1707B0).
constexpr std::uintptr_t kNextMode = 0x22EC0B0, kNextWorld = 0x233FEB8, kNextEntrance = 0x233FEBC, kCountdown = 0x22EC0AC;
constexpr std::uint32_t kModeRoom = 5, kModeLand = 10;

// The boxes at the side that say who levelled up: five for Sora first, then the others'.
constexpr std::uintptr_t kCharacters = 0x2868BA0;  // pointer; at +0x48E who is in the party, a byte each, 0 = Sora
constexpr int kParty = 0x48E, kPartySize = 4, kGoofy = 2;  // the last one waits outside; above Goofy: a world's guest (6 Ariel, 7 Jack, 8 Peter Pan), 0xFF nobody
constexpr std::uintptr_t kBoxes = 0x283B390;
constexpr int kBoxSize = 0xBA0, kBoxCount = 5;  // u32 at +0: 0 = free
constexpr int kBoxAge = 0x0C;                   // i32, frames it has stood open: it closes after 90
constexpr int kBoxFade = 0xB80;                // float: 1, and down to 0 as it goes
constexpr std::uint32_t kBoxOpen = 3, kBoxGoing = 5;  // at +0: it has slid in and counts its age; it fades
constexpr int kBoxLevelUp = 0x940;              // the picture "LEVEL UP!" ("level_up_s")
constexpr int kPictureAlpha = 0x2C;             // u32 of its fixed colour, which counts only without the next one
constexpr int kPictureMoves = 0x60;             // u32: bits for its animations of place and colour (exe+0x27E7D0)
constexpr int kBoxLine1 = 0x20, kBoxTitle = 0x30;  // pointers to text in the game's own letters

constexpr std::uintptr_t kSoraHp = 0x2D5CC4C;      // u32 HP, max HP, MP, max MP

constexpr std::uintptr_t kSoraActor = 0x2D37280;   // pointer; 0 when no Sora stands there
constexpr std::uintptr_t kActors = 0x2D372A0;
constexpr int kActorSize = 0x4B0, kActorCount = 96;

// Fields of an actor
constexpr int kId = 0x04;          // u32: kind << 16 | number
constexpr int kPos = 0x10;         // float x, y, z, 1
constexpr int kForward = 0x20;     // float sin yaw, 0, cos yaw (the wanted one)
constexpr int kFacing = 0x30;      // the same, as shown
constexpr int kYaw = 0x3C;         // float
constexpr int kScale = 0x40;       // float x, y, z: a Shadow in the floor is 0.06 high
constexpr int kDrawPos = 0x50;     // the position the last frame was drawn at
constexpr int kAlpha = 0x60;       // float, 0 = not to be seen
constexpr int kCharacter = 0x130;  // u32: handle of who it is
constexpr int kYawWanted = 0x150;  // float
constexpr int kDoes = 0x70;         // u32: what an actor is busy with
constexpr std::uint32_t kDies = 4;
constexpr int kMotion = 0x164;     // u32: the slot playing (low 16 bits)
constexpr int kMotionTime = 0x16C; // float
constexpr int kMotionQueue = 0x17C; // the motions to come, the next one first
constexpr int kStatus = 0x374;     // bit 0 = in use, bit 1 = on its way out, kBattleBit
constexpr std::uint32_t kBattleBit = 0x40000;  // an attack sets it, the game clears it on Sora a while after the fight
constexpr int kMotionTables = 0x1D0;           // of an actor: what kVariant gets
constexpr int kMotionPlayed = 0x168;           // u32: which of the file's motions the slot came down to
// Keyblades (kh1_blade.cpp). An item's record says which of Sora's weapons it is, from 1.
constexpr std::uintptr_t kItems = 0x2D22D38;    // pointer; item 1 first
constexpr int kItemSize = 20, kItemWeapon = 6;  // i16
constexpr int kWeaponWorn = 0x36;               // of kCharacters, u8: the item Sora wears (0x74 bytes a character)
constexpr std::uintptr_t kBladeNames = 0x2D22D40 + 0x94F8;  // his weapons' files without ".wpn"; from 1: the Kingdom Key, the dream's three, the wooden sword, then those he finds
constexpr int kBladeNameSize = 0x58, kKeyblades = 22;
constexpr int kCharacterSize = 0x74, kWornSlots = 0x1C, kItemKind = 2;  // how many accessories, then those; u8: 1 = accessory, 2 + who = their weapon
constexpr int kLoadTo = 0x658;                  // of a load: where the file went
constexpr int kHeld = 0x14C;                   // u32: handle; none, or bit 0x4000 of the actor's first field = plain hands
constexpr int kMoveState = 0x70;  // u32: 2 he falls until he finds a floor (so a new one, too), 8 he hovers: flying and swimming
constexpr std::uint32_t kInFlight = 8;
constexpr int kVelocity = 0x3C0;   // float x, y, z and three more

// A skeleton, 0x200 bytes (built at exe+0x1D5B10): what the draw function reads of it. The model file's part "MOBJ" (found
// by the file's first offset, +4) holds handles once it is made ready.
constexpr int kSkeleton = 0x15C;                  // of an actor, u32: handle
constexpr int kSkeletonSize = 0x200;
constexpr int kSkelPlace = 0x0F0;                  // float x, y, z: where it stands
constexpr int kSkelBase = 0x130;                   // a 4x4 its joints go through: its y goes up, the room's down; its place is kSkelPlace less the way the motion has gone
constexpr int kSkelMatrices = 0x1B4;              // u32: handle of one 4x4 a joint, in the room
constexpr int kSkelParts = 0x1D0;                 // +0 points here: model, shadow model, two more, the MOBJ
constexpr int kObjTextures = 0x08, kObjModel = 0x20, kObjExtra = 0x28, kObjShadow = 0x30;  // u32 handles
constexpr int kModelJoints = 0x04;                // of a model: i16 count at +0, u32 handle of its joints

struct Function {
    std::uintptr_t at;
    std::uint8_t first[12];
    const char* name;
};
constexpr Function kSpawn {0x290D60, {0x40, 0x55, 0x53, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0xB9, 0x48, 0x81, 0xEC}, "spawn"};
constexpr Function kRemove {0x292390, {0x48, 0x85, 0xC9, 0x0F, 0x84, 0xC9, 0x00, 0x00, 0x00, 0x53, 0x48, 0x83}, "remove"};
constexpr Function kPlayMotion {0x29F980, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "play motion"};
// The other two ways to give an actor a motion: what standing, walking and running go through, and "after this one".
constexpr Function kSetMotion {0x29F7C0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "set motion"};
constexpr Function kNextMotion {0x29FA30, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "next motion"};
constexpr Function kMember {0x2B9ED0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x8B, 0x09, 0xE8}, "script: party member"};  // command 4
// Commands of the enemies' scripts: 113 lends somebody motions, 114 says which character somebody is. Then the two behind them.
constexpr Function kLends {0x2BA8C0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89}, "script: lend motions"};
constexpr Function kCharacterOf {0x2BA950, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x8B, 0x09, 0xE8}, "script: character of"};
constexpr Function kLendSet {0x29E850, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "lend motions"};
constexpr Function kGiveBack {0x29F780, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0x60, 0x01, 0x00, 0x00}, "give motions back"};
constexpr int kLendable = 0x1DC;       // of an actor: handle of the sets he can lend, a table of offsets: his own, then one per character
constexpr int kMotionFlags = 0x160;    // u32
constexpr int kMotionFrames = 4;       // of a motion: u32, how long it is, 60 a second
constexpr std::uint32_t kMotionsLent = 0x20;
constexpr std::uint32_t kMustEnd = 0x1000000;  // with a motion's number
constexpr Function kFindRecord {0x287B40, {0x8B, 0xC1, 0xC1, 0xE8, 0x10, 0x44, 0x0F, 0xB6, 0xC0, 0x41, 0x8B, 0xC0}, "find record"};
// (tables, slot, plain hands, battle): which of a slot's variants to play. Slot 0 has two, walking and running three.
constexpr Function kVariant {0x2A01E0, {0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89}, "variant of a motion"};
constexpr Function kMotionsOf {0x285DB0, {0x48, 0x8D, 0x05, 0xE9, 0x4F, 0xAA, 0x00, 0x48, 0x2B, 0xC8, 0x48, 0xC1}, "motions of a model"};
constexpr Function kHandleOf {0x38AD90, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9}, "handle of"};
constexpr Function kQueueLoad {0x28BC10, {0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x41, 0x54, 0x48, 0x83, 0xEC}, "queue load"};
constexpr Function kRelocate {0x1D7C30, {0x40, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x48, 0x83}, "relocate"};
constexpr Function kFixModelA {0x1E0080, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "fix model A"};
constexpr Function kFixModelB {0x2B6E00, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D}, "fix model B"};
constexpr Function kFixMotion {0x286110, {0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF1, 0x48, 0x63, 0x49}, "fix motion"};
constexpr Function kIsSolid {0x292110, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x8B, 0x89, 0x34}, "is a character solid"};  // (actor): characters push each other apart while both are
constexpr Function kFromHandle {0x38ADC0, {0x85, 0xC9, 0x75, 0x03, 0x33, 0xC0, 0xC3, 0xE9, 0x74, 0x01, 0x00, 0x00}, "from handle"};
// (skeleton, view, how, actor): copies the skeleton's matrices and puts its model in line to be drawn. Every character's.
constexpr Function kWearWeapon {0x286720, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC}, "wear a weapon"};  // (item, void() once it is in the hand); only for somebody in the room
constexpr Function kRefreshNumbers {0x2A5AE0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "numbers by what is worn"};
constexpr Function kBladeTextures {0x287360, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "a weapon's textures"};
constexpr Function kMeshTextures {0x1D6B30, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x41}, "a mesh's textures"};
constexpr Function kDraw {0x1D4070, {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41}, "draw"};
constexpr Function kPackageOf {0xE2B20, {0x4C, 0x8B, 0x1D, 0xF9, 0x84, 0x0C, 0x02, 0x4C, 0x8B, 0xD1, 0x4D, 0x8B}, "package of a file"};

constexpr Function kEnter {0x17D530, {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0xD5, 0x09, 0x1B, 0x02, 0x48}, "enter a room"};   // (entrance): what doors call
constexpr Function kJoinParty {0x284B20, {0x4C, 0x8B, 0x15, 0x79, 0x40, 0x5E, 0x02, 0x33, 0xD2, 0x8B, 0xC2, 0x44}, "join the party"};      // (who): takes the first empty place
constexpr Function kLeaveParty {0x2856B0, {0x4C, 0x8B, 0x0D, 0xE9, 0x34, 0x5E, 0x02, 0x45, 0x33, 0xC0, 0x41, 0x8B}, "leave the party"};   // (who): the others move up
constexpr Function kLoadEnd {0x192520, {0x48, 0x83, 0xEC, 0x78, 0x48, 0x8B, 0x05, 0x5D, 0x25, 0x3C, 0x00, 0x48}, "end of a load"}; // a task: 0 = call again next frame
constexpr Function kShowBox {0x272540, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "message box"};   // (Sora, line, line)

// The save file in memory (kh1_save.cpp): one "container" for all of KH1's saves, written back whole at each save.
constexpr std::uintptr_t kContainer = 0x22C9DB0;                             // pointer
constexpr std::uintptr_t kSaveSlotSize = 0x22C9ECC, kSaveSlots = 0x22C9FD4;  // i32
constexpr std::uintptr_t kCardMode = 0x4D67E4, kCardLoose = 0x22C9EC8;       // i32: 1 = storing an entry; not 0 = loose files
constexpr std::uintptr_t kCardPath = 0x22C9FE0, kCardResult = 0x22C9EC0;     // char[]; i32, negative = failed
constexpr Function kSaveOpen {0x11DF40, {0x40, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57}, "open a save file"};
constexpr Function kSavePath {0xD9020, {0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0x60}, "save file's path"};
constexpr Function kSaveWrite {0x11F7B0, {0x48, 0x8B, 0xC4, 0x56, 0x57, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xB0, 0x05}, "write the save file"};
constexpr Function kCardWrite {0x11F2E0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x3D, 0xF7, 0x74, 0x3B, 0x00}, "store a save"};
constexpr Function kFindEntry {0x11FDF0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "find a save"};
constexpr Function kNew {0x34B54C, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xEB, 0x0F, 0x48}, "new"};

// PAUSE (kh1_pause.cpp): a loop inside one function, which draws and reads the pad by itself until Start is pressed again.
constexpr std::uintptr_t kPauseOn = 0x232DFC0;    // u32, of the loop: 1 = PAUSE is up
constexpr std::uintptr_t kPressed = 0x298C9B8;    // u32: buttons newly down this frame, as on a PS2 pad
constexpr std::uint32_t kPadUp = 0x10, kPadDown = 0x40, kPadStart = 8, kPadCross = 0x4000;
constexpr std::uintptr_t kMenuKind = 0x232DFA4;   // u32: what Start opens now: 0 the menu, 1 and 2 PAUSE (an event, a fight)
constexpr std::uintptr_t kMenuStep = 0x232DFB8, kMenuBusy = 0x232DFA8, kMenuOff = 0x232DFBC;  // u8/u32, 0 = no menu, may open
constexpr std::uintptr_t kPauseOff = 0x23404EC, kPauseOff2 = 0x23404F4;  // u32: the loop takes no Start while not 0
constexpr std::uintptr_t kFadeLevel = 0x233FDD0;  // u32: 0x80 = the picture is fully there
constexpr Function kMenuFrame {0x17F150, {0x48, 0x83, 0xEC, 0x28, 0x8B, 0x05, 0x66, 0x0A, 0x1C, 0x02, 0x83, 0xC0}, "menus, a frame"};
constexpr Function kPauseLoop {0x17F590, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89}, "pause"};
constexpr Function kReadPad {0x18C790, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x21}, "read the pad"};
constexpr std::uint32_t kModeStart = 0;           // kNextMode: everything new, then the title screen

// Story scenes. A room's script file holds one program for the room and one for each scene in it, by number; exe+0x1A38A0
// starts one, exe+0x1A2320 runs what is started, a frame. While a scene's program runs the room's own stands still.
constexpr std::uintptr_t kEventNumber = 0x2382524;  // u32: the scene's program, 0 = none
constexpr std::uintptr_t kEventLoading = 0x2382528; // i32: the program of a scene the room starts with
constexpr std::uintptr_t kScriptMore = 0x2382594;   // u32; bit 0 = this can be skipped
constexpr std::uintptr_t kSkipWanted = 0x232DF89;   // u8: PAUSE's "skip" was chosen; the script step takes it
constexpr std::uintptr_t kRoomSet = 0x233FE90;      // u32: which of the room's versions
// The scripts' own variables that are saved: 0..0x8FF, then 0xB00..0xC7F at +0x900 (how far each world's story is), and in the
// second block 0xD40.. (what stands and lies where, Trinity Marks, the world map).
// All that is saved, and the game's copy of it from when the room was entered, which Continue puts back (exe+0x2CF3C0).
constexpr std::uintptr_t kSaved = 0x2DE9360, kSavedCopy = 0x2DFFF60;
constexpr int kSavedSize = 0x16C00;
constexpr std::uintptr_t kMoney = 0x2E1F4D8;       // pointer; at +0x1C munny, u32
constexpr std::uintptr_t kStoryA = 0x2DE9F60, kStoryB = 0x2DEAF60;
constexpr int kStoryASize = 0xA80, kStoryBSize = 0x400;
// What brings Leon into Traverse Town's First District: three rooms seen (variables 108 to 10A, one story like the rest), or five
// enemies beaten in all: 10B has those of this room, 10C those of the rooms before it, both the player's own (kOwnCounts).
// A variable below 900 is the byte at kStoryA + its number, one from B00 on at kStoryA + its number - 200.
constexpr std::uintptr_t kLeonBeaten = kStoryA + 0x10C;          // u8
constexpr std::uintptr_t kBeatenHere = 0x2382930;                // i32: enemies beaten in this room
constexpr std::uintptr_t kTownStep = kStoryA + 0x904;            // u8: how far Traverse Town is; 10 to 19 while this counts
constexpr int kTown = 3, kLeonFrom = 10, kLeonComes = 20;
constexpr std::uintptr_t kSpeed = 0x233FBE4;         // float: how fast the game goes, 1 = as ever. A beaten boss's script sets 0.1
constexpr std::uintptr_t kRaftName = 0x2DEAA31;     // in the game's own letters, 0 at its end
constexpr std::uintptr_t kRoomSets = 0x2DEB3CC;     // u8 per room of every world: its version
constexpr int kRoomSetsSize = 0xEC;
constexpr std::uint32_t kDive = 0;                  // world: Dive to the Heart
// What is chosen in it is each player's own, as the Dream Weapons are in the KH2 mod: the weapons (its first room, scenes 4 and 5),
// and how their Sora will grow (the three who ask, in a room to themselves). All the rest both play together.
constexpr std::uint32_t kDiveQuestions = 5;
constexpr bool OwnDive(std::uint32_t world, std::uint32_t room) { return world == kDive && room == kDiveQuestions; }
constexpr bool OwnFinds(std::uint32_t world, std::uint32_t room) { return world == kDive && (!room || room == kDiveQuestions); }  // (the weapon itself)
constexpr bool OwnPick(std::uint32_t world, std::uint32_t room, int scene) { return world == kDive && !room && (scene == 4 || scene == 5); }
constexpr bool AfterPick(std::uint32_t world, std::uint32_t room, int scene) { return world == kDive && !room && scene == 6; }  // both have chosen
constexpr std::uintptr_t kEventStarter = 0x238252C;  // u32: who or what the scene was started at; its script asks
constexpr std::uint32_t kStartedAt = 0x40;           // of kScriptMore: that is so
constexpr std::uintptr_t kRoomScript = 0x2382530;   // pointer: what kStartEvent wants first
constexpr std::uintptr_t kEventThread = 0x23902D0;  // a scene's first thread; it ends the scene
constexpr int kThreadFlags = 0x33C;
constexpr std::uint32_t kThreadOver = 8;
constexpr Function kRunScripts {0x1A2320, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "scripts, a frame"};
constexpr Function kStartEvent {0x1A38A0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "start a scene"};
constexpr Function kTrigger {0x1A1A10, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x48}, "talk to something"};
// The scripts' dice, and their questions: kAsk opens one (its answer's variable, how many lines, ...: four numbers off the stack), kAnswer
// hears which line was picked, from 1.
constexpr Function kScriptDice {0x1A83E0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63}, "script: a random number"};
constexpr Function kAsk {0x1B8EC0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x8B, 0x91, 0x18, 0x02, 0x00}, "script: a question"};
constexpr Function kAnswer {0x1B8FB0, {0x48, 0x8B, 0x05, 0x29, 0x97, 0x1C, 0x02, 0x83, 0x25, 0xD2, 0x95, 0x1C}, "a question's answer"};
constexpr std::uintptr_t kQuestionOpen = 0x2382590;  // u32, bit 0: until it is answered
constexpr std::uintptr_t kQuestionRow = 0x2340738, kTextPressed = 0x298CA98;  // i32 from 0; u32, bit 0: on with the text, or that row is the answer
// (actor, -, command) each frame somebody stands before a thing with a prompt: -1 = only there, else the command that was picked.
constexpr Function kPrompt {0x1A4D00, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "prompt of a thing"};
constexpr std::uintptr_t kRoomThreads = 0x2382AD0, kRoomThreadCount = 0x237F4E4;  // the room's script threads, kThreadSize each
// The room scripts' own variables, from number 0x900 on, 4 bytes each; gone with the room.
constexpr std::uintptr_t kRoomVars = 0x237E124;
constexpr int kCrankVars[4] = {0xA18, 0xA1C, 0xA20, 0xA08};  // of the Queen's court: what each crank, and then the tower, still takes
constexpr int kThreadOnStruck = 0xA0, kThreadKind = 0x334;  // where what it does when something strikes it begins; which kind of hit that was
// A hit as kTrigger wants it for kind 2: a handle at kHitHandle of what it is given, and in what that stands for the kind.
constexpr int kTriggerStruck = 2, kHitHandle = 0x2C, kHitKindOf = 4;
constexpr int kFruitHits = 0xA98;   // of the Climbing Trees: the hits on the black fruit (kFruit)
constexpr std::uint32_t kFruit = 0x4000E;
constexpr int kCrankState = 0xA28;  // 0 = not hit yet, 1 = hit
constexpr int kCrankHow = 0xA24;    // 3 = all cranks are broken: the tower itself can be hit
constexpr int kThreadCode = 0x80, kThreadOnPrompt = 0xB4, kThreadOnHit = 0x9C;  // its instructions; where what it does then begins
// The scripts' own camera, which moves along only while this bit of kScriptMore is set. What somebody touches can take it before
// it starts its scene (the mushroom in the Secret Place): without it that scene stands at its first move of the camera for ever.
constexpr std::uint32_t kCameraTaken = 0x400;
constexpr std::uint32_t kHudHidden = 0xC;  // of kStateFlags: 4 the command menu and the gauges, 8 the rest; the scene's end shows them again
constexpr Function kTakeCamera {0x1A75B0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x05, 0xCB, 0xD4, 0x3A}, "script: take the camera"};
// How much HP the player has, for the script (also the Dive's and the islands' fights). Sabor's first fight is over below 10.
constexpr Function kAskHp {0x1AE9C0, {0x40, 0x53, 0x48, 0x81, 0xEC, 0x30, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x05}, "script: the player's HP"};
constexpr Function kGiveControls {0x1A7660, {0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0x05, 0x1D, 0xD4, 0x3A, 0x00, 0x48}, "script: controls back"};
constexpr std::uintptr_t kStateFlags = 0x2867364;  // u32

// A room has two songs (its world's .wdt): slot 0 while nobody fights, slot 1 in a fight; bit 0 of kStateFlags picks (exe+0x178580
// fades from one to the other). A scene keeps the fight's song off (bit 12). What is turned down to 0 leaves the list of what plays.
constexpr std::uintptr_t kSongs = 0x232D508;       // i32[2]: the songs in the slots, -1 = one a scene brought
constexpr std::uintptr_t kSongsHeld = 0x232D52C;   // u32: a script has both off
constexpr std::uintptr_t kPlaying = 0x4D6618;      // the first of what plays: +8 the next, +0x30 i32 slot, +0x3C i32 0 = a song
constexpr std::uint32_t kFightSong = 1, kNoFightSong = 0x1000;  // of kStateFlags
constexpr std::uint64_t kOpWait = 4;               // a script instruction's answer: the same one again next frame
constexpr Function kSetOf {0x17C680, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x10, 0x45, 0x33}, "version of a room"};

// The HP gauges with the faces: five blocks, each drawn when its switch is on. 0 Sora, 1 and 2 the party, 3 a boss or the like,
// 4 a second one of Sora's kind, next to never used. The first field says how it is drawn, the actor whom it is about.
constexpr std::uintptr_t kGaugeOn = 0x28119E0, kGauges = 0x2811A00;
constexpr int kGaugeSize = 0xDF0, kGaugeActor = 0x08, kGaugeShown = 0xA98, kGaugeLight = 0xA9C /* f32, 0 to 1 */, kGaugeFade = 0xAA0 /* f32, a frame */, kGaugeMp = 0xA60, kGaugeAlarm = 0xAA4;
constexpr Function kGaugePlace {0x26D990, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x05, 0xEB, 0x70, 0x2E}, "where a gauge is"};
constexpr Function kGaugeFor {0x26E630, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "gauge for somebody"};

// Fights. Whatever hits anybody is put in line at them as a hit record, which their own step takes out again; an enemy's step
// (exe+0x2B7260) is all it does by itself: its hits, its script (the brain) and where it turns.
constexpr int kNumbers = 0x6C;                       // of an actor, u32: handle of its battle numbers
constexpr int kNumHp = 0x3C, kNumMaxHp = 0x40, kNumMp = 0x44, kNumMaxMp = 0x48, kNumDefence = 0x50, kNumSaved = 0xC8;  // i32s; pointer: the saved copy, party only
constexpr int kNumbersSize = 0x100;
constexpr std::uintptr_t kNoNumbers = 0x2D5CB10, kSoraNumbers = 0x2D5CC10;  // everybody who has none shares the first
constexpr std::uint32_t kTeamBits = 0x60, kTeamParty = 0x20, kTeamFoe = 0x40;  // of kStatus: enemies aim at any other team
constexpr int kDrawHeld = 0x18;                      // of what kDraw is told, pointer: what he holds, drawn with his own joints
constexpr int kAtlantica = 9, kHalloweenTown = 10;   // kWorld where Sora has another body
constexpr int kFace = 0x140;                         // of an actor, handle: the picture in its gauge, from its model's file
constexpr int kFaceTexture = 0x08, kFacePixels = 0x410;  // of that picture: handle of its texture; width and height come first
constexpr std::uint32_t kFaceMark = 0x133294A;
constexpr int kTexMark = 0x10, kTexName = 0x14, kTexNameSize = 0x40, kTexPicture = 0x68, kTexOnCard = 0x70, kTexSource = 0x80, kTexWide = 0x94,
              kTexHigh = 0x96, kTexState = 0xB0, kTexSize = 0xC8;  // of a texture: +8 the next one, a DDS file in memory, the card's
constexpr std::uint32_t kTexMarkIs = 0x2F02EB5;
constexpr Function kDrawFace {0x27F470, {0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x60, 0x8B, 0x89, 0x40}, "draw a face"};  // (actor, frame, where, alpha)
constexpr Function kUpload {0xF9DB0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x62, 0x3A}, "texture to the card"};
constexpr int kLastHitBy = 0x7C;                     // u32: handle
constexpr int kHitDamage = 0x08, kHitType = 0x0C, kHitFrom = 0x04, kHitWay = 0x10, kHitAttack = 0x2C;  // i32, u32, handle, float x y z 1, handle
// Which part of the victim was struck, -1: none in particular. The game fills it in only after kMakeHit has returned. Cerberus,
// Jafar, the Armors and others go by it: a limb of theirs loses HP of its own. (0x24 counts the victim's hits in a row: kNewHit's job.)
constexpr int kHitPart = 0x20;                       // i32
constexpr std::uint32_t kHitIgnored = 0x20;          // of a hit's flags, its first field
constexpr std::uint32_t kHitKind = 0x3C0, kHitCures = 0xB << 6;  // of a hit's type, which an attack has as well
constexpr std::uint32_t kHitWaits = 0xF800;          // of a hit's type: how many frames later it counts
constexpr int kAttackBy = 0x34, kAttackType = 0x30, kAttackSize = 0x80;  // of a running attack: handle; of what it was made from
// Knocked out: Donald's and Goofy's way, which works for anybody of the party. Their own hits (kPartyHits) start it, count the
// time and let them get up; HP from anywhere does too. Sora at 0 HP is a Game Over instead, unless the game's own switch is on.
constexpr int kAilments = 0x88;                      // of an actor, u32
constexpr std::uint32_t kWind = 8, kFalling = 0x10, kKnockedOut = 0x20;  // kWind: Aero
constexpr std::uint32_t kNoHits = 0x200;             // of an actor's first word: the hits on them are thrown away
constexpr int kOutFor = 0x3E4;                       // float: frames until they get up
constexpr std::uintptr_t kRules = 0x2D22D30;         // pointer to the numbers fights go by
constexpr int kRuleOutFor = 0x7C;                    // a byte for each character: seconds knocked out; Sora's is 0
constexpr int kNotMine = 0x444;                      // u32, bit 0: the player's pad doesn't move him; bit 1: nor do his commands work
constexpr std::uintptr_t kNeverDies = 0x232DD38;     // u32, off
constexpr std::uintptr_t kInBattle = 0x2867364;      // u32, bit 0
// What Sora's death ends in, given his motion: the Game Over scene, or in a match the room's own program for a defeat.
constexpr Function kSoraDies {0x1C43D0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x05, 0xA3, 0x2E, 0xB7}, "Sora dies"};
// A room's enemies can come in groups (kRecGroup), whose files are loaded only when their turn comes: the arena's rounds. The
// script's own way: is the game busy with files?, let go of what nobody here uses any more, load (group, then), wait for the bit.
constexpr Function kFilesBusy {0x1789D0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x57, 0x00, 0x00, 0x00, 0x89, 0x05, 0x51}, "files busy"};
constexpr Function kFreeFiles {0x285B40, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "free files"};
constexpr Function kLoadGroup {0x287DE0, {0x48, 0x8B, 0x05, 0x49, 0x38, 0x6E, 0x02, 0x89, 0x0D, 0x7F, 0x38, 0x6E}, "load a group"};
constexpr Function kGroupLoaded {0x1B5130, {0x81, 0x25, 0x56, 0xD4, 0x1C, 0x02, 0xFF, 0xFF, 0xFF, 0xBF, 0xC3, 0xCC}, "group loaded"};
constexpr std::uint32_t kGroupLoads = 0x40000000;      // of kScriptState
// Or one by one (script command 0xB5, then 0xB6 waits for the bit): a boss's files, which the scene before him loads.
constexpr Function kLoadOne {0x285EE0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "load one's files"};  // (id, then): 0 = it has none
constexpr Function kOneLoaded {0x1B50E0, {0x81, 0x25, 0xA6, 0xD4, 0x1C, 0x02, 0xFF, 0xDF, 0xFF, 0xFF, 0xC3, 0xCC}, "one's files loaded"};
constexpr std::uint32_t kOneLoads = 0x2000;            // of kScriptState
// The places those files lie in (kRecSlot): whose it is now (a big file's first), and that file's name.
constexpr std::uintptr_t kPlaces = 0x2869DD0;
constexpr int kPlaceSize = 0x50, kPlaceName = 4, kPlaceNameSize = 32;
constexpr int kMatchWon = 20;                          // the arena's scene between two rounds: loads the next one's and starts it
constexpr int kMatchLost = 99, kMatchLeft = 98;       // those programs: lost, and out of the arena after it
constexpr Function kFoeOver {0x2BC7A0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x05, 0xD3, 0xAA, 0xA7}, "a boss's Game Over"};  // (what killed him): of an enemy's script
constexpr Function kPartyHits {0x29BBD0, {0x48, 0x8B, 0xC4, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48}, "hits on the party"};
constexpr Function kGetUp {0x29B960, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0x88, 0x00, 0x00, 0x00}, "get up at once"};
constexpr Function kPartyStep {0x2A3300, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48}, "one of the party, a frame"};
constexpr Function kChangeHp {0x2A4920, {0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x41, 0x56}, "change HP"};
constexpr std::uintptr_t kHealedByCure = 0x2BF026, kHealedByItem = 0x2CD625;  // where it is called from; orbs and scripts: elsewhere
constexpr Function kItemHeals {0x2CD5E0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "item heals"};  // (who, HP): does nothing to somebody with full HP
constexpr Function kWho {0x291D30, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "who that is"};         // actor of such a `who`
constexpr Function kChangeMp {0x2A4A00, {0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x41, 0x56}, "change MP"};
constexpr Function kUseItem {0x2CD780, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "use an item on somebody"};  // (item, who): bits of what it did
constexpr Function kItem {0x28F970, {0x8D, 0x41, 0xFF, 0x48, 0x63, 0xC8, 0x48, 0x8B, 0x05, 0xBB, 0x33, 0xA9}, "an item"};
constexpr int kItemFlags = 4;                        // of an item, u16
constexpr std::uint16_t kItemForAll = 1;             // a Mega-Potion
// The command menu's PARTY list: how many, a command each (its name, nothing else) and an actor each; there is room for four.
constexpr std::uintptr_t kPartyMenu = 0x5289E0, kPartyMenuWho = 0x2D53A60;
constexpr int kMenuRow = 0x0C, kMenuCount = 0x10, kMenuCommands = 0x14;
constexpr int kFirstName = 0x38, kFirstNameText = 0x127;  // the command and the text that are Sora's name; the nine others follow
// The menus' own words: one block of a file. +0 "Message v", +0x1C u32 the size of the letters; a u16 a text (from 1) says where in them.
constexpr std::uintptr_t kMenuWords = 0x2E1AC60, kMenuWordsEnd = 0x2E1F460;  // the end of the room it has
constexpr std::uintptr_t kMenuWordsAt = 0x2E1F468, kWordLetters = 0x2E1F460;  // u64: the numbers, the letters
constexpr int kSoraWord = 0x10;                      // "Sora" alone: the labels read it without asking kConfigText
constexpr std::uintptr_t kTexts = 0x2D22F98;         // u32 handles
constexpr Function kFillMenu {0x294220, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x41}, "fill the command menu"};
constexpr Function kDrawCommand {0x27A920, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "draw a command's name"};
constexpr std::uint32_t kTakenBit = 0x10000000;      // of kStatus: one of the party a boss has taken out of the fight (the Phantom's curse)
constexpr Function kTakeOut {0x2BB310, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x09, 0xE8, 0xA3, 0xFA, 0x0C}, "out of the fight"};  // (handle of the one): of an enemy's script
// Of an actor, a bit for each of its model's parts: which can't be hit, and six for how it is drawn (0x394: the Stealth Sneak is only a shimmer). Written by a boss's script.
constexpr int kHiddenParts[] = {0x9C, 0x38C, 0x390, 0x394, 0x3A4, 0x3A8, 0x3AC};
// A boss's script: the actor has its handle, and it has a pointer to its own numbers. In Guard Armor's: what each foot and hand starts
// with, and the handle of what his three parts share, which has what is left of them.
constexpr int kBrain = 0x144, kBrainNumbers = 0x30, kLimbsFull = 0x2C, kLimbsShared = 0x10, kLimbsLeft = 0x14;
constexpr std::uint32_t kBeatenBit = 0x80000;         // of kStatus: its script has called it beaten. A boss may have 1 HP left then
constexpr std::uintptr_t kAreaSpawn = 0x2AACD0;      // puts out the enemies of the areas Sora is in, up to +0x400
constexpr Function kTellRoom {0x1A4B00, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "an enemy tells the room"};
constexpr Function kFoeStep {0x2B7260, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "an enemy, a frame"};
// What anybody is doing right now (an attack, a leap) is a script of its own beside the brain: a task that keeps whose it is
// at +0x18 (handle), whom it is for at +0x1C (handle) and the script at +0x38. It returns 4 when it is over.
constexpr Function kCast {0x28F140, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "cast a spell"};  // (actor, 0 Fire to 6 Aero, target): 0 = its file isn't loaded
constexpr Function kMove {0x28F0A0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "an enemy begins something"};  // (actor, which of its scripts, target, two more)
constexpr std::uint32_t kSummoned = 7;               // the upper half of an actor's id: Genie, Simba...
constexpr int kMoves = 0x13C;                        // of an actor: handle of its scripts, a count and as many offsets
// The trail of a swing (exe+0x2C1F20): while the motion says so, the fighter's weapon makes this effect. All of Sora's attacks that have one say 5.
constexpr int kMotionSays = 0x1CC, kFighterWeapon = 0x18, kTrail = 5;  // of an actor, u32; of its fighter record: pointer to the weapon's effects
constexpr std::uint32_t kSaysTrail = 0x800000;
constexpr int kFighterOf = 0x14C;                     // of an actor: handle of that record, as the weapon's code reads it
constexpr int kFighter = 0x148, kFighterSize = 0x190;  // of an actor: handle of what only the party has
constexpr Function kEffectOn {0x2ADC20, {0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83}, "effect on somebody"};  // (effects, which, actor, how, from): 0 = none
constexpr std::uintptr_t kSpellFiles = 0x2D22B80, kSizes = 0x528780;  // 0x38 bytes a spell: +0 its level, 0 = not loaded; a float a character
constexpr int kSpellFile = 0x38, kSpellData = 8, kSpellEffects = 8;   // +8 pointer to the file, in it at +8 where its effects start
constexpr Function kEffectMake {0x2AE5B0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x85, 0xC9, 0x0F, 0x84, 0x88}, "an effect begins"};  // (effects, which, order)
constexpr Function kEffectHeld {0x2AE290, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "an effect on a joint"};  // (actor, effects, which + 0x800, 0x1000)
constexpr int kEffects = 0x68;                      // of an actor or a thing: handle of its own effects
constexpr Function kEffectBy {0x2AE160, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "an effect of one's own"};  // (actor, which and flags)
constexpr Function kActorsStep {0x298940, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63}, "everybody's step"};
constexpr Function kEffectGone {0x1E09F0, {0xE9, 0x7B, 0xBA, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}, "an effect is taken away"};
constexpr int kEffectOrder = 20000, kEffectState = 0x14, kEffectBorn = 0x30;  // &3: it is there; a number that counts on. At 0: handle of place, turn, size, colour
constexpr std::uintptr_t kLimitFile = 0x299C230;     // pointer to xl_limit.dat: the special attacks' effects, loaded with every room
// (package): a creature's first bundle has got its HD pictures. It sets kSummonStep, whoever loaded that bundle.
constexpr Function kSummonPictures {0x28A540, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x99, 0x58, 0x06, 0x00}, "summon pictures"};
constexpr int kPackageAt = 0x658;                      // of a package: the file it belongs to
constexpr std::uintptr_t kSummonStep = 0x298C8F4;      // u32: how far our own summon has loaded, 4 = all there
constexpr std::uintptr_t kSummonFirst = 0x298C8F8;     // ... and to the first
constexpr std::uintptr_t kSummonBundle = 0x298C900;  // pointer to the second bundle of the creature we summoned last
constexpr int kSummonEffects = 0x0C, kSummonCalling = 0x14, kEffectBehind = -10000;  // in it: where its effects start; an effect's order when it is drawn first
constexpr int kLimitPacks = 8;                       // in it: where the effects of each of the five start
constexpr int kEffectSize = 8, kEffectEnds = 0x10;                    // of an effect, handles: its size x y z; a byte, 1 = it fades away
constexpr int kActionOf = 0x18, kActionFor = 0x1C, kActionScript = 0x38;
constexpr Function kActionStep {0x28F6D0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x8B, 0x49, 0x18}, "an action, a frame"};
constexpr Function kFreeScript {0x2BD390, {0x48, 0x83, 0xEC, 0x28, 0x8B, 0x01, 0xA8, 0x04, 0x74, 0x0A, 0x83, 0xE0}, "free a script"};  // void(script)
constexpr Function kMakeHit {0x2BF330, {0x40, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0xF9, 0x48, 0x8B}, "an attack hits"};
constexpr Function kNewHit {0x2BF060, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x1D, 0xA3, 0x6D, 0xB2}, "new hit"};
constexpr Function kNextHit {0x2BF160, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "next hit"};
constexpr Function kAreasOf {0x2A9960, {0x40, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05}, "areas somebody is in"};
constexpr Function kCanBeHit {0x292070, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "can be hit"};
constexpr Function kExpOf {0x2A4F40, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0x05, 0x3B, 0xFB, 0x2A}, "EXP for an enemy"};
constexpr Function kAddExp {0x284990, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x56, 0x57}, "add EXP"};  // (how much)
constexpr std::uintptr_t kTechExp = 0x2B4E98;  // what a hit gives for its skill: where that call of it returns to
constexpr Function kExpAt {0x2A5040, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B}, "EXP at a place"};

// A room's placement record, 0x78 bytes. The base is the scripted Kairi of the Secret Place (di03.ard): kind 2, no AI
// and no battle numbers, so nothing fights with it and no battle starts.
constexpr int kRecordSize = 0x78;
constexpr int kRecFlags = 0x04;    // bits 0 and 1: the room neither loads nor spawns it
constexpr int kRecModel = 0x08;    // handle of the loaded model file
constexpr int kRecPos = 0x1C;      // float x, y, z, yaw
constexpr int kRecChar = 0x4C;     // u16; 200 = "someone in a scene"
constexpr int kRecSlot = 0x55, kRecSlots = 0x56, kRecGroup = 0x58, kRecWeight = 0x59;
constexpr int kRecModelName = 0x60, kRecMotionName = 0x64;

// What lies on the floor (kh1_drops.cpp): a pool of orbs, their places in a list beside it, and up to eight item boxes.
constexpr std::uintptr_t kOrbs = 0x2D60FD0, kOrbPlaces = 0x2432140, kOrbTable = 0x528BE0;  // of the table, 20 bytes a type: i32 +16 its munny
constexpr int kOrbCount = 256, kOrbSize = 0x40;
constexpr int kOrbType = 0x1C, kOrbState = 0x1E, kOrbTime = 0x20, kOrbTaker = 0x28, kOrbWay = 0x30;  // u16; u8, 0 = lies there, 2 = flies to its taker, 3 = goes out, 5 = not up yet
constexpr std::uintptr_t kOrbRate = 0x2D60FA4, kItemRate = 0x2D60FA8, kNoDrops = 0x2D60FAC;  // float, float, u32
constexpr std::uintptr_t kItemBoxes = 0x2DE8E20, kItemBoxNext = 0x2DE8E10;  // the next one's kItemBoxAge
constexpr int kBoxesCount = 8, kItemBoxSize = 0x50;
constexpr int kItemBoxActor = 0x08, kItemBoxItem = 0x10, kItemBoxTime = 0x14, kItemBoxWay = 0x20, kItemBoxAge = 0x38;  // +0: 0 and 1 lies there, 2 flies to Sora
constexpr int kHeldBy = 0x144;                       // of an actor, handle: its item box and other extras
constexpr int kOrbSound = 24, kBoxSound = 0x1B;
constexpr int kGaveToBag = 0xC, kGaveNothing = 0xFF;
// The chest opened last: its number, what kind of thing (ChestKind) and which.
constexpr std::uintptr_t kChestKind = 0x2DB7B30, kChestWhat = 0x2DB7B34, kRewards = 0x2D36D58;  // pointer to u16s
constexpr int kRecDrops = 0x48, kRecKind = 0x54, kKindChest = 8;  // of a placement record: i16 (a chest's number), i8
constexpr Function kDropFromList {0x2ABC40, {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x41, 0x54, 0x41, 0x55, 0x41}, "drop from a list"};  // (list, place, how): an enemy's script
constexpr Function kDropFromRow {0x2AB940, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55}, "drop from the table"};  // (row, place): pots, rooms' scripts
constexpr Function kTakeOrb {0x2AC080, {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x55, 0x56, 0x57, 0x41, 0x56}, "take an orb"};  // (orb, its place): who has taken it, 0 = nobody is near
constexpr Function kTakeBox {0x2C08D0, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89}, "take an item box"};  // (its actor): 1 = taken
constexpr Function kFoundInThing {0x2C00C0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xD9, 0xE8, 0x93, 0x4D, 0xFC}, "item out of a thing"};  // (item, whose)
constexpr Function kOpenChest {0x2B58E0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "open a chest"};  // (Sora, chest)
constexpr Function kChestIsOpen {0x2850F0, {0x48, 0x63, 0xD1, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0xB6, 0xCA, 0x48}, "is a chest open"};
constexpr Function kChestSetOpen {0x285800, {0x48, 0x8B, 0x05, 0x99, 0x33, 0x5E, 0x02, 0x41, 0xB9, 0x01, 0x00, 0x00}, "mark a chest"};  // (chest, open)
constexpr Function kGiveItem {0x284E60, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "give an item"};  // (item, whose pockets first; kGaveToBag = the bag): kGave...
constexpr Function kGiveGummi {0x20D3F0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63}, "give a gummi block"};
constexpr Function kGiveAbility {0x284E10, {0x4C, 0x8B, 0x05, 0x89, 0x3D, 0x5E, 0x02, 0x44, 0x8B, 0xC9, 0x83, 0xFA}, "give an ability"};  // (ability, whose)
constexpr Function kAddMunny {0x2E7E10, {0x48, 0x83, 0xEC, 0x28, 0xF7, 0x05, 0x0A, 0x30, 0xEC, 0x01, 0x00, 0x10}, "add munny"};  // up to 99999
constexpr Function kMunnyCounter {0x271B50, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x3D, 0xA3, 0x96, 0x5C, 0x02}, "munny counter"};  // (Sora, how much)
constexpr Function kFoundLine {0x273410, {0x48, 0x83, 0xEC, 0x18, 0x48, 0x63, 0x05, 0x4D, 0xA5, 0x5D, 0x02, 0x3B}, "found line"};  // (0 or 1; 2 = no room for it, item)
// Up to five wait, 12 bytes each: way, item, float how bright. The one on show: step (1 = new), way, item, brightness.
constexpr std::uintptr_t kFoundStep = 0x284D940, kFoundItem = 0x284D948, kFoundBright = 0x284D94C, kFoundLines = 0x284D960, kFoundCount = 0x284D968;
constexpr Function kDrawFound {0x273730, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "draw the found line"};  // (more wait)
constexpr Function kPickupSound {0x2955E0, {0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x49, 0x8B}, "pickup sound"};  // (which, 0, where)
constexpr Function kHandsAt {0x29EB20, {0x40, 0x53, 0x55, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x0F}, "where a joint is"};
// Where a swing's trail (0x33A430, 0x33AF90) asks that for its two ends, the weapon's hilt and tip: the places it comes back to.
constexpr std::uintptr_t kTrailAsks[] = {0x33A529, 0x33A53D, 0x33B820, 0x33B835};
constexpr Function kUnit {0x2A93D0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0x10, 0x02, 0x48, 0x8B, 0xD9}, "unit vector"};  // its length comes fourth
constexpr Function kRandom {0x1E0EB0, {0xE9, 0x7B, 0xAB, 0x13, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}, "random"};
constexpr Function kFadeAway {0x297E60, {0xF3, 0x0F, 0x10, 0x05, 0xB8, 0x79, 0x19, 0x00, 0x83, 0x09, 0x18, 0xF3}, "fade away"};  // (actor, frames)

// What a room's script gives or takes: its instructions, with a stack at kThreadStack + 4 * the number at kThreadTop.
constexpr int kThreadTop = 0x194, kThreadStack = 0x198;
constexpr std::uint64_t kOpNext = 2;               // a script instruction's answer: done, on to the next
constexpr Function kScriptBag {0x1AC700, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x8B, 0x15, 0x93, 0xC4, 0x6B}, "script: into the bag"};  // item, how many (less than 0: out of it)
constexpr Function kScriptPockets {0x1AEE50, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x10, 0x48, 0x63}, "script: into the pockets"};  // item, whose; leaves 1 = no room
constexpr Function kScriptReward {0x1B13E0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0x81, 0x94, 0x01, 0x00}, "script: a reward"};  // its number
constexpr Function kScriptDrop {0x1B1000, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x05, 0x7B, 0x3A, 0x3A}, "script: a drop"};  // row of the table, place
constexpr Function kScriptClose {0x1B8100, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0x81, 0x94, 0x01, 0x00}, "script: close a window"};  // its number
constexpr std::uintptr_t kWindowStates = 0x237F4F0, kWindowNumbers = 0x2380520;  // u8 x 4: 0 = closed; the numbers scripts know them by
constexpr int kWindowCount = 4, kThreadSize = 0x360;
constexpr int kThreadOf = 0;                       // u32: the id of who or what the script belongs to, 0 = the room
constexpr int kThreadAt = 0x190;                   // u32: which instruction of the room's file it is at
constexpr Function kScriptMunny {0x1AF190, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x42, 0x1F}, "script: munny"};  // how much

// Pots, crates and barrels: all four places in the game where one breaks call kBreakDrops.
constexpr std::uintptr_t kDropRows = 0x2D64FF0, kAfterLight = 0x2C318B;  // 13 bytes a row: 7 numbers, 3 x (chance in %, item); where the light kind calls from
constexpr int kDropRowSize = 13;
constexpr int kCarried = 0x98;                         // u32 of an actor: handle of who carries it, or of what it carries
constexpr Function kBreakDrops {0x2ABBB0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x05, 0xCB, 0x8E, 0x2A}, "a thing breaks: drops"};  // (actor, which of its two rows)
constexpr int kThingData = 0x130, kThingKind = 0x4C;  // of a thing: handle; u16 in there
constexpr std::uint16_t kBarrel = 0xCB;  // the kind that goes off: it hits all around it
constexpr Function kThingGone {0x2C5640, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xD2, 0x01}, "a broken thing goes"};
constexpr Function kPuff {0x2AE650, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x49, 0x8B}, "a thing breaks: effect"};  // (what +0x68 is a handle of, 0, 20000, place)
constexpr Function kHandOver {0x2C1110, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "a thing hands over its item"};  // (thing, who hit it)
constexpr Function kNearThing {0x2C11A0, {0x40, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x58, 0x48, 0x8B, 0x05, 0xD9}, "a thing waits for Sora"};  // (thing)
constexpr Function kFadeOut {0x2A0F40, {0x0F, 0x57, 0xC0, 0x0F, 0x2F, 0xD0, 0x76, 0x0F, 0xF3, 0x0F, 0x5C, 0x49}, "fade out"};  // (actor, to, time)
constexpr std::uintptr_t kFadeTime = 0x42F94C;       // float

// The shop (kh1_shop.cpp).
constexpr std::uintptr_t kAfterSora = 0x1C9CB6;        // the same once "Sora" is in it
constexpr std::uintptr_t kAfterStock = 0x1C9D86;       // where the list goes on once "Stock" is in it
constexpr std::uintptr_t kShopChoices = 0x23DE820, kShopChosen = 0x23DE81C;  // i32: the last line's number (Cancel); from 1
constexpr std::uintptr_t kShopRow = 0x2E992AC, kShopItems = 0x2E992C8;       // i32; pointer to i32s
constexpr int kLocked = 0x874;                       // of kCharacters: u32, what can't be used yet: 0x10 items, 0x20 talk and examine
constexpr int kBag = 0x499;                          // of kCharacters: u8 how many, by item
constexpr Function kAppendText {0x1C31C0, {0x48, 0x83, 0xEC, 0x08, 0x33, 0xC0, 0x4C, 0x8B, 0xDA, 0x4C, 0x8B, 0xD1}, "add to a text"};  // (text, more)
constexpr std::uintptr_t kShopBox = 0x23DE430, kShopFill = 0x1C9C60;  // the box of that list; what fills it once it is open
constexpr int kBoxLines = 0x44;                        // of a text box: float how many lines it is made for
constexpr Function kOpenBox {0x173470, {0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xEA, 0x48}, "open a text box"};  // (box, what then, bool)
constexpr Function kShopChosenFor {0x1C9E20, {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0x15, 0xE5, 0x09, 0x00, 0x00, 0xC7}, "shop: who is it for"};  // a line of the list is chosen
constexpr Function kShopBuy {0x3012C0, {0x48, 0x83, 0xEC, 0x28, 0x8B, 0x0D, 0xE2, 0x7F, 0xB9, 0x02, 0xE8, 0x91}, "shop: buy"};  // the item bought, below 0 = why not

// The settings menu (kh1_config.cpp).
constexpr std::uintptr_t kConfigRow = 0x2E98F18;       // i32: where the cursor is, 0 to 7
constexpr std::uintptr_t kConfigLast = 0x5463F0;       // i32s: each row's last choice
constexpr std::uintptr_t kConfigIcon = 0x2E91610;      // pointer to the arrow's size: +0x150 and +0x152, i16, in 1/16
constexpr std::uintptr_t kMenuRowHeight = 0x545360, kMenuRowGap = 0x545368;  // i32: every menu's
constexpr std::uintptr_t kMenuPad = 0x2E95940;         // pointer; +8 u32: pressed now, +0x10: with repeats
constexpr std::uintptr_t kMenuCancel = 0x5456A4, kMenuConfirm = 0x5456A0;    // u32: which buttons those are
constexpr int kListPitch = 0xF0, kListRows = 0xF8, kListShown = 0xFA;        // of a menu's list, i16; the first in 1/16
constexpr int kConfigNameText = 0x126, kConfigChoiceText = 0x127, kConfigHelpText = 0x144;  // the first row's; the last row's
constexpr Function kConfigScreen {0x2FA210, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "settings menu"};  // (list) buttons and drawing
constexpr Function kConfigHelp {0x2FA1A0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B}, "settings menu: help"};
constexpr Function kGetSetting {0x2FB300, {0x83, 0xF9, 0x05, 0x77, 0x57, 0x48, 0x63, 0xC1, 0x48, 0x8D, 0x15, 0xF1}, "a setting"};  // (row)
constexpr Function kSetSetting {0x2FB3D0, {0x83, 0xF9, 0x05, 0x0F, 0x87, 0x92, 0x00, 0x00, 0x00, 0x48, 0x63, 0xC1}, "change a setting"};  // (row, value)
// The main menu's party (kh1_menu.cpp).
constexpr Function kOpenMenu {0x2DAE20, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "open the menu"};  // () what all of its kinds do first; kMenuWhich
constexpr Function kMakeFigure {0x2DA720, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x48}, "menu: a figure"};  // (place) from the files kFigureFiles wrote there
constexpr Function kFigureFiles {0x291BB0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "menu: a figure's files"};  // (actor, place)
constexpr Function kDrawBoxes {0x2D3750, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "menu: the party's boxes"};  // (window)
constexpr Function kStatusOpen {0x313450, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "Status opens"};  // (window)
constexpr Function kStatusList {0x3131A0, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89}, "Status: the names"};  // (window) buttons too
constexpr Function kStatusHelp {0x313110, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "Status: the help"};  // (window)
constexpr Function kStatusPage {0x312410, {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48}, "Status: a page"};  // (window)
constexpr Function kWorkOut {0x2A5130, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x41}, "work out numbers"};  // (character, 0x100 bytes: kNumHp and so on) from the sheet and what is worn
constexpr int kPath = 0x48D;                                        // of kCharacters, u8: sword, shield or staff: how Sora grows
constexpr std::uintptr_t kMenuParty = 0x2E941D0, kMenuNumbers = 0x2E941E0;  // i32: how many, with the one who waits; 0x100 bytes a character
constexpr std::uintptr_t kMenuWhich = 0x2E1F474;                    // i32: 0 the main menu, 1 the same one out of a save point's, 2 another
constexpr std::uintptr_t kNameWords = 0x5452B8;                     // u16 a character: the menus' word that is their name
constexpr std::uintptr_t kStatusRow = 0x2E9CC08;                    // i32: kept from one time to the next
constexpr std::uintptr_t kFigures = 0x2E1FE00, kFigureCount = 0x2E1F570, kFigurePlaces = 0x52ABB0;  // four; i32: how many are drawn; a matrix each
constexpr int kFigureSize = 0x110, kFigureSkeleton = 0x24, kFigureMade = 0x108;  // handle; u32: is freed with the menu
constexpr int kWindowLeft = 0xDC, kWindowWide = 0xE4, kBoxWide = 0x4F0;  // i32, i16: in 1/16 of the picture's 512
// Text of ours in the game's own picture (kh1_screen.cpp).
constexpr Function kPicture {0xFBBC0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x57, 0x1C, 0x00, 0x00, 0x48, 0x8B, 0xC8}, "hand the picture over"};  // () all of a frame is drawn, its fade to black and a PAUSE too
constexpr Function kDarken {0x17BFE0, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x1D, 0x2B, 0x07, 0x36}, "darken the picture"};  // () by kDarkenBy, over all of it
constexpr Function kDrawText {0x2CFBF0, {0x44, 0x89, 0x44, 0x24, 0x18, 0x89, 0x54, 0x24, 0x10, 0x89, 0x4C, 0x24}, "draw a text"};  // (how, colour A B G R, x, y, text, size); how: x is 0 its left, 1 its right, 2 its middle
constexpr Function kFillRect {0x17A640, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "fill a rectangle"};  // (to, colour A B G R, right bottom, left top)
constexpr std::uintptr_t kCameraView = 0x299BB70, kCameraLens = 0x299BBB0;  // float[4][4] each: from the world to the camera, from there into the picture
constexpr std::uintptr_t kPictureWide = 0x4DC410, kPictureHigh = 0x4DC414;  // i32: of the picture, in real pixels
constexpr std::uintptr_t kDarkenBy = 0x4DC718;                     // u64: R G B A 0x80 = as it is, 1
constexpr std::uintptr_t kLetters = 0x2E16BE0, kLetterSize = 0x545344;  // u64: the font's letters once it is loaded; u32

constexpr Function kMenuText {0x2D0970, {0x48, 0x8B, 0x05, 0xD9, 0xA2, 0xB4, 0x02, 0xFF, 0xC9, 0x0F, 0xB7, 0x04}, "menu text"};  // (number)
constexpr Function kConfigActive {0x2E5220, {0x48, 0x39, 0x0D, 0x99, 0xEF, 0xBA, 0x02, 0x75, 0x16, 0x8B, 0x81, 0xB8}, "menu has the buttons"};
constexpr Function kConfigBox {0x2D7910, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x63, 0xC2, 0x45, 0x8B, 0xD9}, "menu: box with text"};  // (list, look, 2, how, x, y, width, text x, text)
constexpr Function kConfigBar {0x2F2B80, {0x48, 0x83, 0xEC, 0x38, 0xC7, 0x44, 0x24, 0x28, 0x46, 0x46, 0xF0, 0x80}, "menu: bar"};  // (list, x, y, width)
constexpr Function kConfigArrow {0x2EEEE0, {0x48, 0x83, 0xEC, 0x68, 0x8B, 0x84, 0x24, 0xB8, 0x00, 0x00, 0x00, 0x89}, "menu: small picture"};
// The title screen: one function, a step number, a row
constexpr Function kTitleStep {0x38D9B0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x40, 0xBF, 0x00, 0x20, 0x00, 0x00, 0xE8}, "title screen"};
constexpr Function kCircleConfirms {0x2F6AD0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x47, 0x44, 0xE3, 0xFF, 0x66, 0x83, 0x78}, "which button confirms"};
constexpr Function kUploadTitle = kUpload;
// NEW GAME's window, with pages of ours in it.
constexpr Function kNewGameWindow {0x30B9F0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B}, "NEW GAME's window"};  // (window) its step kNewGameStep: 1 difficulty, 2 camera, 3 vibration, 6 "Proceed?", 7 Yes, 0 back; 4 and 5 do nothing
constexpr Function kTwoPage {0x30B220, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "its page with two buttons"};  // (page) the vibration's
constexpr Function kMenuSparkle {0x2D9860, {0xF3, 0x0F, 0x10, 0x1D, 0x7C, 0x6C, 0xB4, 0x02, 0x44, 0x8B, 0xCA, 0xF3}, "the menus' sparkle"};  // (8, x, y) it goes there
constexpr Function kSparkleOn {0x2D9EE0, {0x0F, 0x57, 0xC9, 0x66, 0x0F, 0x6E, 0xC1, 0x0F, 0x5B, 0xC0, 0xC7, 0x05}, "the sparkle on"}, kSparkleOff {0x2D9F30, {0xF3, 0x0F, 0x10, 0x0D, 0xB4, 0x65, 0xB4, 0x02, 0x66, 0x0F, 0x6E, 0xC1}, "the sparkle off"};  // (frames)
constexpr Function kWidgetFree {0x2E5220, {0x48, 0x39, 0x0D, 0x99, 0xEF, 0xBA, 0x02, 0x75, 0x16, 0x8B, 0x81, 0xB8}, "nothing over this window"};  // (window) -> 1: it may take a press; not while a page of its own is up
constexpr Function kMenuButton {0x2F3950, {0x48, 0x89, 0x6C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89}, "a button"};  // (window, 2, 2, x, y, width, its text's x, look, text)
constexpr Function kMenuLine {0x2F2BA0, {0x48, 0x83, 0xEC, 0x58, 0x44, 0x8B, 0x94, 0x24, 0x88, 0x00, 0x00, 0x00}, "a line"};  // (window, x, y, width, colour, colour)
constexpr Function kMenuShade {0x2F13E0, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89}, "a shade"};  // (window, x, y, width, height, colour)
constexpr std::uintptr_t kNewGameStep = 0x2E9C1C8, kNewGameBefore = 0x2E9C1CC;  // i32: the step; the one before it, for the way pages move
constexpr std::uintptr_t kLabelLook = 0x548980;    // of its label, and of a page's
constexpr int kPagePicked = 0x106, kSetVibration = 0x10;  // of a page, i16 * 16: the button; of kSettings, i32
constexpr int kNewGameWord = 0x57, kVibrationWords = 0x59, kOnWord = 0x2E, kOffWord = 0x2F;  // text numbers
constexpr std::uint32_t kModeTitle = 3;           // kAppMode
constexpr std::uintptr_t kTitleState = 0x2EE8BB8, kTitleRow = 0x2EE8BB0, kTitleLastRow = 0x2EE8BB4, kTitleIdle = 0x2EE8BA4;
// Before the menu: three pictures (copyright, logos), each loaded, shown for 300 frames and faded for 10, counted in kTitleIdle, while
// the save folder is looked at (kSaveCheck: 0 = nothing under way); then the menu's own opening, which any press cuts short.
constexpr int kLogoSteps[] = {6, 7, 0xB, 0xC, 0x10}, kLastLogoStep = 0x11, kTitleOpening = 0x1A;
constexpr std::uintptr_t kSaveCheck = 0x2EE8F50, kAnyPressed = 0x298C9B4;  // u32s
constexpr Function kPickTarget {0x2B8250, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89}, "whom an enemy goes for"};  // (enemy, percent[4], how far, most who aim already)
constexpr int kTitleMenu = 0x1B, kTitleNewGame = 0x24, kTitleIdleFrom = 0x9C9;
constexpr std::uintptr_t kTheater = 0x22EC08C;    // i32: the game has been finished: four rows
constexpr std::uintptr_t kTitleFade = 0x233FDDC;  // u32: 0x80 = the rows take a press
constexpr std::uintptr_t kMenuWindow = 0x2E1F470, kNewGameYes = 0x2E9C1C4;  // u32: a window is open; NEW GAME's was closed with Yes
constexpr std::uintptr_t kSettings = 0x2E1F4D8;   // pointer
constexpr int kSetDifficulty = 0x2C;              // i32: 0 Beginner, 1 Final Mix, 2 Proud
constexpr int kAbilities = 0x44, kAbilitiesMost = 0x30;  // Sora's, a byte each in kCharacters, 0x80 = has it, but off
// Game Over: its menu, and the steps that wait for it
constexpr Function kOverOpen {0x18B9B0, {0x48, 0x83, 0xEC, 0x28, 0x33, 0xC9, 0xC7, 0x05, 0xE8, 0x4D, 0x1B, 0x02}, "Game Over menu"};
constexpr Function kOverMenu {0x18BA00, {0x48, 0x83, 0xEC, 0x28, 0x83, 0x3D, 0xD5, 0xD4, 0xD0, 0x02, 0x00, 0x75}, "Game Over: the pick"};
constexpr Function kCopyBack {0x2CF3C0, {0x41, 0xB8, 0x00, 0x6C, 0x01, 0x00, 0x48, 0x8D, 0x15, 0x93, 0x0B, 0xB3}, "Continue: the save as the room was entered"};
constexpr Function kCopyMake {0x2CF3E0, {0x41, 0xB8, 0x00, 0x6C, 0x01, 0x00, 0x48, 0x8D, 0x15, 0x73, 0x9F, 0xB1}, "the copy of the save, as a room is entered"};
constexpr Function kOverList {0x18BA60, {0x48, 0x83, 0xEC, 0x28, 0x83, 0x3D, 0x05, 0x3A, 0xC9, 0x02, 0x00, 0x75}, "Game Over: the save list"};
constexpr std::uintptr_t kOverWindow = 0x2E98EE0, kOverAnswer = 0x2E98EE4, kOverClosing = 0x2E98EF8;  // u32: up; row; 1 = a row was pressed
constexpr int kContinueWord = 0x63;  // its first option's text number
constexpr Function kOverRows {0x2F9420, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57}, "Game Over: its two rows"};  // (window)
constexpr int kRowCount = 0xF8, kRowMoves = 0xFC, kRowNow = 0xFE;  // of a menu's window, i16: rows; moving; 16 * the chosen one
constexpr std::uintptr_t kLoadRow = 0x2F9836;                      // in there: from here to 0x2F98F1 it draws Load
constexpr std::uintptr_t kListLoaded = 0x2E959F0;  // u32: the save list was closed by loading one
constexpr Function kMenuSound {0x17A040, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x45, 0x33, 0xC0, 0x8B, 0xD9, 0x8B}, "menu sound"};

// Voices of a fight (kh1_voice.cpp). A line is a number in a member's own voice file, or lies in a character's file.
constexpr Function kSay {0x290080, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "say a line"};  // (actor, line)
constexpr Function kReadyLine {0xD2CB0, {0x48, 0x83, 0xEC, 0x28, 0x83, 0x3D, 0x75, 0x39, 0x40, 0x00, 0x00, 0x74}, "ready a line"};  // (file, line, 0, 0)
constexpr Function kPlayLine {0xD2CD0, {0x48, 0x83, 0xEC, 0x28, 0x83, 0x3D, 0x55, 0x39, 0x40, 0x00, 0x00, 0x74}, "play a line"};
constexpr Function kStopLine {0xE0650, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "stop a line"};  // (file, line)
constexpr Function kReadyFileLine {0xD3200, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48}, "ready a line of a character"};  // (it, size, 0)
constexpr Function kClearSlot {0xE0D40, {0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC}, "clear a song's slot"};  // (slot)
constexpr std::uintptr_t kSoundFiles = 0x4D65D8;  // the first of the sound files loaded: +8 the next, +0x10 i32 slot, +0x30 its name
constexpr std::int32_t kNoSlot = 0xFFFF;
constexpr Function kPlayFileLine {0xD3370, {0x40, 0x53, 0x55, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x78, 0x48, 0x8B}, "play a line of a character"};
constexpr Function kStopFileLine {0xD34F0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0xE7, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xC8}, "stop a line of a character"};
constexpr Function kLinePlays {0xD34C0, {0x48, 0x83, 0xEC, 0x28, 0x4D, 0x85, 0xC0, 0x74, 0x14, 0x49, 0x8B, 0xC8}, "does a line play"};  // (file, line, 0) or (-1, -1, it)
constexpr std::uintptr_t kVoiceBanks = 0x2D37270;    // i8 per character: which voice file is his, -1 = none
constexpr std::uint32_t kNoVoices = 0x100000;        // of kStateFlags

// Gummi flights (kh1_gummi.cpp): mode 7, whose screens are the world map and the flight.
constexpr std::uint32_t kFlightMenu = 7;             // kMenuKind in a Gummi flight
constexpr std::uint32_t kModeGummi = 7;              // kAppMode
constexpr Function kDrawShip {0x235CA0, {0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x49, 0x8D, 0xAB, 0x38, 0xFD, 0xFF, 0xFF}, "draw the ship"};  // (place in the drawing order; it takes four)
constexpr Function kTaskBusy {0x20ECF0, {0x85, 0xC9, 0x79, 0x03, 0x33, 0xC0, 0xC3, 0x48, 0x8B, 0x05, 0xB2, 0xCA}, "is a flight's task still busy"};  // (task): the flight waits for its loading by it
constexpr std::uintptr_t kLoadAsked = 0x23FAF7, kLoadAskedAgain = 0x23FB0C;  // where the flight's screen asks that
constexpr Function kPathPoint {0x247570, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00}, "a point of a course"};  // (how far along, where to put it, path)
constexpr Function kObjectHit {0x246360, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89}, "a shot hits something of a course"};  // (number, its matrix, kind of shot): 0 gone, 1 can't be hurt, 2 hurt, 3 destroyed, with its prize and score
constexpr Function kObjectThere {0x246300, {0x44, 0x8B, 0x05, 0x89, 0xEB, 0x56, 0x02, 0x33, 0xC0, 0x45, 0x85, 0xC0}, "something of a course that is there"};  // (number): its record, kind (2, 3: can be shot) at +0, matrix at +0x30
constexpr Function kFlightAim {0x233890, {0x4C, 0x8B, 0xDC, 0x55, 0x49, 0x8D, 0xAB, 0x98, 0xFD, 0xFF, 0xFF, 0x48}, "what the ship aims at"};  // (), last of a flight's step but the picture
constexpr Function kShowEffect {0x2329F0, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48}, "a flight's effect"};  // (which, order, matrix, size f32[4], file): its place of 256, -1 = none free
constexpr Function kKeepEffect {0x232490, {0x85, 0xC9, 0x78, 0x13, 0x48, 0x63, 0xC1, 0x48, 0x8D, 0x0C, 0xC0, 0x48}, "keep a flight's effect"};  // (place): nobody else gets it
constexpr Function kMoveEffect {0x232740, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x63, 0xD9, 0x4C, 0x8B, 0xC2}, "move a flight's effect"};  // (place, matrix)
constexpr Function kEndEffect {0x232450, {0x4C, 0x8B, 0x0D, 0x29, 0x62, 0x47, 0x02, 0x48, 0x63, 0xD1, 0x85, 0xC9}, "end a flight's effect"};  // (place)
constexpr std::uintptr_t kFlightEffects = 0x268C420;  // pointer: the file they are in
constexpr std::uintptr_t kEffectPlaces = 0x26A8680;   // pointer: 0x48 each; whose it is at +0x3C, 0 = no enemy's
constexpr std::uintptr_t kShots = 0x26ACCD0;          // ours in the air: used at +0 (u8), effect +0xC (i16), its place +0xE (i16), matrix +0x20, size +0x70
constexpr int kShotCount = 0x180, kShotSize = 0x90;
constexpr std::uintptr_t kShipHp = 0x26A995C, kShipMaxHp = 0x26A9B60;  // i32, of the ship in flight (ARM)
constexpr std::uintptr_t kGate = 0x26BB9F0;           // i32: 0 = not between two courses
constexpr int kCourseRoute = 0x564;                   // i32 of the course: kFlightRoute, or where a gate led
constexpr std::uintptr_t kGummiScreen = 0x50A4D8;    // i32: 0 the flight, 1 the world map, -1 between them
constexpr std::uintptr_t kFlightRoute = 0x268C47C, kFlightPoint = 0x50A4D0;  // i32: which course, and which start on it (-1: its beginning)
constexpr std::uintptr_t kShipThere = 0x268C688;     // u32: the ship is up
constexpr std::uintptr_t kCourse = 0x268B860;        // pointer to the course being flown; at +0 the matrix it is seen through from the ship
constexpr int kCoursePath = 0x540, kCourseAlong = 0x558, kCourseBack = 0x560;  // pointer; f32; u32: flown from its end
constexpr std::uintptr_t kShipBlocks = 0x268C780;    // the ship being flown: i32 how many blocks, its middle and size, at +0x34 the blocks
constexpr std::uintptr_t kShipAt = 0x26A8710;        // f32 [4][4]
constexpr std::uintptr_t kShipAlpha = 0x525B54;      // f32
constexpr std::uintptr_t kBlockTable = 0x2699E68;    // pointer: a row per kind of block, its model at +8 (i8, -1 = none)
constexpr int kBlockRow = 0x1C, kBlockKinds = 0xA0, kBlockModels = 0xC0;
constexpr std::uintptr_t kDrawRoom = 0x268B810;      // pointer to where a frame's drawing is put next, five kinds of it; at +4000 which of two rooms
constexpr std::uintptr_t kDrawStarts = 0x268DB10;    // the two rooms' beginnings, 0x30 apart

}  // namespace kh1coop::game
