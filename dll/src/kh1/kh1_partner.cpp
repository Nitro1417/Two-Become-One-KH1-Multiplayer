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
#include "kh1_fight.hpp"
#include "kh1_retarget.hpp"
#include "kh1_riku.hpp"
#include "kh1_twin.hpp"

namespace kh1coop {
namespace {

using namespace game;

// With a body, the game plays Sora (model and motions) and that body is what gets drawn, in his pose: so they have all of
// his moves. Riku's own files have one way to run and one attack combo, Kairi's only a way to stand and one to walk.
// Riku is the one with Soul Eater; xa_ex_1010 is the same with the wooden sword of the islands.
struct Files {
    const char *name, *body;
    const BodyMap *map, *mer, *scene;
};
constexpr Files kFiles[] = {{"Sora", nullptr, nullptr, nullptr, nullptr},
                            {"Riku", "xa_ex_1560.mdls", &kRikuMap, &kRikuMerMap, &kRikuSceneMap},
                            {"Kairi", "xa_ex_1020.mdls", &kKairiMap, &kKairiMerMap, &kKairiSceneMap}};
// Two worlds have a Sora of their own. The motions here are for when the room's own set can't be had (RoomMotions).
struct Look {
    const char *model, *motions;
};
Look LookHere() {
    const int world = Read<std::int32_t>(Exe() + kWorld);
    return world == kAtlantica ? Look {"xa_lm_0000.mdls", "xa_lm_0000.mset"} : world == kHalloweenTown ? Look {"xa_nm_0000.mdls", "xa_nm_0000.mset"} : Look {"xa_ex_0010.mdls", "xa_ex_0010.mset"};
}
int JointsOf(std::uintptr_t model) { return Read<std::int16_t>(model); }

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

std::uintptr_t g_set = 0;  // the motions in use: the room's, or g_motions
std::uintptr_t g_record = 0, g_model = 0, g_motions = 0, g_body = 0, g_skeleton = 0;
Retarget g_retarget;

std::uint32_t g_ownRoom = ~0u;
// The same for our own player: the game goes on playing Sora, and Riku or Kairi is what they see.
struct Own {
    std::uintptr_t file = 0, skeleton = 0, held = 0;  // held: Sora's joints with nothing of him to see but the Keyblade
    Retarget retarget;
    std::uintptr_t sceneSkeleton = 0;  // the same for the Sora of the Dive's scenes
    Retarget scene;
    bool sceneTried = false;
    bool asked = false, came = false, refused = false;
    std::uint32_t askedAt = 0;
    std::uintptr_t sora = 0;  // the one it was loaded for
    const Files* files = nullptr;
} g_own;
TwinPlace g_twinPlace;
riku::Figure g_rikuOurs, g_rikuTheirs;

// How what hangs on Sora's hand was last carried over to Riku's, for the trail of his swings: the game works that out from Sora.
struct Trail {
    std::uintptr_t slot = 0;
    std::uint32_t born = 0;
    bool on = false;
} g_trail;  // of their swing
struct Swing {
    std::uintptr_t actor = 0;
    Matrix grip {};
    float away[3] {};  // from Sora's hand to his
    DWORD at = 0;
} g_swings[2];
using WhereFn = void(__fastcall*)(std::uintptr_t, std::uint32_t, float, float*);
WhereFn g_where = nullptr;
bool g_twin = false;  // in this scene Riku or Kairi stands beside Sora
bool g_holds = false, g_theyHold = false;  // the Keyblade is out: our player's, theirs
std::uintptr_t g_heldSkeleton = 0;
// Joints of his: what he holds and its chain hang from those.
struct HeldJoints {
    int hand, first, last;
};
constexpr HeldJoints kSoraHeld = {100, 280, 292}, kMerHeld = {146, 174, 186}, kSceneHeld = {SceneOf(100), SceneOf(280), SceneOf(292)};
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

std::uintptr_t __fastcall HookFindRecord(std::uint32_t id) { return id == kOurId ? g_record : id == Extra::kExtraId && g_extra.record ? g_extra.record : g_findRecord(id); }

std::uintptr_t __fastcall HookMotionsOf(std::uintptr_t model) {
    return model == g_model ? g_set : model && model == g_extra.model ? g_extra.motions : g_motionsOf(model);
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

bool ByTheGame(std::uintptr_t actor) { return (actor && (actor == g_actor || actor == g_extra.actor) && !g_ours) || CastBusy(actor); }

void* __fastcall HookPlayMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) && !GrabMoves(actor, motion) ? LeftOut(actor, motion, _ReturnAddress()) : g_playMotion(actor, motion, blend);
}
void* __fastcall HookSetMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) ? LeftOut(actor, motion, _ReturnAddress()) : g_setMotion(actor, motion, blend);
}
void* __fastcall HookNextMotion(std::uintptr_t actor, std::uint32_t motion, float blend) {
    return ByTheGame(actor) && !GrabMoves(actor, motion) ? LeftOut(actor, motion, _ReturnAddress()) : g_nextMotion(actor, motion, blend);
}

// Our Sora stands, walks and runs as they do: the game would go by its own fights and by what our Sora holds (nothing).
std::uint64_t __fastcall HookVariant(std::uintptr_t tables, std::uint64_t slot, int plainHands, int battle) {
    if (g_actor && tables == g_actor + kMotionTables) plainHands = (g_stance & kPlainHands) != 0, battle = (g_stance & kBattle) != 0;
    return g_variant(tables, slot, plainHands, battle);
}

// The game draws our Sora: it gets the body's skeleton instead, in the same pose. Ours only, so nothing else changes.
DrawFn g_draw = nullptr;
std::uintptr_t FromHandle(std::uint32_t handle) { return Call<FromHandleFn>(kFromHandle)(handle); }

// What our Sora holds: the pieces of a drawing that say so.
struct Held {
    std::uintptr_t mesh = 0;
    std::uint32_t light = 0, colour = 0;
};
Held OurHeld(std::uintptr_t how) {
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const std::uintptr_t held = sora ? FromHandle(Read<std::uint32_t>(sora + kHeld)) : 0;
    if (!held) return {};
    return {FromHandle(Read<std::uint32_t>(held + 4)), Read<std::uint32_t>(how + kDrawHeld - 0x0C), Read<std::uint32_t>(held + 0x0C)};
}
void Hold(std::uintptr_t how, const Held& h) {
    Write<std::uintptr_t>(how + kDrawHeld, h.mesh);
    Write<std::uint32_t>(how + kDrawHeld + 8, h.light);
    Write<std::uint32_t>(how + kDrawHeld + 12, h.colour);
}

// Which Keyblade the other player's character shows; 0 while it is on its way.
std::uint8_t TheirBlade() {
    const Pose* p = LinkNewest();
    return p && (p->blade == BladeOurs() || BladeTheirs()) ? p->blade : 0;
}
// Theirs for ours in a drawing of our Sora.
void HoldTheirs(std::uintptr_t how, Held held) {
    if (const std::uintptr_t mesh = BladeTheirs()) {
        if (!held.mesh) held.light = Read<std::uint32_t>(how + kDrawHeld - 0x0C), held.colour = 0xFF808080;
        held.mesh = mesh;
    }
    Hold(how, held);
}
Held HeldIn(std::uintptr_t how) {
    return {Read<std::uintptr_t>(how + kDrawHeld), Read<std::uint32_t>(how + kDrawHeld + 8), Read<std::uint32_t>(how + kDrawHeld + 12)};
}

// Riku or Kairi instead of the Sora the game is drawing. Riku's own sword is part of him: it stands for the Kingdom Key and is there
// while that is in Sora's hand (`out`). Any other weapon (`blade`) takes its place, the sword then is shrunk to nothing. Kairi
// always gets hers, by drawing Sora once more with everything but his Keyblade shrunk to nothing. In Atlantica they both get his tail
// that way: their own legs are shrunk to nothing there.
void* DrawBody(std::uintptr_t sora, std::uintptr_t view, std::uintptr_t how, std::uintptr_t actor, Retarget* retarget,
               std::uintptr_t skeleton, std::uintptr_t heldSkeleton, std::uint8_t blade, bool out, const TwinPlace* aside = nullptr, riku::Figure* figure = nullptr) {
    const auto* now = reinterpret_cast<const Matrix*>(FromHandle(Read<std::uint32_t>(sora + kSkelMatrices)));
    if (!now) return g_draw(sora, view, how, actor);
    static Matrix moved[kSceneJoints];
    if (aside) {
        if (retarget->SoraCount() > kSceneJoints) return nullptr;
        for (int i = 0; i < retarget->SoraCount(); ++i) moved[i] = now[i], moved[i].m[3][0] += aside->dx, moved[i].m[3][2] += aside->dz;
        now = moved;
    }
    auto* body = reinterpret_cast<Matrix*>(skeleton + kSkeletonSize);
    retarget->Apply(now, actor ? Read<float>(actor + kPos + 4) : retarget->Ground(now), body);
    const bool riku = retarget->Count() == kRikuMap.bodyJoints, sword = riku && RikusSword(out, blade);
    const int handJoint = riku ? kRikuHand : kKairiHand;
    const bool own = riku && figure && actor && !retarget->Tail() && !aside && retarget->SoraCount() == kRikuMap.soraJoints && RikuPose(figure, actor, sora, body);
    if (riku && figure) {
        const HeldJoints& at = retarget->SoraCount() == kSceneJoints ? kSceneHeld : kSoraHeld;
        Swing& s = g_swings[figure == &g_rikuTheirs];
        s.actor = own ? actor : 0, s.at = GetTickCount();
        if (own) s.grip = Retarget::Onto(now[at.hand], retarget->HandAs(body, handJoint, at.hand));
        for (int k = 0; own && k < 3; ++k) s.away[k] = body[handJoint].m[3][k] - now[at.hand].m[3][k];
    }
    for (int i = kRikuSword[0]; riku && !sword && i <= kRikuSword[1]; ++i) {
        Matrix none {};
        std::memcpy(none.m[3], body[handJoint].m[3], sizeof(none.m[3]));
        body[i] = none;
    }
    const std::uintptr_t weapon = Read<std::uintptr_t>(how + kDrawHeld);
    Write<std::uintptr_t>(how + kDrawHeld, 0);
    void* drawn = g_draw(skeleton, view, how, actor);
    const bool holds = weapon && !sword, tail = retarget->Tail();
    if (holds) Write<std::uintptr_t>(how + kDrawHeld, weapon);
    if (!holds && !tail) return Write<std::uintptr_t>(how + kDrawHeld, weapon), drawn;
    std::memcpy(reinterpret_cast<void*>(heldSkeleton), reinterpret_cast<const void*>(sora), kSkeletonSize);
    Write<std::uint32_t>(heldSkeleton + kSkelMatrices, Call<HandleOfFn>(kHandleOf)(heldSkeleton + kSkeletonSize));
    auto* held = reinterpret_cast<Matrix*>(heldSkeleton + kSkeletonSize);
    const HeldJoints& in = tail ? kMerHeld : retarget->SoraCount() == kSceneJoints ? kSceneHeld : kSoraHeld;
    const float *hand = holds ? body[handJoint].m[3] : nullptr, *hips = now[retarget->SoraHips()].m[3];
    const Matrix grip = holds && own ? Retarget::Onto(now[in.hand], retarget->HandAs(body, handJoint, in.hand)) : Matrix {};
    for (int i = 0; i < retarget->SoraCount(); ++i) {
        const bool keyblade = holds && i >= in.first && i <= in.last;
        if (tail && i < kFirstUpper) {
            held[i] = now[i];
            continue;
        }
        held[i] = keyblade ? now[i] : Matrix {};
        if (keyblade && own) {
            Matrix from = now[i];
            for (int k = 0; k < 3; ++k) from.m[3][k] -= now[in.hand].m[3][k];
            held[i] = Mul(from, grip);
            for (int k = 0; k < 3; ++k) held[i].m[3][k] += hand[k];
            continue;
        }
        for (int k = 0; k < 3; ++k) held[i].m[3][k] = keyblade ? hand[k] + now[i].m[3][k] - now[in.hand].m[3][k] : tail ? hips[k] : hand[k];
        held[i].m[3][3] = 1;
    }
    drawn = g_draw(heldSkeleton, view, how, actor);
    Write<std::uintptr_t>(how + kDrawHeld, weapon);
    return drawn;
}

// The other player's Sora beside ours in a scene, in the same pose and with what he holds.
void DrawSoraAside(std::uintptr_t sora, std::uintptr_t view, std::uintptr_t how, std::uintptr_t actor, const TwinPlace& aside) {
    const auto* now = reinterpret_cast<const Matrix*>(FromHandle(Read<std::uint32_t>(sora + kSkelMatrices)));
    const std::uintptr_t model = Read<std::uintptr_t>(sora) ? Read<std::uintptr_t>(Read<std::uintptr_t>(sora)) : 0;
    const int joints = model ? JointsOf(model) : 0;
    if (!now || joints <= 0 || joints > kSceneJoints) return;
    std::memcpy(reinterpret_cast<void*>(g_heldSkeleton), reinterpret_cast<const void*>(sora), kSkeletonSize);
    Write<std::uint32_t>(g_heldSkeleton + kSkelMatrices, Call<HandleOfFn>(kHandleOf)(g_heldSkeleton + kSkeletonSize));
    auto* to = reinterpret_cast<Matrix*>(g_heldSkeleton + kSkeletonSize);
    for (int i = 0; i < joints; ++i) to[i] = now[i], to[i].m[3][0] += aside.dx, to[i].m[3][2] += aside.dz;
    const Held ours = HeldIn(how);
    if (ours.mesh) HoldTheirs(how, ours);
    g_draw(g_heldSkeleton, view, how, actor);
    Hold(how, ours);
}

// Only the trail's own questions get another answer: what a swing hits stays as the game has it.
void __fastcall HookWhere(std::uintptr_t actor, std::uint32_t joint, float along, float* out) {
    const std::uintptr_t from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    g_where(actor, joint, along, out);
    if (from < kTrailAsks[0] || from > kTrailAsks[3] || !actor) return;
    for (const Swing& s : g_swings) {
        if (s.actor != actor || GetTickCount() - s.at > 100 || std::find(std::begin(kTrailAsks), std::end(kTrailAsks), from) == std::end(kTrailAsks)) continue;
        const std::uintptr_t sora = FromHandle(Read<std::uint32_t>(actor + kSkeleton));
        const auto* now = sora ? reinterpret_cast<const Matrix*>(FromHandle(Read<std::uint32_t>(sora + kSkelMatrices))) : nullptr;
        if (!now) return;
        const float* hand = now[kSoraHeld.hand].m[3];
        const float p[3] = {out[0] - hand[0], out[1] - hand[1], out[2] - hand[2]};
        for (int k = 0; k < 3; ++k) out[k] = hand[k] + s.away[k] + p[0] * s.grip.m[0][k] + p[1] * s.grip.m[1][k] + p[2] * s.grip.m[2][k];
        return;
    }
}

std::uintptr_t ModelOf(std::uintptr_t skeleton) {
    const std::uintptr_t parts = Read<std::uintptr_t>(skeleton);
    return parts ? Read<std::uintptr_t>(parts) : 0;
}

bool SceneSora(std::uintptr_t skeleton);  // the Dive's close-ups have a Sora of their own; ours is ready for him

void* __fastcall HookDraw(std::uintptr_t skeleton, std::uintptr_t view, std::uintptr_t how, std::uintptr_t actor) {
    if (!actor && MenuFigure(skeleton)) {
        const bool body = kFiles[static_cast<int>(g_loaded == Character::kCount ? Character::kSora : g_loaded)].map != nullptr;
        const Pose* p = LinkNewest();
        if (p && !kFiles[p->character].map) return g_draw(skeleton, view, how, actor);
        if (!body || !g_retarget.Ready()) return nullptr;  // still on its way
        const Held menus = HeldIn(how);
        if (menus.mesh) HoldTheirs(how, menus);
        void* out = DrawBody(skeleton, view, how, 0, &g_retarget, g_skeleton, g_heldSkeleton, TheirBlade(), menus.mesh != 0);
        return Hold(how, menus), out;
    }
    // The main menu's Sora belongs to nobody of the room, but has the room's Sora's model.
    if (!actor && g_own.came && g_own.retarget.Ready() && Read<std::uint32_t>(Exe() + kMenuOpen)) {
        const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor), his = sora ? FromHandle(Read<std::uint32_t>(sora + kSkeleton)) : 0;
        if (his && skeleton != his && ModelOf(skeleton) && ModelOf(skeleton) == ModelOf(his))
            return DrawBody(skeleton, view, how, 0, &g_own.retarget, g_own.skeleton, g_own.held, BladeOurs(), Read<std::uintptr_t>(how + kDrawHeld) != 0);
    }
    if (!actor || skeleton != FromHandle(Read<std::uint32_t>(actor + kSkeleton))) return g_draw(skeleton, view, how, actor);
    if (actor == g_actor) {
        if (g_theyHold) HoldTheirs(how, OurHeld(how));  // ours has no weapon of its own
        void* out = g_retarget.Ready() ? DrawBody(skeleton, view, how, actor, &g_retarget, g_skeleton, g_heldSkeleton, TheirBlade(), g_theyHold, nullptr, &g_rikuTheirs) : g_draw(skeleton, view, how, actor);
        if (const auto* now = reinterpret_cast<const Matrix*>(FromHandle(Read<std::uint32_t>(skeleton + kSkelMatrices))))
            TagSeen(actor, now, ModelOf(skeleton) ? JointsOf(ModelOf(skeleton)) : 0);
        return out;
    } else if (actor == Read<std::uintptr_t>(Exe() + kSoraActor)) {
        g_holds = Read<std::uintptr_t>(how + kDrawHeld) != 0;
        // Story scenes keep Sora: they are about him, and only he moves his face. (kInCutscene is also set at a chest.) Not in the
        // Dive to the Heart: the lessons are long scenes too, and each player is taught with their own character. Sora then stands beside.
        if (g_own.came && actor == g_own.sora && g_own.retarget.Ready() && (!InScene() || Read<std::uint32_t>(Exe() + kWorld) == kDive)) {
            void* out = DrawBody(skeleton, view, how, actor, &g_own.retarget, g_own.skeleton, g_own.held, BladeOurs(), g_holds, nullptr, &g_rikuOurs);
            if (g_twin) DrawSoraAside(skeleton, view, how, actor, g_twinPlace);
            return out;
        }
        if (g_twin) {
            void* out = g_draw(skeleton, view, how, actor);
            if (g_own.retarget.Ready()) return DrawBody(skeleton, view, how, actor, &g_own.retarget, g_own.skeleton, g_own.held, BladeOurs(), g_holds, &g_twinPlace), out;
            const Held ours = HeldIn(how);
            if (ours.mesh) HoldTheirs(how, ours);
            DrawBody(skeleton, view, how, actor, &g_retarget, g_skeleton, g_heldSkeleton, TheirBlade(), ours.mesh != 0, &g_twinPlace);
            return Hold(how, ours), out;
        }
    } else if (g_own.came && Read<std::uint32_t>(Exe() + kWorld) == kDive && SceneSora(skeleton)) {
        return DrawBody(skeleton, view, how, actor, &g_own.scene, g_own.sceneSkeleton, g_own.held, BladeOurs(), Read<std::uintptr_t>(how + kDrawHeld) != 0);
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
    g_good = size <= (destination == g_motions ? kPart / 2 : kPart) && MakeReady(destination, size, destination == g_motions);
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
bool MakeBody(const BodyMap& map, std::uintptr_t soraModel, std::uintptr_t file, std::uintptr_t skeleton, Retarget* retarget) {
    const std::uintptr_t body = file + Int(file + 4);
    auto part = [](std::uintptr_t obj, int field) { return FromHandle(Read<std::uint32_t>(obj + field)); };
    const std::uintptr_t model = part(body, kObjModel);
    if (!soraModel || !model) return false;
    auto joints = [](std::uintptr_t m) { return reinterpret_cast<const FileJoint*>(FromHandle(Read<std::uint32_t>(m + kModelJoints))); };
    if (!retarget->Set(map, joints(soraModel), Read<std::int16_t>(soraModel), joints(model), Read<std::int16_t>(model)))
        return false;
    if (map.bodyJoints == kRikuMap.bodyJoints) RikuBody(joints(model), Read<std::int16_t>(model));
    std::memset(reinterpret_cast<void*>(skeleton), 0, kSkeletonSize + sizeof(Matrix) * map.bodyJoints);
    Write<std::uintptr_t>(skeleton, skeleton + kSkelParts);
    const std::uintptr_t parts[5] = {model, part(body, kObjShadow), part(body, kObjExtra), part(body, kObjTextures), body};
    std::memcpy(reinterpret_cast<void*>(skeleton + kSkelParts), parts, sizeof(parts));
    Write<std::uint32_t>(skeleton + kSkelMatrices, Call<HandleOfFn>(kHandleOf)(skeleton + kSkeletonSize));
    return true;
}

void __fastcall OnOwnLoaded(std::uint32_t size, std::uint64_t, std::uintptr_t at) {
    if (at != g_own.file || !g_own.asked || g_own.came || !size) return;
    if (size > kPart / 2 || !LooksRight(at, size)) {
        g_own.refused = true;
        return Log("partner: %s isn't a file we know: you see Sora", g_own.files->body);
    }
    FixModel(at);
    g_own.came = true;
}

bool SceneSora(std::uintptr_t skeleton) {
    const std::uintptr_t model = ModelOf(skeleton);
    if (!model || JointsOf(model) != kSceneJoints || !g_own.files) return false;
    if (!g_own.scene.Ready() && !g_own.sceneTried) {
        g_own.sceneTried = true;
        const bool made = MakeBody(*g_own.files->scene, model, g_own.file, g_own.sceneSkeleton, &g_own.scene);
        Log(made ? "partner: you are %s in this scene" : "partner: you are not %s in this scene", g_own.files->name);
    }
    return g_own.scene.Ready();
}

// Loaded anew in each room, like the other player's, but at once: it should be there when the picture comes up.
void OwnFrame(Character who, std::uint32_t nowMs) {
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (sora != g_own.sora || g_room != g_ownRoom) {
        g_own.sora = sora, g_ownRoom = g_room;
        g_own.asked = g_own.came = g_own.sceneTried = false;
        g_own.retarget = {}, g_own.scene = {};
    }
    const Files& files = kFiles[static_cast<int>(who)];
    if (!sora || !files.map || g_own.refused) return;
    if (!g_own.asked || (!g_own.came && nowMs - g_own.askedAt > kLoadMs)) {
        g_own.asked = true, g_own.askedAt = nowMs, g_own.files = &files;
        Call<QueueLoadFn>(kQueueLoad)(files.body, g_own.file, OnOwnLoaded, 0);
        return;
    }
    if (!g_own.came || g_own.retarget.Ready() ) return;
    const std::uintptr_t skeleton = FromHandle(Read<std::uint32_t>(sora + kSkeleton));
    const std::uintptr_t parts = skeleton ? Read<std::uintptr_t>(skeleton) : 0;
    if (!parts) return;
    static std::uint32_t told = ~0u;
    const std::uintptr_t model = Read<std::uintptr_t>(parts);
    const bool made = model && MakeBody(JointsOf(model) == kMerJoints ? *files.mer : *files.map, model, g_own.file, g_own.skeleton, &g_own.retarget);
    if (told != g_room) Log(made ? "partner: you are %s, %u ms after the room" : "partner: Sora has another body here: you are not %s (%u ms)", files.name, nowMs - g_own.askedAt);
    told = g_room;
}

void MakeRecord(std::uint32_t id, std::uintptr_t record, std::uintptr_t model, const Pose& p) {
    auto* r = reinterpret_cast<std::uint8_t*>(record);
    std::memset(r, 0, kRecordSize);
    Write<std::uint32_t>(record, id);
    Write<std::uint32_t>(record + kRecFlags, 0x1C28 | 3);
    Write<std::uint32_t>(record + kRecModel, Call<HandleOfFn>(kHandleOf)(model));
    const float place[4] = {p.x, p.y, p.z, p.yaw}, one[3] = {1, 1, 1};
    std::memcpy(r + kRecPos, place, sizeof(place));
    std::memcpy(r + 0x2C, one, sizeof(one));
    Write<float>(record + 0x44, 100.0f);
    Write<std::uint16_t>(record + kRecChar, 200);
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
    TrailEnd();
    if (Alive()) {
        Call<FixFn>(kRemove)(g_actor);
        Log("partner: taken away (%s)", why);
    }
    g_actor = 0;
}

// What their gauge looks at while their character is away for a moment (win poses between two rounds, a talk): Donald's and
// Goofy's stay then, as they are characters all the time. Only its numbers, face and status are read.
alignas(16) std::uint8_t g_image[kActorSize];
bool g_haveImage = false;

// The room closed: every actor and texture in it is gone, and what we loaded for it is of no use any more.
void RoomClosed(std::uint32_t nowMs) {
    if (g_actor) Log("partner: gone with the room");
    g_trail = {};
    g_actor = 0;
    g_haveImage = false;
    g_tries = 0;
    g_roomSince = nowMs;
    if (g_step == Step::kLoaded) g_step = Step::kIdle;
}

void Spawn(const Pose& p) {
    if (RoomCloses()) return;
    ++g_tries;
    // Without its package the game would write through a null pointer while building Sora (exe+0x27F6E9).
    if (!Call<PackageOfFn>(kPackageOf)(g_model, 0)) {
        g_step = Step::kIdle;
        return Log("partner: the game forgot the model's package (try %d)", g_tries);
    }
    g_stance = p.flags & (kBattle | kPlainHands);
    const std::uintptr_t actor = SpawnShown(kOurId, g_record, g_model, p), first = Exe() + kActors;
    if (!actor) return Log("partner: the game refused the character, or the room is full (try %d)", g_tries);
    g_actor = actor;
    g_tries = 0;  // only refusals count: every scene and every summon takes the character away and brings it back
    g_motion = 0xFFFF;
    Log("partner: %s stands in world %u room %u (actor %d)", kFiles[p.character].name, p.world, p.room,
        static_cast<int>((actor - first) / kActorSize));
}

// The story's own Riku or Kairi is in the picture: two of them would be one too many.
bool InStory(Character who, std::uintptr_t actor) {
    const std::uint32_t record = Read<std::uint32_t>(actor + kCharacter);
    const std::uint32_t text = record ? Read<std::uint32_t>(FromHandle(record) + kRecModelName) : 0;
    const char* name = text ? reinterpret_cast<const char*>(FromHandle(text)) : nullptr;
    if (!name || std::strncmp(name, "xa_ex_1", 7)) return false;
    const char* number = name + 7;
    return who == Character::kKairi ? !std::strncmp(number, "02", 2) : !std::strncmp(number, "01", 2) || !std::strncmp(number, "56", 2) || !std::strncmp(number, "58", 2);
}

// Riku or Kairi beside Sora in a story scene, on both screens: Sora's own pose, drawn a second time with their body.
void TwinFrame(const Pose* partner, const Pose& mine) {
    static const bool wanted = [] {
        char v[8] = {};
        return !(Setting("CUTSCENE_TWIN", v, sizeof(v)) && v[0] == '0');
    }();
    const bool own = kFiles[mine.character].map != nullptr;
    const auto who = static_cast<Character>(own ? mine.character : partner ? partner->character : 0);
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const bool ready = own ? g_own.came && g_own.sora == sora && g_own.retarget.Ready() : g_step == Step::kLoaded && g_loaded == who && g_retarget.Ready();
    const bool was = g_twin;
    g_twin = false;
    // The Dive's first lesson is still a scene while they fight in it: there both walk around themselves.
    const bool free = mine.field && partner && partner->field;
    if (!wanted || !sora || free || !kFiles[static_cast<int>(who)].map || !SceneTogether()) return g_twinPlace.Reset();
    if (!ready) return;
    float others[kActorCount][2];
    int n = 0;
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + i * kActorSize;
        if (a == sora || (Read<std::uint32_t>(a + kStatus) & 3) != 1 || !Read<std::uint32_t>(a + kSkeleton) || Read<float>(a + kAlpha) < 0.05f) continue;
        // The story's own one, unless he is somewhere else on the beach (Kairi's talks, 5700 from Riku), or only parked at 0, 0.
        if (InStory(who, a)) {
            const float x = Read<float>(a + kPos), z = Read<float>(a + kPos + 8);
            if ((x || z) && std::hypot(x - Read<float>(sora + kPos), z - Read<float>(sora + kPos + 8)) < 1500) return g_twinPlace.Reset();
            continue;
        }
        others[n][0] = Read<float>(a + kPos), others[n++][1] = Read<float>(a + kPos + 8);
    }
    g_twinPlace.Frame(Read<float>(sora + kPos), Read<float>(sora + kPos + 8), Read<float>(sora + kYaw), others, n);
    g_twin = true;
    if (!was) Log("partner: %s stands beside Sora in this scene", kFiles[static_cast<int>(who)].name);
}

void Drive(const Pose& p) {
    MoveShown(g_actor, p);
    // Hovering, or he hangs one step of falling (20) below them.
    if (const bool hovers = p.holds & 4; hovers != (Read<std::uint32_t>(g_actor + kMoveState) == kInFlight)) Write<std::uint32_t>(g_actor + kMoveState, hovers ? kInFlight : 2u);
    const std::uint16_t want = p.motion == kFloats && !CanFloat(g_actor, false) ? kLies : p.motion;
    const std::uint8_t stance = p.flags & (kBattle | kPlainHands);
    const bool other = stance != g_stance;
    g_stance = stance;
    switch (GrabFrame(g_actor, p, g_motion)) {
        case Grab::kPlays:
            if (p.lender) g_motion = want, g_motionCount = p.motionCount;
            return;
        case Grab::kAgain: g_motion = 0xFFFF; break;
        case Grab::kNo: break;
    }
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
    PlayShown(g_actor, want, kBlend);
}

// The motions our own Sora has in this room: he has others in some worlds (flying in Neverland, 0x75 and on), and the other game
// tells us numbers of the same set. It goes with the room, as the copy does.
std::uintptr_t RoomMotions() {
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const std::uintptr_t record = sora ? g_findRecord(Read<std::uint32_t>(sora + kId)) : 0;
    const std::uintptr_t model = record ? FromHandle(Read<std::uint32_t>(record + kRecModel)) : 0;
    const std::uintptr_t set = model ? g_motionsOf(model) : 0;
    return set && Int(set) == 3 && Int(set + 4) == 0x80 ? set : 0;
}

// One step of getting `who`'s files into this room.
void LoadStep(Character who, std::uint32_t nowMs) {
    const Files& files = kFiles[static_cast<int>(who)];
    const Look look = LookHere();
    switch (g_step) {
        case Step::kLoaded:
            if (g_loaded == who) return;
            [[fallthrough]];
        case Step::kIdle:
            g_loaded = who;
            g_retarget = {};
            if (files.body) return Load(files.body, g_body, Step::kBody, nowMs);
            return Load(look.model, g_model, Step::kModel, nowMs);
        case Step::kBody:
        case Step::kModel:
        case Step::kMotions: {
            const bool model = g_step == Step::kModel;
            const char* file = g_step == Step::kBody ? files.body : model ? look.model : look.motions;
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
            if (g_step == Step::kBody) return Load(look.model, g_model, Step::kModel, nowMs);
            if (model && !(g_set = RoomMotions())) return Load(look.motions, g_motions, Step::kMotions, nowMs);
            if (!model) g_set = g_motions;
            g_step = Step::kLoaded;
            const std::uintptr_t sora = FromHandle(Read<std::uint32_t>(g_model + Int(g_model + 4) + kObjModel));
            if (files.map && !(sora && MakeBody(JointsOf(sora) == kMerJoints ? *files.mer : *files.map, sora, g_body, g_skeleton, &g_retarget))) Log("partner: %s's joints aren't the ones we know: shown as Sora", files.name);
            Log("partner: %s is loaded%s", files.name, g_set == g_motions ? ", with motions of our own" : "");
        }
    }
}

}  // namespace

bool Holds() { return g_holds; }

Body OwnBody() {
    return g_own.retarget.Ready() && g_own.files ? Body {static_cast<Character>(g_own.files - kFiles), g_own.file} : Body {Character::kSora, 0};
}
Body PartnerBody() { return g_retarget.Ready() ? Body {g_loaded, g_body} : Body {Character::kSora, 0}; }

bool MakeReady(std::uintptr_t file, std::uint32_t size, bool motions) {
    if (!LooksRight(file, size)) return false;
    motions ? FixMotions(file) : FixModel(file);
    return true;
}

std::uintptr_t SpawnShown(std::uint32_t id, std::uintptr_t record, std::uintptr_t model, const Pose& p) {
    // Without its package the game would write through a null pointer while building it (exe+0x27F6E9).
    if (!RoomForOne() || !Call<PackageOfFn>(kPackageOf)(model, 0)) return 0;
    MakeRecord(id, record, model, p);
    const std::uintptr_t actor = Call<SpawnFn>(kSpawn)(id), first = Exe() + kActors;
    return actor >= first && actor < first + static_cast<std::uintptr_t>(kActorCount) * kActorSize ? actor : 0;
}

void MoveShown(std::uintptr_t actor, const Pose& p) {
    const float at[4] = {p.x, p.y, p.z, 1}, facing[4] = {std::sin(p.yaw), 0, std::cos(p.yaw), 0};
    auto put = [&](int field, const float (&v)[4]) { std::memcpy(reinterpret_cast<void*>(actor + field), v, sizeof(v)); };
    put(kPos, at);
    put(kForward, facing);
    put(kFacing, facing);
    Write(actor + kYaw, p.yaw);
    Write(actor + kYawWanted, p.yaw);
    std::memset(reinterpret_cast<void*>(actor + kVelocity), 0, 6 * sizeof(float));  // no falling between two frames
}

void PlayShown(std::uintptr_t actor, std::uint16_t motion, float blend) {
    g_ours = true;
    Call<PlayMotionFn>(kPlayMotion)(actor, motion, blend);
    g_ours = false;
}

std::uintptr_t PartnerActor() { return Alive() ? g_actor : 0; }

// Another room was asked for, or this one anew (Hercules alone with Sora): its files go, and whoever is spawned now reads them.
bool RoomCloses() { return Read<std::uint32_t>(Exe() + kScriptState) & kScriptsStop || Read<std::uint32_t>(Exe() + kLoading); }

bool IsPartner(std::uintptr_t actor) { return actor && (actor == PartnerActor() || actor == reinterpret_cast<std::uintptr_t>(g_image)); }

std::uintptr_t PartnerImage(const Pose& mine) {
    const Pose* p = LinkPeerAgeMs() < 2000 ? LinkNewest() : nullptr;
    if (!p) return g_haveImage = false, 0;
    if (static_cast<Character>(p->character) != g_loaded || !(p->flags & kInRoom) || p->world != mine.world || p->room != mine.room) {
        // In another room: our own Sora's likeness, with their numbers and their face.
        g_haveImage = false;
        const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor), n = PartnerSpace() + 0x8000;
        const std::uint32_t face = p->flags & (kInRoom | kLoadingNow) && p->character < 3 ? FaceAway(static_cast<Character>(p->character)) : 0;
        if (!sora || !face || !g_record || (Read<std::uint32_t>(sora + kStatus) & 3) != 1) return 0;
        static int hp = 0, maxHp = 0, mp = 0, maxMp = 0;  // a load says none
        if (p->maxHp) hp = p->hp, maxHp = p->maxHp, mp = p->mp, maxMp = p->maxMp;
        if (!maxHp) return 0;
        std::memcpy(g_image, reinterpret_cast<const void*>(sora), sizeof(g_image));
        std::memcpy(reinterpret_cast<void*>(n), reinterpret_cast<const void*>(Exe() + kSoraNumbers), kNumbersSize);
        Write<std::uint64_t>(n + kNumSaved, 0);
        Write<std::int32_t>(n + kNumHp, hp), Write<std::int32_t>(n + kNumMaxHp, maxHp);
        Write<std::int32_t>(n + kNumMp, mp), Write<std::int32_t>(n + kNumMaxMp, maxMp);
        const auto image = reinterpret_cast<std::uintptr_t>(g_image);
        Write<std::uint32_t>(image + kNumbers, Call<HandleOfFn>(kHandleOf)(n));
        Write<std::uint32_t>(image + kFace, face);
        return image;
    }
    if (Alive()) {
        if (Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(Read<std::uint32_t>(g_actor + kNumbers)) != PartnerSpace() + 0x8000) return 0;  // not theirs yet
        std::memcpy(g_image, reinterpret_cast<const void*>(g_actor), sizeof(g_image));
        g_haveImage = true;
    } else if (g_haveImage) {
        const std::uintptr_t n = PartnerSpace() + 0x8000;
        Write<std::int32_t>(n + kNumHp, p->hp), Write<std::int32_t>(n + kNumMaxHp, p->maxHp);
        Write<std::int32_t>(n + kNumMp, p->mp), Write<std::int32_t>(n + kNumMaxMp, p->maxMp);
    }
    return g_haveImage ? reinterpret_cast<std::uintptr_t>(g_image) : 0;
}

void TrailEnd() {
    if (g_trail.slot && (Read<std::uint32_t>(g_trail.slot + kEffectState) & 3) && Read<std::uint32_t>(g_trail.slot + kEffectBorn) == g_trail.born)
        Call<void(__fastcall*)(std::uintptr_t)>(kEffectGone)(g_trail.slot);
    g_trail.slot = 0;
}

// What a swing leaves in the air. The game makes it for the party only (exe+0x2C1F20, by the record theirs must not have); the motion
// says when, the same in both games.
void TrailFrame() {
    const bool swings = g_theyHold && (Read<std::uint32_t>(g_actor + kMotionSays) & kSaysTrail) && Read<std::uint32_t>(g_actor + kStatus) & 1;
    if (swings == g_trail.on) return;
    g_trail.on = swings;
    if (!swings) {
        const bool lives = g_trail.slot && (Read<std::uint32_t>(g_trail.slot + kEffectState) & 3) && Read<std::uint32_t>(g_trail.slot + kEffectBorn) == g_trail.born;
        const std::uintptr_t ends = lives ? FromHandle(Read<std::uint32_t>(g_trail.slot + kEffectEnds)) : 0;
        if (ends) Write<std::uint8_t>(ends, 1);
        return;
    }
    TrailEnd();
    const std::uintptr_t effects = BladeEffects();
    if (!effects) return;
    g_trail.slot = Call<std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uint32_t)>(kEffectHeld)(g_actor, effects, kTrail);
    if (!g_trail.slot) return;
    g_trail.born = Read<std::uint32_t>(g_trail.slot + kEffectBorn);
    Write<std::uint32_t>(g_trail.slot + kEffectState, Read<std::uint32_t>(g_trail.slot + kEffectState) & ~0x20u);
}

std::uintptr_t PartnerSpace() { return g_record ? g_record - 0x100 + 0x100000 : 0; }

// A copy of our Sora's, with their HP and defence. The game shares one set among all who have none, so ours gets its own.
void PartnerNumbers(const Pose& p) {
    if (!Alive()) return;
    const std::uintptr_t n = PartnerSpace() + 0x8000;
    std::memcpy(reinterpret_cast<void*>(n), reinterpret_cast<const void*>(Exe() + kSoraNumbers), kNumbersSize);
    Write<std::uint64_t>(n + kNumSaved, 0);
    Write<std::int32_t>(n + kNumHp, p.hp);
    Write<std::int32_t>(n + kNumMaxHp, p.maxHp);
    Write<std::int32_t>(n + kNumMp, p.mp);
    Write<std::int32_t>(n + kNumMaxMp, p.maxMp);
    Write<std::int32_t>(n + kNumDefence, p.defence);
    GiveFace(g_actor, g_loaded);
    Write<std::uint32_t>(g_actor + kNumbers, Call<HandleOfFn>(kHandleOf)(n));
}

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
    g_extra.record = area + 0x200100, g_extra.first = area + 0x300000, g_extra.model = g_extra.first + 0x80, g_extra.second = area + 0x580000;  // 2.3 MB and 0.5 MB at most
    g_own.file = g_motions + kPart / 2;
    g_own.skeleton = area + 0x8000, g_own.held = area + 0x10000, g_heldSkeleton = area + 0x18000, g_own.sceneSkeleton = area + 0x20000;
    if (!GrabInit()) Log("grab: OFF: an enemy that takes hold of the other player isn't shown");
    Hook(kHandsAt, reinterpret_cast<void*>(&HookWhere), reinterpret_cast<void**>(&g_where));  // without it: trails where Sora's would be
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
        g_twin = false, g_twinPlace.Reset();
        OwnFrame(static_cast<Character>(mine.character), nowMs);
        return RoomClosed(nowMs);
    }
    OwnFrame(static_cast<Character>(mine.character), nowMs);
    TwinFrame(partner, mine);
    if (!StandsHere(partner, mine)) {
        if (partner && SceneTogether()) BladeFrame(partner->blade, room, nowMs);  // whoever stands beside Sora has it in the scene too
        if (g_actor) Remove(!partner ? "not connected" : !mine.field ? "a scene here" : "they are somewhere else");
        // For a scene they are wanted at once: it may be over before a room has settled. The main menu shows them wherever they are.
        const bool wanted = partner && kFiles[partner->character].map && g_tries < kTries &&
                            (SceneTogether() || (mine.field && nowMs - g_roomSince >= kSettleMs));
        if (wanted) LoadStep(static_cast<Character>(partner->character), nowMs);
        else if (g_step != Step::kIdle && g_step != Step::kLoaded) LoadStep(g_loaded, nowMs);
        return;
    }
    const auto who = static_cast<Character>(partner->character);
    if (nowMs - g_roomSince < kSettleMs || g_tries >= kTries) return;
    if (g_loaded != who && g_actor) return Remove("another character");
    if (g_step != Step::kLoaded || g_loaded != who) return LoadStep(who, nowMs);
    if (!g_actor) Spawn(*partner);
    g_theyHold = partner->holds & 1;
    BladeFrame(partner->blade, room, nowMs);
    if (!g_actor) return;
    Drive(*partner);
    TrailFrame();
}

}  // namespace kh1coop
