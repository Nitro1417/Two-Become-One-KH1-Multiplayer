// A stand-in friend for a real KH1 on this PC: connects like one and stands beside the player, in their room.
//   kh1_friend <port> <join code> <file with commands>
// The file holds one word, read all the time: "near" (the default), "pause" / "go" (their player pauses, goes on), "on" (stands
// and stays where the player came into the room), "loading" (stuck in the load of the player's room), "silent" (no word, as if closed), "quit".
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../src/dll/link_key.hpp"
#include "../src/kh1/kh1_proto.hpp"

using namespace kh1coop;
namespace key = kh2coop::link_key;

int main(int argc, char** argv) {
    if (argc != 4) return std::puts("kh1_friend <port> <join code> <command file>"), 1;
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
    sockaddr_in to {};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<u_short>(std::atoi(argv[1])));
    inet_pton(AF_INET, "127.0.0.1", &to.sin_addr);
    const auto send = [&](const void* d, int n) { sendto(s, static_cast<const char*>(d), n, 0, reinterpret_cast<sockaddr*>(&to), sizeof(to)); };
    key::Session session;
    if (!session.Start(argv[2], false)) return 1;
    constexpr std::uint16_t hello = 0x1000 + kVersion;
    Pose host {};
    bool heard = false, paused = false;
    std::uint8_t pauses = 0;
    char last[16] = "";
    for (DWORD helloAt = 0;; Sleep(16)) {
        char word[16] = "near";
        if (std::FILE* f = std::fopen(argv[3], "r")) {
            if (std::fscanf(f, "%15s", word) != 1) std::strcpy(word, last);
            std::fclose(f);
        }
        const bool is = std::strcmp(word, last) != 0;
        if (is) std::printf("%s\n", word), std::fflush(stdout);
        if (is && !std::strcmp(word, "pause")) paused = true, ++pauses;
        if (is && !std::strcmp(word, "go")) paused = false, ++pauses;
        std::strcpy(last, word);
        if (!std::strcmp(word, "quit")) return 0;
        char b[2048];
        for (int n; (n = recvfrom(s, b, sizeof(b), 0, nullptr, nullptr)) > 0 || (n < 0 && WSAGetLastError() == WSAECONNRESET);) {
            key::Hello h;
            if (n == sizeof(h) && !std::memcmp(b, &key::kHelloMagic, 4)) {
                std::memcpy(&h, b, sizeof(h));
                const key::Heard what = session.Check(h);
                if (what == key::Heard::kNotProven) { const key::Hello a = session.Answer(hello, 0, h); send(&a, sizeof(a)); }
                if (what == key::Heard::kPeer && session.Accept(h)) { const key::Hello a = session.Say(hello, 0); send(&a, sizeof(a)); }
            } else if (n > 0 && session.Open(b, n) == static_cast<int>(sizeof(Pose))) {
                std::memcpy(&host, b, sizeof(host));
                if (!heard) std::puts("connected"), std::fflush(stdout);
                heard = true;
            }
        }
        if (!std::strcmp(word, "silent")) continue;
        if (GetTickCount() - helloAt > 500 && !heard) { const key::Hello h = session.Say(hello, 0); send(&h, sizeof(h)); helloAt = GetTickCount(); }
        if (!session.Ready()) continue;
        Pose p = host;
        if (!heard) p = Pose {kPoseMagic, kVersion};
        p.timeMs = GetTickCount();
        p.character = static_cast<std::uint8_t>(Character::kRiku);
        std::strcpy(p.name, "Test friend");
        static Pose spot {};
        if (!p.field || spot.world != p.world || spot.room != p.room) spot = p;
        if (std::strcmp(word, "on")) p.x += 150;
        else p.x = spot.x, p.y = spot.y, p.z = spot.z;
        p.motion = 0;
        p.flags = static_cast<std::uint8_t>((p.flags & ~(kPaused | kLoadDone)) | (paused ? kPaused : 0));
        if (!std::strcmp(word, "loading") && p.flags & kLoadingNow) p.field = 0;
        else if (p.flags & kLoadingNow) p.flags |= kLoadDone;
        p.pauseCount = pauses;
        char out[sizeof(Pose) + key::kTrailer];
        std::memcpy(out, &p, sizeof(p));
        send(out, session.Seal(out, sizeof(p)));
    }
}
