// The shouts of a fight: the other player's are heard here too, and Riku has his own voice.
//
// The game has only our own Sora speak: a swing, a spell or a hit asks exe+0x290080 for a line by its number. The copy of
// the other player never swings by itself, so what theirs says is told with the pose and said here for them. Riku's own
// battle lines lie in the file his body comes from, and the game plays such a line by its place in memory, as it does for
// everybody who isn't in the party. Kairi has no battle lines anywhere in the game: she is quiet.
// The game has one place to speak per member of the party; the two here are ours, worked through as exe+0x290A50 does.
// BATTLE_VOICE=0 in kh1coop.ini: everybody sounds like Sora, as the game has it.
#include <windows.h>

#include "kh1.hpp"
#include "kh1_voice.hpp"

namespace kh1coop {
namespace {

using namespace game;

using SayFn = void*(__fastcall*)(std::uintptr_t, int);

SayFn g_say = nullptr;
bool g_own = true, g_on = false;
std::uint8_t g_line = kNoLine, g_count = 0, g_heard = 0;
bool g_hearing = false;

struct Line {
    std::uintptr_t at = 0;  // in a file, or 0: number `line` of the voice file `bank`
    int size = 0, bank = -1, line = -1;
};

class Mouth {
public:
    void Say(const Line& l) {
        Stop();
        l_ = l, step_ = 1, frames_ = 0;
    }
    void Stop() {
        if (step_ > 1) l_.at ? Call<void(__fastcall*)(std::uintptr_t)>(kStopFileLine)(l_.at) : Call<void(__fastcall*)(int, int)>(kStopLine)(l_.bank, l_.line);
        step_ = 0;
    }
    void Frame() {
        if (!step_) return;
        if (step_ == 1) {
            if (l_.at) Call<void(__fastcall*)(std::uintptr_t, int, int)>(kReadyFileLine)(l_.at, l_.size, 0);
            else Call<void(__fastcall*)(int, int, int, int)>(kReadyLine)(l_.bank, l_.line, 0, 0);
            step_ = 2;
        } else if (step_ == 2) {
            step_ = 3;
        } else {
            if (l_.at) Call<void(__fastcall*)(std::uintptr_t, int, int, int)>(kPlayFileLine)(l_.at, l_.size, 0, 0);
            else Call<void(__fastcall*)(int, int, int, int)>(kPlayLine)(l_.bank, l_.line, 0, 0);
            const int n = l_.at ? -1 : 0;
            if (!Call<int(__fastcall*)(int, int, std::uintptr_t)>(kLinePlays)(n ? n : l_.bank, n ? n : l_.line, l_.at)) step_ = 0;
            else if (++frames_ > 600) Stop();
        }
    }
    void Forget() { step_ = 0; }

private:
    Line l_;
    int step_ = 0, frames_ = 0;
} g_ours, g_theirs;

// Line n of a character's file: its ninth part, how many there are and then where each begins.
bool InFile(std::uintptr_t file, int n, Line* out) {
    const int part = Read<std::int32_t>(file + 0x20), end = Read<std::int32_t>(file + 0x24);
    if (part <= 0 || end - part < 0x60) return false;
    const std::uintptr_t lines = file + part;
    if (n < 0 || n >= Read<std::int32_t>(lines)) return false;
    const int from = Read<std::int32_t>(lines + 4 + 4 * n), to = Read<std::int32_t>(lines + 8 + 4 * n);
    if (from <= 0 || to <= from || to > end - part || Read<std::uint32_t>(lines + from) != 0x70474156) return false;  // "VAGp"
    out->at = lines + from, out->size = to - from;
    return true;
}

// What `who` says for Sora's `line`. False: nothing.
bool Choose(const Body& who, int line, std::uint8_t count, Line* out) {
    if (g_own && who.who == Character::kKairi) return false;
    if (g_own && who.who == Character::kRiku) return InFile(who.file, RikuLine(line, count), out);
    out->bank = Read<std::int8_t>(Exe() + kVoiceBanks), out->line = line;
    return out->bank >= 0 && line >= 0 && line < kSoraLines;
}

void* __fastcall HookSay(std::uintptr_t actor, int line) {
    const bool ours = g_on && actor && actor == Read<std::uintptr_t>(Exe() + kSoraActor) && line >= 0 && line < kSoraLines &&
                      !(Read<std::uint32_t>(Exe() + kInCutscene) & ~kMatchBits) && !(Read<std::uint32_t>(Exe() + kStateFlags) & kNoVoices);
    if (!ours) return g_say(actor, line);
    g_line = static_cast<std::uint8_t>(line), ++g_count;
    const Body me = OwnBody();
    if (!g_own || me.who == Character::kSora) return g_say(actor, line);
    Line l;
    if (Choose(me, line, g_count, &l)) g_ours.Say(l);
    return nullptr;  // as when nobody speaks
}

// A character's line is filed under slot 0, which is the room's song's too. A scene that brings a song clears the slot first: it
// spares the song that is to go on, but for any other file there it stops what plays in the slot, and that was the song. So the
// Dive's boss had no music once Riku had shouted. Out of the slot first, as the game leaves them itself.
using ClearFn = std::int64_t(__fastcall*)(std::int32_t);
ClearFn g_clear = nullptr;
std::int64_t __fastcall HookClear(std::int32_t slot) {
    int n = 0;
    for (auto at = Read<std::uintptr_t>(Exe() + kSoundFiles); at && n < 4096; at = Read<std::uintptr_t>(at + 8), ++n)
        if (Read<std::int32_t>(at + 0x10) == slot && !std::memcmp(reinterpret_cast<const char*>(at + 0x30), "rk", 2)) Write<std::int32_t>(at + 0x10, kNoSlot);
    return g_clear(slot);
}

}  // namespace

void VoiceInit() {
    char v[8] = {};
    g_own = !(Setting("BATTLE_VOICE", v, sizeof(v)) && v[0] == '0');
    g_on = Hook(kSay, reinterpret_cast<void*>(&HookSay), reinterpret_cast<void**>(&g_say));
    if (g_on && !Hook(kClearSlot, reinterpret_cast<void*>(&HookClear), reinterpret_cast<void**>(&g_clear))) Log("voice: a shout of Riku's may end a song");
    if (!g_on) Log("voice: OFF: you don't hear the other player in a fight");
}

void VoiceTell(Pose* mine) { mine->voice = g_line, mine->voiceCount = g_count; }

void VoiceFrame(const Pose* partner) {
    if (!g_on) return;
    static std::uint32_t room = ~0u;
    const std::uint32_t now = Read<std::uint32_t>(Exe() + kWorld) << 16 | (Read<std::uint32_t>(Exe() + kRoom) & 0xFFFF);
    static std::uintptr_t ours = 0, theirs = 0;  // the files their lines are in: once gone, nothing more is read from them
    const std::uintptr_t oursNow = OwnBody().file, theirsNow = partner ? PartnerBody().file : 0;
    if (now != room || oursNow != ours) g_ours.Forget();
    if (now != room || theirsNow != theirs || !partner) g_theirs.Forget();
    room = now, ours = oursNow, theirs = theirsNow;
    g_ours.Frame();
    if (!partner) return void(g_hearing = false);
    const bool said = g_hearing && partner->voiceCount != g_heard;
    g_hearing = true, g_heard = partner->voiceCount;
    Line l;
    if (said && PartnerActor() && !(Read<std::uint32_t>(Exe() + kStateFlags) & kNoVoices) &&
        Choose(PartnerBody(), partner->voice, partner->voiceCount, &l)) {
        static bool told = false;
        if (!told) Log("voice: the other player says %d (%s %d)", partner->voice, l.at ? "in their own file, size" : "of voice file", l.at ? l.size : l.bank);
        told = true;
        g_theirs.Say(l);
    }
    g_theirs.Frame();
}

}  // namespace kh1coop
