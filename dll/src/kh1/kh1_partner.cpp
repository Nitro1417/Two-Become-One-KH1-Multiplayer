// The other player on this screen: a character of the game's own files (Sora, Riku or Kairi), loaded into memory of ours
// and built by the game's own spawn function from a placement record of ours, with no AI, then moved by hand every frame.
//
// The room's own table is left alone: the game looks records and motions up through two small functions, and we answer
// those for our record and our model only. A room change throws every character away, so ours is loaded again in the
// next room. How the game's side works, and what is still unproven: docs/KH1.md.
#include <windows.h>
#include <intrin.h>

#include <cmath>
#include <cstring>

#include "kh1.hpp"
#include "kh1_retarget.hpp"

namespace kh1coop {
namespace {

using namespace game;

// With a body, the game plays Sora (model and motions) and that body is what gets drawn, in his pose: so they have all of
// his moves. Riku's own files have one way to run and one attack combo, Kairi's only a way to stand and one to walk.
// Riku is the one with Soul Eater; xa_ex_1010 is the same with the wooden sword of the islands.
struct Files {
    const char *model, *motions, *name, *body;
    const BodyMap* map;
};
constexpr Files kFiles[] = {{"xa_ex_0010.mdls", "xa_ex_0010.mset", "Sora", nullptr, nullptr},
                            {"xa_ex_0010.mdls", "xa_ex_0010.mset", "Riku", "xa_ex_1560.mdls", &kRikuMap},
                            {"xa_ex_0010.mdls", "xa_ex_0010.mset", "Kairi", "xa_ex_1020.mdls", &kKairiMap}};

constexpr std::uint32_t kOurId = 0x00027FF0;  // kind 2, a number no room comes near
// Handles are 32 MB areas and the game has 64 of them for good, so all of ours lives in one.
constexpr std::size_t kArea = 0x2000000, kPart = 0x800000;  // record, model, motions, body: 8 MB each is far more than enough
constexpr std::uint32_t kSettleMs = 1500;    // after a room opens, before anything is loaded into it
constexpr std::uint32_t kLoadMs = 5000;      // a file not there by then isn't coming (the room was closed under it)
constexpr int kTries = 3;                    // spawns refused in one room before we give up on it
constexpr int kKeepFree = 8;                 // places in the actor table left to the room
constexpr float kRelax = 10.0f;              // the same from one stance into the other, as the game does it
constexpr float kBlend = 5.0f;               // frames from one motion into the next

enum class Step { kIdle, kBody, kModel, kMotions, kLoaded };

std::uintptr_t g_record = 0, g_model = 0, g_motions = 0, g_body = 0, g_skeleton = 0;
Retarget g_retarget;
Step g_step = Step::kIdle;
Character g_loaded = Character::kCount;  // whose files are in our memory
std::uint32_t g_since = 0, g_roomSince = 0, g_room = ~0u;
std::uint32_t g_size = 0;                // of the file that just came in, 0 = not yet
bool g_good = false;                     // it's a file we know, and it was made ready
std::uintptr_t g_waitingFor = 0;
std::uintptr_t g_actor = 0;
std::uint16_t g_motion = 0xFFFF;
std::uint8_t g_motionCount = 0;
std::uint8_t g_stance = 0;               // their kBattle and kPlainHands
int g_tries = 0;

using FindRecordFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using MotionsOfFn = std::uintptr_t(__fastcall*)(std::uintptr_t);
using HandleOfFn = std::uint32_t(__fastcall*)(std::uintptr_t);
using LoadedFn = void(__fastcall*)(std::uint32_t, std::uint64_t, std::uintptr_t);
using QueueLoadFn = std::uint32_t(__fastcall*)(const char*, std::uintptr_t, LoadedFn, std::uint32_t);
using FixFn = void(__fastcall*)(std::uintptr_t);
using SpawnFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using PackageOfFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t);
using FromHandleFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using DrawFn = void*(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t);
using VariantFn = std::uint64_t(__fastcall*)(std::uintptr_t, std::uint64_t, int, int);
using PlayMotionFn = void*(__fastcall*)(std::uintptr_t, std::uint32_t, float);

FindRecordFn g_findRecord = nullptr;
MotionsOfFn g_motionsOf = nullptr;
PlayMotionFn g_playMotion = nullptr, g_setMotion = nullptr, g_nextMotion = nullptr;
VariantFn g_variant = nullptr;
bool g_ours = false;  // the motion being started is the one we want

std::uintptr_t __fastcall HookFindRecord(std::uint32_t id) { return id == kOurId ? g_record : g_findRecord(id); }

std::uintptr_t __fastcall HookMotionsOf(std::uintptr_t model) {
    return model == g_model ? g_motions : g_motionsOf(model);
}

// To the game ours is someone who stands still, so one frame after we made them run it had them stand again (seen in
// the real game, 2026-12-30). Only we choose their motions.
void* LeftOut(std::uintptr_t actor, std::uint32_t motion, void* caller) {
    static std::uint32_t seen[8];
    const auto from = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(caller) - Exe());
    for (std::uint32_t& s : seen) {
        if (s == from) break;
        if (s) continue;
        s = from;
        Log("partner: exe+0x%X wanted motion 0x%X: left out", from, motion);
        break;
    }
    return reinterpret_cast<void*>(actor + kMotionQueue);  // what the functions give back
}

bool ByTheGame(std::uintptr_t actor) { return actor && actor == g_actor && !g_ours; }

void* __fastcall HookPlayMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) ? LeftOut(actor, motion, _ReturnAddress()) : g_playMotion(actor, motion, blend);
}
void* __fastcall HookSetMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) ? LeftOut(actor, motion, _ReturnAddress()) : g_setMotion(actor, motion, blend);
}
void* __fastcall HookNextMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) ? LeftOut(actor, motion, _ReturnAddress()) : g_nextMotion(actor, motion, blend);
}

// Our Sora stands, walks and runs as they do: the game would go by its own fights and by what our Sora holds (nothing).
std::uint64_t __fastcall HookVariant(std::uintptr_t tables, std::uint64_t slot, int plainHands, int battle) {
    if (g_actor && tables == g_actor + kMotionTables) plainHands = (g_stance & kPlainHands) != 0, battle = (g_stance & kBattle) != 0;
    return g_variant(tables, slot, plainHands, battle);
}

// The game draws our Sora: it gets the body's skeleton instead, in the same pose. Ours only, so nothing else changes.
DrawFn g_draw = nullptr;
std::uintptr_t FromHandle(std::uint32_t handle) { return Call<FromHandleFn>(kFromHandle)(handle); }

void* __fastcall HookDraw(std::uintptr_t skeleton, std::uintptr_t view, std::uintptr_t how, std::uintptr_t actor) {
    if (actor && actor == g_actor && g_retarget.Ready() && skeleton == FromHandle(Read<std::uint32_t>(actor + kSkeleton))) {
        if (const std::uintptr_t now = FromHandle(Read<std::uint32_t>(skeleton + kSkelMatrices))) {
            g_retarget.Apply(reinterpret_cast<const Matrix*>(now), Read<float>(actor + kPos + 4),
                             reinterpret_cast<Matrix*>(g_skeleton + kSkeletonSize));
            skeleton = g_skeleton;
        }
    }
    return g_draw(skeleton, view, how, actor);
}

std::int32_t Int(std::uintptr_t at) { return Read<std::int32_t>(at); }

// The offsets a model or motion file starts with: 0x80 first, then rising, all inside the file. The last one may be its
// end rounded up to 0x80 (Sora's motions).
bool LooksRight(std::uintptr_t file, std::uint32_t size) {
    std::int32_t before = 0x80;
    if (Int(file + 4) != before) return false;
    for (int i = 1; i < 4; ++i) {
        const std::int32_t at = Int(file + 4 + 4 * i);
        if (at < before || static_cast<std::uint32_t>(at) > ((size + 0x7F) & ~0x7Fu)) return false;
        before = at;
    }
    return true;
}

// As the game does after each of the two files (exe+0x286290 and exe+0x286320).
void FixModel(std::uintptr_t f) {
    Call<FixFn>(kRelocate)(f + Int(f + 4));
    if (Int(f + 0x0C) > Int(f + 0x08)) Call<FixFn>(kFixModelA)(f + Int(f + 0x08));
    if (Int(f + 0x18) > Int(f + 0x14)) Call<FixFn>(kFixModelB)(f + Int(f + 0x14));
}
void FixMotions(std::uintptr_t f) {
    Call<FixFn>(kRelocate)(f + Int(f + 4));
    if (Int(f + 0x10) <= Int(f + 0x0C)) return;
    const std::uintptr_t table = f + Int(f + 0x0C);
    for (int i = 0; i < 10; ++i)
        if (Int(table + 8 + 4 * i) > Int(table + 4 + 4 * i)) Call<FixFn>(kFixMotion)(table + Int(table + 4 + 4 * i));
}

// From the game's file loader, on the frame's thread. The file is made ready here, where the game does it too: it finds
// a model's HD textures through the package the loader just noted for this address (exe+0xE2B20). Loading over an old
// file takes the old note out first (exe+0x28C390), so another character in the same place gets its own textures.
void __fastcall OnLoaded(std::uint32_t size, std::uint64_t, std::uintptr_t destination) {
    if (destination != g_waitingFor || !size) return;
    g_waitingFor = 0;
    g_size = size;
    g_good = size <= kPart && LooksRight(destination, size);
    if (g_good) destination == g_motions ? FixMotions(destination) : FixModel(destination);
}

void Load(const char* file, std::uintptr_t to, Step step, std::uint32_t nowMs) {
    g_size = 0;
    g_waitingFor = to;
    g_step = step;
    g_since = nowMs;
    Call<QueueLoadFn>(kQueueLoad)(file, to, OnLoaded, 0);
}

// The body's own skeleton, as the game builds one (exe+0x1D5B10), but in our memory: no place of the game's is used up and
// a closing room has nothing of it to throw away. Its face doesn't move: the texture changes (+0x18) are left out.
bool MakeBody(const BodyMap& map) {
    const std::uintptr_t sora = g_model + Int(g_model + 4), body = g_body + Int(g_body + 4);
    auto part = [](std::uintptr_t obj, int field) { return FromHandle(Read<std::uint32_t>(obj + field)); };
    const std::uintptr_t soraModel = part(sora, kObjModel), model = part(body, kObjModel);
    if (!soraModel || !model) return false;
    auto joints = [](std::uintptr_t m) { return reinterpret_cast<const FileJoint*>(FromHandle(Read<std::uint32_t>(m + kModelJoints))); };
    if (!g_retarget.Set(map, joints(soraModel), Read<std::int16_t>(soraModel), joints(model), Read<std::int16_t>(model)))
        return false;
    std::memset(reinterpret_cast<void*>(g_skeleton), 0, kSkeletonSize + sizeof(Matrix) * map.bodyJoints);
    Write<std::uintptr_t>(g_skeleton, g_skeleton + kSkelParts);
    const std::uintptr_t parts[5] = {model, part(body, kObjShadow), part(body, kObjExtra), part(body, kObjTextures), body};
    std::memcpy(reinterpret_cast<void*>(g_skeleton + kSkelParts), parts, sizeof(parts));
    Write<std::uint32_t>(g_skeleton + kSkelMatrices, Call<HandleOfFn>(kHandleOf)(g_skeleton + kSkeletonSize));
    return true;
}

void MakeRecord(const Pose& p) {
    auto* r = reinterpret_cast<std::uint8_t*>(g_record);
    std::memset(r, 0, kRecordSize);
    Write<std::uint32_t>(g_record, kOurId);
    Write<std::uint32_t>(g_record + kRecFlags, 0x1C28 | 3);
    Write<std::uint32_t>(g_record + kRecModel, Call<HandleOfFn>(kHandleOf)(g_model));
    const float place[4] = {p.x, p.y, p.z, p.yaw}, one[3] = {1, 1, 1};
    std::memcpy(r + kRecPos, place, sizeof(place));
    std::memcpy(r + 0x2C, one, sizeof(one));
    Write<float>(g_record + 0x44, 100.0f);
    Write<std::uint16_t>(g_record + kRecChar, 200);
    r[0x54] = 4;
    r[kRecSlots] = 1;
    r[kRecGroup] = 0x7F;  // no wave of enemies counts it
    r[kRecWeight] = 0;
    std::memcpy(r + 0x68, "COOP", 5);
}

bool RoomForOne() {
    int free = 0;
    for (int i = 0; i < kActorCount; ++i) free += !(Read<std::uint32_t>(Exe() + kActors + i * kActorSize + kStatus) & 1);
    return free > kKeepFree;
}

// Ours is still ours: the place in the table is in use, not on its way out, and holds our id.
bool Alive() {
    return g_actor && (Read<std::uint32_t>(g_actor + kStatus) & 3) == 1 && Read<std::uint32_t>(g_actor + kId) == kOurId;
}

void Remove(const char* why) {
    if (Alive()) {
        Call<FixFn>(kRemove)(g_actor);
        Log("partner: taken away (%s)", why);
    }
    g_actor = 0;
}

// The room closed: every actor and texture in it is gone, and what we loaded for it is of no use any more.
void RoomClosed(std::uint32_t nowMs) {
    if (g_actor) Log("partner: gone with the room");
    g_actor = 0;
    g_tries = 0;
    g_roomSince = nowMs;
    if (g_step == Step::kLoaded) g_step = Step::kIdle;
}

void Spawn(const Pose& p) {
    ++g_tries;
    if (!RoomForOne()) return Log("partner: this room has no place left for another character");
    // Without its package the game would write through a null pointer while building Sora (exe+0x27F6E9).
    if (!Call<PackageOfFn>(kPackageOf)(g_model, 0)) {
        g_step = Step::kIdle;
        return Log("partner: the game forgot the model's package (try %d)", g_tries);
    }
    MakeRecord(p);
    g_stance = p.flags & (kBattle | kPlainHands);
    const std::uintptr_t actor = Call<SpawnFn>(kSpawn)(kOurId);
    const std::uintptr_t first = Exe() + kActors;
    if (actor < first || actor >= first + static_cast<std::uintptr_t>(kActorCount) * kActorSize)
        return Log("partner: the game refused the character (try %d)", g_tries);
    g_actor = actor;
    g_motion = 0xFFFF;
    Log("partner: %s stands in world %u room %u (actor %d)", kFiles[p.character].name, p.world, p.room,
        static_cast<int>((actor - first) / kActorSize));
}

void Drive(const Pose& p) {
    const float at[4] = {p.x, p.y, p.z, 1}, facing[4] = {std::sin(p.yaw), 0, std::cos(p.yaw), 0};
    auto put = [](int field, const float (&v)[4]) { std::memcpy(reinterpret_cast<void*>(g_actor + field), v, sizeof(v)); };
    put(kPos, at);
    put(kForward, facing);
    put(kFacing, facing);
    Write(g_actor + kYaw, p.yaw);
    Write(g_actor + kYawWanted, p.yaw);
    std::memset(reinterpret_cast<void*>(g_actor + kVelocity), 0, 6 * sizeof(float));  // no falling between two frames
    const std::uint16_t want = p.motion;
    const std::uint8_t stance = p.flags & (kBattle | kPlainHands);
    const bool other = stance != g_stance;
    g_stance = stance;
    // The same standing or walking motion again goes on by itself; an attack starts over.
    if (want == g_motion && (p.motionCount == g_motionCount || want < 0x48)) {
        // They relaxed, or saw an enemy: the same slot, another motion. The game's own "set" leaves it be if it isn't.
        if (!other || want > 3) return;
        g_ours = true;
        Call<PlayMotionFn>(kSetMotion)(g_actor, want, kRelax);
        g_ours = false;
        return;
    }
    g_motion = want;
    g_motionCount = p.motionCount;
    g_ours = true;
    Call<PlayMotionFn>(kPlayMotion)(g_actor, want, kBlend);
    g_ours = false;
}

// One step of getting `who`'s files into this room.
void LoadStep(Character who, std::uint32_t nowMs) {
    const Files& files = kFiles[static_cast<int>(who)];
    switch (g_step) {
        case Step::kLoaded:
            if (g_loaded == who) return;
            [[fallthrough]];
        case Step::kIdle:
            g_loaded = who;
            g_retarget = {};
            if (files.body) return Load(files.body, g_body, Step::kBody, nowMs);
            return Load(files.model, g_model, Step::kModel, nowMs);
        case Step::kBody:
        case Step::kModel:
        case Step::kMotions: {
            const bool model = g_step == Step::kModel;
            const char* file = g_step == Step::kBody ? files.body : model ? files.model : files.motions;
            if (!g_size) {
                if (nowMs - g_since > kLoadMs) {
                    Log("partner: %s didn't load", file);
                    g_step = Step::kIdle;
                    ++g_tries;
                }
                return;
            }
            // The room closed, or they changed character, while it was on its way: from the start again.
            if (g_loaded != who || static_cast<std::int32_t>(g_roomSince - g_since) > 0) {
                g_step = Step::kIdle;
                return;
            }
            if (!g_good) {
                Log("partner: %s isn't a file we know", file);
                g_step = Step::kIdle;
                g_tries = kTries;
                return;
            }
            if (g_step == Step::kBody) return Load(files.model, g_model, Step::kModel, nowMs);
            if (model) return Load(files.motions, g_motions, Step::kMotions, nowMs);
            g_step = Step::kLoaded;
            if (files.map && !MakeBody(*files.map)) Log("partner: %s's joints aren't the ones we know: shown as Sora", files.name);
            Log("partner: %s is loaded", files.name);
        }
    }
}

}  // namespace

bool PartnerInit() {
    auto* raw = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 2 * kArea, MEM_RESERVE, PAGE_NOACCESS));
    const std::uintptr_t area = (reinterpret_cast<std::uintptr_t>(raw) + kArea - 1) & ~(kArea - 1);
    if (!raw || !VirtualAlloc(reinterpret_cast<void*>(area), 4 * kPart, MEM_COMMIT, PAGE_READWRITE))
        return Log("partner: no memory"), false;
    g_record = area + 0x100;  // not the area's first byte: a handle of 0 bits there would read as "none"
    g_model = area + kPart;
    g_motions = area + 2 * kPart;
    g_body = area + 3 * kPart;
    g_skeleton = area + 0x1000;  // in the record's part
    return Hook(kDraw, reinterpret_cast<void*>(&HookDraw), reinterpret_cast<void**>(&g_draw)) &&
           Hook(kFindRecord, reinterpret_cast<void*>(&HookFindRecord), reinterpret_cast<void**>(&g_findRecord)) &&
           Hook(kMotionsOf, reinterpret_cast<void*>(&HookMotionsOf), reinterpret_cast<void**>(&g_motionsOf)) &&
           Hook(kPlayMotion, reinterpret_cast<void*>(&HookPlayMotion), reinterpret_cast<void**>(&g_playMotion)) &&
           Hook(kSetMotion, reinterpret_cast<void*>(&HookSetMotion), reinterpret_cast<void**>(&g_setMotion)) &&
           Hook(kVariant, reinterpret_cast<void*>(&HookVariant), reinterpret_cast<void**>(&g_variant)) &&
           Hook(kNextMotion, reinterpret_cast<void*>(&HookNextMotion), reinterpret_cast<void**>(&g_nextMotion));
}

void PartnerFrame(const Pose* partner, const Pose& mine, std::uint32_t nowMs) {
    const std::uint32_t room = Read<std::uint32_t>(Exe() + kWorld) << 16 | (Read<std::uint32_t>(Exe() + kRoom) & 0xFFFF);
    if (room != g_room || !Read<std::uintptr_t>(Exe() + kSoraActor) || (g_actor && !Alive())) {
        g_room = room;
        return RoomClosed(nowMs);
    }
    const bool here = partner && partner->field && mine.field && partner->world == mine.world && partner->room == mine.room;
    if (!here) {
        if (g_actor) Remove(!partner ? "not connected" : !mine.field ? "a scene here" : "they are somewhere else");
        if (g_step != Step::kIdle && g_step != Step::kLoaded) LoadStep(g_loaded, nowMs);
        return;
    }
    const auto who = static_cast<Character>(partner->character);
    if (nowMs - g_roomSince < kSettleMs || g_tries >= kTries) return;
    if (g_loaded != who && g_actor) return Remove("another character");
    if (g_step != Step::kLoaded || g_loaded != who) return LoadStep(who, nowMs);
    if (!g_actor) Spawn(*partner);
    if (g_actor) Drive(*partner);
}

}  // namespace kh1coop
