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
constexpr int kParty = 0x48E;
constexpr std::uintptr_t kBoxes = 0x283B390;
constexpr int kBoxSize = 0xBA0, kBoxCount = 5;  // u32 at +0: 0 = free
constexpr int kBoxAge = 0x0C;                   // i32, frames it has stood open: it closes after 90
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
constexpr int kDrawPos = 0x50;     // the position the last frame was drawn at
constexpr int kCharacter = 0x130;  // u32: handle of who it is
constexpr int kYawWanted = 0x150;  // float
constexpr int kMotion = 0x164;     // u32: the slot playing (low 16 bits)
constexpr int kMotionTime = 0x16C; // float
constexpr int kMotionQueue = 0x17C; // the motions to come, the next one first
constexpr int kStatus = 0x374;     // bit 0 = in use, bit 1 = on its way out, kBattleBit
constexpr std::uint32_t kBattleBit = 0x40000;  // an attack sets it, the game clears it on Sora a while after the fight
constexpr int kMotionTables = 0x1D0;           // of an actor: what kVariant gets
constexpr int kMotionPlayed = 0x168;           // u32: which of the file's motions the slot came down to
constexpr int kHeld = 0x14C;                   // u32: handle; none, or bit 0x4000 of the actor's first field = plain hands
constexpr int kVelocity = 0x3C0;   // float x, y, z and three more

// A skeleton, 0x200 bytes (built at exe+0x1D5B10): what the draw function reads of it. The model file's part "MOBJ" (found
// by the file's first offset, +4) holds handles once it is made ready.
constexpr int kSkeleton = 0x15C;                  // of an actor, u32: handle
constexpr int kSkeletonSize = 0x200;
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
constexpr Function kFromHandle {0x38ADC0, {0x85, 0xC9, 0x75, 0x03, 0x33, 0xC0, 0xC3, 0xE9, 0x74, 0x01, 0x00, 0x00}, "from handle"};
// (skeleton, view, how, actor): copies the skeleton's matrices and puts its model in line to be drawn. Every character's.
constexpr Function kDraw {0x1D4070, {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41}, "draw"};
constexpr Function kPackageOf {0xE2B20, {0x4C, 0x8B, 0x1D, 0xF9, 0x84, 0x0C, 0x02, 0x4C, 0x8B, 0xD1, 0x4D, 0x8B}, "package of a file"};

constexpr Function kEnter {0x17D530, {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0xD5, 0x09, 0x1B, 0x02, 0x48}, "enter a room"};   // (entrance): what doors call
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

// A room's placement record, 0x78 bytes. The base is the scripted Kairi of the Secret Place (di03.ard): kind 2, no AI
// and no battle numbers, so nothing fights with it and no battle starts.
constexpr int kRecordSize = 0x78;
constexpr int kRecFlags = 0x04;    // bits 0 and 1: the room neither loads nor spawns it
constexpr int kRecModel = 0x08;    // handle of the loaded model file
constexpr int kRecPos = 0x1C;      // float x, y, z, yaw
constexpr int kRecChar = 0x4C;     // u16; 200 = "someone in a scene"
constexpr int kRecSlot = 0x55, kRecSlots = 0x56, kRecGroup = 0x58, kRecWeight = 0x59;
constexpr int kRecModelName = 0x60, kRecMotionName = 0x64;

}  // namespace kh1coop::game
