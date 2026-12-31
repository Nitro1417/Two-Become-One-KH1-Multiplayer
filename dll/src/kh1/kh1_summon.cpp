// Whom the other player has summoned (Simba, Genie, Tinker Bell...), seen here too. The creature belongs to one game: it fights
// there, and its hits count here as its summoner's. This side only shows it, the way kh1_partner.cpp shows the other player: the
// game's own files of that creature, a character without an AI, moved along by what the other game says of its own one.
#include <windows.h>

#include <cmath>
#include <cstring>

#include "kh1.hpp"
#include "kh1_proto.hpp"

namespace kh1coop {
namespace {

using namespace game;

// The six of summon.ard, in its order: the lower half of a summoned actor's id.
// That table names a model and a motion file for each, but most of those motion files don't exist: the game loads two bundles.
// Bundle: how many parts, then where each starts and where the last one ends; parts may be empty. First: 1 the model, 2 and 3
// motions, 5 effects. Second: 1 and 2 motions, 3 effects, which for two of them come out of a file of their own, loaded there.
// Which motions a creature goes by changes while it is out, so its own game says so (SummonPacket::sets).
struct Files {
    const char *first, *second, *name, *effects;
};
constexpr Files kFiles[] = {{"xs_dumbo.dat", "xs_dumbo.dbt", "Dumbo", nullptr}, {"xs_bambi.dat", "xs_bambi.dbt", "Bambi", nullptr},
                            {"xs_genie.dat", "xs_genie.dbt", "Genie", "genie.dpx"}, {"xs_tink.dat", "xs_tink.dbt", "Tinker Bell", nullptr},
                            {"xs_mushu.dat", "xs_mushu.dbt", "Mushu", nullptr}, {"xs_simba.dat", "xs_simba.dbt", "Simba", "simba.dpx"}};
constexpr std::uint32_t kInBundle = 0x80;           // where part 1 starts
constexpr int kList = 0xC0;                         // of a motion set: its list of clips
constexpr int kSets = 4;                            // first bundle's 2 and 3, second one's 1 and 2
constexpr int kInUse = 2, kTables = 0x10;           // an actor has tables for two sets, the second for motions from 0xC8 on
constexpr int kCreatures = 6, kNone = -1;
constexpr std::uint32_t kMagic = 0x4331484B;  // "KH1C"
constexpr std::uint32_t kEveryMs = 33, kSilentMs = 600, kSettleMs = 1500, kLoadMs = 5000;
constexpr int kTries = 3;
constexpr float kBlend = 5.0f;

#pragma pack(push, 1)
struct SummonPacket {
    std::uint32_t magic;
    std::uint8_t which;  // of kFiles
    std::uint8_t sets[kInUse];  // the motion sets it goes by, from 1; 0 = none
    Pose p;              // the creature's: place, facing, motion. `field` = 0 while it is still being called
};
#pragma pack(pop)

PoseBuffer g_poses;
int g_which = kNone;                  // whom they have, as last heard
std::uint32_t g_heardMs = 0;
enum class Step { kIdle, kModel, kMotions, kEffects, kLoaded } g_step = Step::kIdle;
int g_loaded = kNone, g_tries = 0;
std::uint32_t g_since = 0, g_roomSince = 0, g_room = ~0u, g_size = 0;
std::uintptr_t g_waitingFor = 0;
bool g_good = false;
std::uintptr_t g_effectsAt = 0, g_sets[kSets] = {};
std::uint8_t g_wanted[kInUse] = {}, g_using[kInUse] = {};
std::uint16_t g_motion = 0xFFFF;
std::uint8_t g_motionCount = 0;

using QueueLoadFn = std::uint32_t(__fastcall*)(const char*, std::uintptr_t, void(__fastcall*)(std::uint32_t, std::uint64_t, std::uintptr_t), std::uint32_t);

// Ours came in while our player's own summon was loading: that one would wait forever (seen 2026-12-31, both summoning at once).
using PicturesFn = std::uint64_t(__fastcall*)(std::uintptr_t);
PicturesFn g_pictures = nullptr;
std::uint64_t __fastcall HookPictures(std::uintptr_t package) {
    const std::uint32_t step = Read<std::uint32_t>(Exe() + kSummonStep);
    const std::uint64_t r = g_pictures(package);
    if (Read<std::uintptr_t>(package + kPackageAt) + kInBundle != g_extra.model) return r;
    Write<std::uint32_t>(Exe() + kSummonStep, step);
    if (step && step < 4) Log("summon: theirs came in while ours was loading (%u)", step);
    return r;
}

std::uintptr_t ActorAt(int i) { return Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize; }
bool Alive() { return g_extra.actor && (Read<std::uint32_t>(g_extra.actor + kStatus) & 3) == 1 && Read<std::uint32_t>(g_extra.actor + kId) == Extra::kExtraId; }

std::uint32_t HandleOf(std::uintptr_t p) { return p ? Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(p) : 0; }
std::uintptr_t Part(std::uintptr_t bundle, int i) {  // 0 = empty
    const std::int32_t at = Read<std::int32_t>(bundle + 4 * i);
    return Read<std::int32_t>(bundle + 4 * i + 4) > at ? bundle + at : 0;
}
void SetsOf(std::uintptr_t first, std::uintptr_t second, std::uintptr_t (&sets)[kSets]) {
    sets[0] = Part(first, 2), sets[1] = Part(first, 3), sets[2] = Part(second, 1), sets[3] = Part(second, 2);
}

// Ours, told to the other game.
void Say(const Pose& mine, std::uint32_t nowMs) {
    static std::uint32_t last = 0;
    static std::uint16_t lastMotion = 0;
    static float lastTime = 0;
    static std::uint8_t count = 0;
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = ActorAt(i);
        const std::uint32_t id = Read<std::uint32_t>(a + kId);
        if ((Read<std::uint32_t>(a + kStatus) & 3) != 1 || id >> 16 != kSummoned || (id & 0xFFFF) >= kCreatures) continue;
        const auto motion = static_cast<std::uint16_t>(Read<std::uint32_t>(a + kMotion));
        const float time = Read<float>(a + kMotionTime);
        if (motion != lastMotion || time < lastTime) ++count;  // looked at every frame, so that none is missed
        lastMotion = motion, lastTime = time;
        if (nowMs - last < kEveryMs) return;
        last = nowMs;
        SummonPacket s {kMagic, static_cast<std::uint8_t>(id), {}, {}};
        const std::uintptr_t first = Read<std::uintptr_t>(Exe() + kSummonFirst), second = Read<std::uintptr_t>(Exe() + kSummonBundle);
        if (std::uintptr_t sets[kSets]; first && second && Read<std::uint32_t>(Exe() + kSummonStep) >= 4) {
            SetsOf(first, second, sets);
            for (int k = 0; k < kInUse; ++k)
                for (int j = 0; j < kSets; ++j)
                    if (const std::uint32_t h = Read<std::uint32_t>(a + kMotionTables + k * kTables); h && h == HandleOf(sets[j])) s.sets[k] = static_cast<std::uint8_t>(j + 1);
        }
        s.p.magic = kPoseMagic, s.p.version = kVersion, s.p.field = mine.field, s.p.world = mine.world, s.p.room = mine.room;
        s.p.timeMs = nowMs, s.p.motion = motion < kMotionSlots ? motion : 0, s.p.motionCount = count;
        s.p.x = Read<float>(a + kPos), s.p.y = Read<float>(a + kPos + 4), s.p.z = Read<float>(a + kPos + 8), s.p.yaw = Read<float>(a + kYaw);
        return LinkSend(&s, sizeof(s));
    }
}

// A set of effects starts with 0x82 and, once made ready, has handles where it had offsets.
void ReadyEffects(std::uintptr_t at, std::uint32_t size, std::uintptr_t* effects) {
    if (Read<std::uint32_t>(at) != 0x82) return Log("summon: %s's effects aren't in a form we know", kFiles[g_loaded].name);
    if (Read<std::uint32_t>(at + 16) < size) Call<void(__fastcall*)(std::uintptr_t)>(kFixModelA)(at);
    *effects = at;
}

void __fastcall OnLoaded(std::uint32_t size, std::uint64_t, std::uintptr_t at) {
    if (at != g_waitingFor || !size) return;
    g_waitingFor = 0;
    g_size = size;
    if (g_step == Step::kEffects) return ReadyEffects(at, size, &g_extra.effects);
    const bool first = at == g_extra.first;
    const int parts = first ? 7 : 3;
    g_good = Read<std::int32_t>(at) == parts && Read<std::uint32_t>(at + 4) == kInBundle;
    for (int i = 1; g_good && i <= parts; ++i) g_good = Read<std::uint32_t>(at + 4 * i + 4) >= Read<std::uint32_t>(at + 4 * i);
    g_good = g_good && Read<std::uint32_t>(at + 4 * parts + 4) <= ((size + 0x7F) & ~0x7Fu);
    if (!g_good) return;
    const auto ready = [&](int i, bool motions) {
        const std::uintptr_t part = Part(at, i);
        return !part || MakeReady(part, Read<std::uint32_t>(at + 4 * i + 4) - Read<std::uint32_t>(at + 4 * i), motions);
    };
    if (first) {
        g_good = Part(at, 1) && ready(1, false) && ready(2, true) && ready(3, true);
        if (Part(at, 5)) ReadyEffects(Part(at, 5), size, &g_extra.calling);
    } else {
        g_good = ready(1, true) && ready(2, true);
        g_effectsAt = at + Read<std::uint32_t>(at + 12);
        if (Part(at, 3)) ReadyEffects(g_effectsAt, size, &g_extra.effects);
    }
}

void Load(const char* file, std::uintptr_t to, Step step, std::uint32_t nowMs) {
    if (step == Step::kModel) LimitDropCreature(), g_extra.effects = g_extra.calling = 0;
    g_size = 0, g_waitingFor = to, g_step = step, g_since = nowMs;
    Call<QueueLoadFn>(kQueueLoad)(file, to, OnLoaded, 0);
}

// One step of getting the creature's two files into this room.
void LoadStep(int which, std::uint32_t nowMs) {
    if (g_step == Step::kIdle || (g_step == Step::kLoaded && g_loaded != which)) {
        g_loaded = which;
        return Load(kFiles[which].first, g_extra.first, Step::kModel, nowMs);
    }
    if (g_step == Step::kLoaded) return;
    if (!g_size) {
        if (nowMs - g_since > kLoadMs) g_step = Step::kIdle, ++g_tries, Log("summon: %s's files didn't load", kFiles[which].name);
        return;
    }
    // The room closed, or they called another one, while it was on its way: from the start again.
    if (g_loaded != which || static_cast<std::int32_t>(g_roomSince - g_since) > 0) return void(g_step = Step::kIdle);
    if (!g_good) {
        g_step = Step::kIdle, g_tries = kTries;
        return Log("summon: %s's files aren't ones we know", kFiles[which].name);
    }
    if (g_step == Step::kModel) return Load(kFiles[which].second, g_extra.second, Step::kMotions, nowMs);
    if (g_step == Step::kMotions && kFiles[which].effects) return Load(kFiles[which].effects, g_effectsAt, Step::kEffects, nowMs);
    g_step = Step::kLoaded;
}

void Remove() {
    if (Alive()) Call<void(__fastcall*)(std::uintptr_t)>(kRemove)(g_extra.actor), Log("summon: %s is gone again", kFiles[g_loaded].name);
    g_extra.actor = 0;
}

// The set of clips it goes by. What it doesn't have, or not yet, stays as it was.
void UseSets() {
    if (!std::memcmp(g_using, g_wanted, sizeof(g_using))) return;
    std::memcpy(g_using, g_wanted, sizeof(g_using));
    for (int k = 0; k < kInUse; ++k) {
        const std::uintptr_t set = g_using[k] ? g_sets[g_using[k] - 1] : 0, to = g_extra.actor + kMotionTables + k * kTables;
        if (!set && !k) continue;
        const std::uint32_t tables[4] = {HandleOf(set), set ? HandleOf(set + kList) : 0, set ? HandleOf(set + Read<std::uint32_t>(set + 8)) : 0,
                                         set ? HandleOf(set + Read<std::uint32_t>(set + 12)) : 0};
        std::memcpy(reinterpret_cast<void*>(to), tables, sizeof(tables));
    }
    g_motion = 0xFFFF;
}

void Spawn(const Pose& p) {
    ++g_tries;
    SetsOf(g_extra.first, g_extra.second, g_sets);
    g_extra.motions = 0;
    for (const std::uintptr_t s : g_sets)
        if (!g_extra.motions) g_extra.motions = s;
    if (!g_extra.motions) return void(g_tries = kTries);
    g_extra.actor = SpawnShown(Extra::kExtraId, g_extra.record, g_extra.model, p);
    if (!g_extra.actor) return Log("summon: the game has no place for %s", kFiles[g_loaded].name);
    g_tries = 0;
    g_motion = 0xFFFF;
    std::memset(g_using, 0xFF, sizeof(g_using));
    Log("summon: %s, called by the other player, is seen", kFiles[g_loaded].name);
}

void Drive(const Pose& p) {
    MoveShown(g_extra.actor, p);
    UseSets();
    if (p.motion == g_motion && p.motionCount == g_motionCount) return;
    g_motion = p.motion, g_motionCount = p.motionCount;
    PlayShown(g_extra.actor, p.motion, kBlend);
}

}  // namespace

void SummonInit() {
    if (Hook(kSummonPictures, reinterpret_cast<void*>(&HookPictures), reinterpret_cast<void**>(&g_pictures))) return;
    Log("summon: OFF: whom the other player summons isn't seen");
    g_extra.record = 0;
}

bool SummonHeard(const void* data, int len) {
    SummonPacket s {};
    if (len != sizeof(s)) return false;
    std::memcpy(&s, data, sizeof(s));
    if (s.magic != kMagic) return false;
    if (s.which >= kCreatures || s.sets[0] > kSets || s.sets[1] > kSets || !Valid(s.p)) return true;
    const std::uint32_t now = GetTickCount();
    if (s.which != g_which || now - g_heardMs > kSilentMs) g_poses.Clear();
    g_which = s.which, g_heardMs = now;
    std::memcpy(g_wanted, s.sets, sizeof(g_wanted));
    g_poses.Push(s.p, now);
    return true;
}

void SummonFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_extra.record) return;
    Say(mine, nowMs);
    const std::uint32_t room = static_cast<std::uint32_t>(mine.world) << 8 | mine.room;
    if (room != g_room || !Read<std::uintptr_t>(Exe() + kSoraActor) || (g_extra.actor && !Alive())) {
        // The room closed: every actor and texture in it is gone, and what we loaded for it is of no use any more.
        g_room = room, g_roomSince = nowMs, g_extra.actor = g_extra.effects = g_extra.calling = 0, g_tries = 0;
        if (g_step == Step::kLoaded) g_step = Step::kIdle;
        return;
    }
    Pose p {};
    const bool theirs = g_which != kNone && GetTickCount() - g_heardMs < kSilentMs && g_poses.At(nowMs, &p) && p.world == mine.world && p.room == mine.room;
    if (!theirs || !mine.field) {
        Remove();
        if (g_step != Step::kIdle && g_step != Step::kLoaded) LoadStep(g_loaded, nowMs);
        if (!theirs) g_tries = 0;
        return;
    }
    if (nowMs - g_roomSince < kSettleMs || g_tries >= kTries) return;
    if (g_loaded != g_which) Remove();
    if (g_step != Step::kLoaded || g_loaded != g_which) return LoadStep(g_which, nowMs);  // already while it is being called
    if (!p.field) return Remove();
    if (!g_extra.actor) Spawn(p);
    if (g_extra.actor) Drive(p);
}

}  // namespace kh1coop
