// The connection: our pose to the other game 60 times a second, theirs back. Over Steam (../dll/steam_link.cpp) or UDP
// (PEER=local: dll_bridge.py for a lobby code, or an address). UDP is checked and signed by ../dll/link_key.hpp.
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../dll/link_key.hpp"
#include "../dll/steam_link.hpp"
#include "kh1.hpp"

namespace kh1coop {
namespace {

namespace key = kh2coop::link_key;

constexpr std::uint16_t kHelloVersion = 0x1000 + kVersion;  // never a KH2 game's, which speaks the same Hello
constexpr int kDefaultPort = 27701;
constexpr std::uint32_t kGoneMs = 5000;  // this long without a word: the other player is taken off the screen

bool g_steam = false, g_on = false, g_off = false, g_connected = false;
SOCKET g_socket = INVALID_SOCKET;
sockaddr_in g_peer {};
bool g_havePeer = false;
key::Session g_session;
std::uint32_t g_helloAt = 0, g_heardAt = 0;
bool g_heard = false;
PoseBuffer g_poses;
LinkMeter g_meter;
char g_name[21] = "the other player";
bool g_host = true;
std::uint32_t g_told = 0;  // problems already logged, a bit each

void Once(int bit, const char* text) {
    if (!(g_told & 1u << bit)) Log("link: %s", text);
    g_told |= 1u << bit;
}

void SendTo(const void* data, int len, const sockaddr_in& to) {
    sendto(g_socket, static_cast<const char*>(data), len, 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
}

void OnHello(const key::Hello& h, const sockaddr_in& from) {
    if (h.version != kHelloVersion)
        return Once(0, "the other game has another version of the mod (or is KH2): update both");
    switch (g_session.Check(h)) {
        case key::Heard::kWrongCode: return Once(1, "someone with another join code tried to connect; refused");
        case key::Heard::kSameRole: return Once(2, "both games are the host, or both joined: one of each is needed");
        case key::Heard::kOld:
        case key::Heard::kSame: return;
        case key::Heard::kNotProven: {
            const key::Hello answer = g_session.Answer(kHelloVersion, 0, h);
            return SendTo(&answer, sizeof(answer), from);
        }
        case key::Heard::kPeer:
            if (!g_session.Accept(h)) return;
            g_peer = from;
            g_havePeer = true;
            const key::Hello mine = g_session.Say(kHelloVersion, 0);
            SendTo(&mine, sizeof(mine), from);
    }
}

void OnPose(const char* data, int len, std::uint32_t nowMs) {
    if (g_off) return;
    Pose p;
    if (len >= 4 && std::memcmp(data, &kPoseMagic, 4) != 0) return void(TitleHeard(data, len) || OverHeard(data, len) || FightHeard(data, len) || LimitHeard(data, len) || SummonHeard(data, len) || GearHeard(data, len) || MenuHeard(data, len) || GummiHeard(data, len) || (StoryHeard(data, len), true));
    if (len != sizeof(p)) {
        return Once(0, "the other game has another version of the mod (or is KH2): update both");
    }
    std::memcpy(&p, data, sizeof(p));
    p.name[sizeof(p.name) - 1] = 0;
    for (char* c = p.name; *c; ++c)
        if (*c < 32 || *c > 126) *c = '?';
    if (!Valid(p)) return Once(3, "a packet that makes no sense was left out");
    g_meter.Heard(p, nowMs);
    if (!g_poses.Push(p, nowMs)) return;
    static constexpr const char* kNames[] = {"Sora", "Riku", "Kairi"};
    g_heardAt = nowMs;
    g_heard = true;
    strcpy_s(g_name, p.name[0] ? p.name : kNames[p.character]);
    if (!g_connected) {
        g_connected = true;
        Log("link: game connected: %s as %s", p.name[0] ? p.name : "the other player", kNames[p.character]);
    }
}

void Receive(std::uint32_t nowMs) {
    char buf[2048];
    if (g_steam) {
        while (int n = kh2coop::SteamLinkReceive(buf, sizeof(buf))) OnPose(buf, n, nowMs);
        return;
    }
    for (int i = 0; i < 256; ++i) {  // a flood can't hold the frame
        sockaddr_in from {};
        int size = sizeof(from);
        const int n = recvfrom(g_socket, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from), &size);
        if (n < 0 && WSAGetLastError() == WSAECONNRESET) continue;  // nobody listened to an earlier packet of ours
        if (n <= 0) return;
        key::Hello h;
        if (n == sizeof(h) && std::memcmp(buf, &key::kHelloMagic, 4) == 0) {
            std::memcpy(&h, buf, sizeof(h));
            OnHello(h, from);
        } else if (const int len = g_session.Open(buf, n)) {
            g_peer = from;  // signed, so it's them, even from a new address
            OnPose(buf, len, nowMs);
        }
    }
}

bool OpenSocket(bool host) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    char text[64] = {};
    int port = kDefaultPort;
    if (Setting("LISTEN", text, sizeof(text))) port = std::atoi(text);
    g_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in local {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(static_cast<u_short>(host ? port : 0));
    if (g_socket == INVALID_SOCKET || bind(g_socket, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        Log("link: port %d can't be used (error %d): is another copy of the game running?", port, WSAGetLastError());
        return false;
    }
    u_long on = 1;
    ioctlsocket(g_socket, FIONBIO, &on);
    if (host) return Log("link: waiting on port %d", port), true;
    if (!Setting("LOCAL_IP", text, sizeof(text))) return Log("link: no LOCAL_IP in kh1coop.ini"), false;
    char* colon = std::strchr(text, ':');
    if (colon) *colon = 0;
    g_peer.sin_family = AF_INET;
    g_peer.sin_port = htons(static_cast<u_short>(colon ? std::atoi(colon + 1) : kDefaultPort));
    if (inet_pton(AF_INET, text, &g_peer.sin_addr) != 1) return Log("link: LOCAL_IP isn't an address"), false;
    g_havePeer = true;
    Log("link: joining %s:%d", text, ntohs(g_peer.sin_port));
    return true;
}

}  // namespace

bool LinkHost() { return g_host; }
const char* PeerName() { return g_name; }
const LinkMeter& LinkQuality() { return g_meter; }
bool LinkSteam() { return g_steam; }
bool LinkSetUp() { return g_on; }

void LinkInit(Character mine, bool host) {
    g_host = host;
    char peer[64] = {}, code[64] = {};
    if (!Setting("PEER", peer, sizeof(peer))) return Log("link: no PEER in kh1coop.ini: playing alone");
    if (_strnicmp(peer, "steam", 5) == 0) {
        g_steam = g_on = true;
        kh2coop::SteamLinkInit(!host && peer[5] == ':' ? std::strtoull(peer + 6, nullptr, 10) : 0);
        kh2coop::SteamLinkLockRole(host);
        return;
    }
    if (!Setting("JOIN_CODE", code, sizeof(code)) || std::strlen(code) < key::kMinCode)
        return Log("link: JOIN_CODE in kh1coop.ini needs at least %d letters", key::kMinCode);
    g_on = g_session.Start(code, host) && OpenSocket(host);
    Log("link: %s, as %s", g_on ? "ready" : "OFF", host ? "host" : mine == Character::kKairi ? "Kairi" : "Riku");
}

void LinkFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_on) return;
    if (g_steam) kh2coop::SteamLinkFrame(!g_off);
    Receive(nowMs);
    if (g_off) return;
    if (g_connected && LinkPeerAgeMs() > kGoneMs) {
        g_connected = false;
        g_poses.Clear(), g_meter.Clear();
        Log("link: connection lost: waiting for the other player");
    }
    if (!g_steam && g_havePeer && !g_connected && nowMs - g_helloAt >= 500) {
        const key::Hello h = g_session.Say(kHelloVersion, 0);
        SendTo(&h, sizeof(h), g_peer);
        g_helloAt = nowMs;
    }
    Pose p = mine;
    g_meter.Say(&p, nowMs), g_meter.Frame(nowMs);
    LinkSend(&p, sizeof(p));
}

void LinkUse(bool on) {
    g_off = !on;
    if (on || !g_on) return;
    g_connected = g_heard = false;
    g_poses.Clear(), g_meter.Clear();
    Log("link: off for a single player game");
}

void LinkSend(const void* data, int len) {
    char buf[1200 + key::kTrailer];
    if (!g_on || g_off || len > 1200) return;
    if (g_steam) return void(kh2coop::SteamLinkSend(data, len));
    if (!g_havePeer || !g_session.Ready()) return;
    std::memcpy(buf, data, len);
    SendTo(buf, g_session.Seal(buf, len), g_peer);
}

bool LinkPartner(std::uint32_t nowMs, Pose* out) { return g_connected && g_poses.At(nowMs, out); }

const Pose* LinkNewest() { return g_connected && !g_poses.Empty() ? &g_poses.Newest() : nullptr; }

std::uint32_t LinkPeerAgeMs() { return g_heard ? GetTickCount() - g_heardAt : ~0u; }

}  // namespace kh1coop
