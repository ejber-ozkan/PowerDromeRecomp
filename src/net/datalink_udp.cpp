#include "net/datalink_udp.hpp"
#include <cstdio>
#include <cstring>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
#endif

namespace pd {

namespace {
#pragma pack(push, 1)
struct DatalinkPacket {
    char magic[4]; // "PDDL"
    uint32_t seq;
    float px, py, pz;
    float fx, fy, fz;
    float ux, uy, uz;
    int32_t trackIndex;
    int32_t lap;
    float speedNorm;
};
#pragma pack(pop)

void setNonBlocking(intptr_t s) {
#if defined(_WIN32)
    u_long mode = 1;
    ioctlsocket(static_cast<SOCKET>(s), FIONBIO, &mode);
#else
    int flags = fcntl(int(s), F_GETFL, 0);
    fcntl(int(s), F_SETFL, flags | O_NONBLOCK);
#endif
}

void closeSock(intptr_t& s) {
    if (s >= 0) {
#if defined(_WIN32)
        closesocket(static_cast<SOCKET>(s));
#else
        close(int(s));
#endif
        s = -1;
    }
}
} // namespace

DatalinkUdp::~DatalinkUdp() {
    stop();
#if defined(_WIN32)
    if (wsaInit_) { WSACleanup(); wsaInit_ = false; }
#endif
}

bool DatalinkUdp::startHost(int port) {
    stop();
#if defined(_WIN32)
    if (!wsaInit_) { WSADATA wd{}; if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return false; wsaInit_ = true; }
#endif
    intptr_t s = intptr_t(socket(AF_INET, SOCK_DGRAM, 0));
    if (s < 0) return false;
    setNonBlocking(s);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(uint16_t(port));
    if (bind(
#if defined(_WIN32)
        static_cast<SOCKET>(s),
#else
        int(s),
#endif
        reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closeSock(s);
        return false;
    }

    sock_ = s;
    role_ = DatalinkRole::Host;
    localPort_ = port;
    hasPeer_ = false;
    remote_ = RemoteShipState{};
    return true;
}

bool DatalinkUdp::startClient(const std::string& hostIp, int port) {
    stop();
#if defined(_WIN32)
    if (!wsaInit_) { WSADATA wd{}; if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return false; wsaInit_ = true; }
#endif
    intptr_t s = intptr_t(socket(AF_INET, SOCK_DGRAM, 0));
    if (s < 0) return false;
    setNonBlocking(s);

    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(uint16_t(port));
    if (inet_pton(AF_INET, hostIp.c_str(), &peer.sin_addr) != 1) {
        closeSock(s);
        return false;
    }

    std::memcpy(peerAddrBuf_, &peer, sizeof(peer));
    peerAddrLen_ = int(sizeof(peer));
    hasPeer_ = true;
    sock_ = s;
    role_ = DatalinkRole::Client;
    localPort_ = port;
    targetIp_ = hostIp;
    remote_ = RemoteShipState{};
    return true;
}

void DatalinkUdp::stop() {
    closeSock(sock_);
    role_ = DatalinkRole::Off;
    hasPeer_ = false;
    remote_ = RemoteShipState{};
}

void DatalinkUdp::sendLocalPose(const Vec3& pos, const Vec3& fwd, const Vec3& up, int trackIndex, int lap, float speedNorm) {
    if (sock_ < 0 || !hasPeer_) return;
    static uint32_t seqCounter = 0;
    DatalinkPacket pkt{};
    std::memcpy(pkt.magic, "PDDL", 4);
    pkt.seq = ++seqCounter;
    pkt.px = pos.x; pkt.py = pos.y; pkt.pz = pos.z;
    pkt.fx = fwd.x; pkt.fy = fwd.y; pkt.fz = fwd.z;
    pkt.ux = up.x;  pkt.uy = up.y;  pkt.uz = up.z;
    pkt.trackIndex = trackIndex;
    pkt.lap = lap;
    pkt.speedNorm = speedNorm;

    sendto(
#if defined(_WIN32)
        static_cast<SOCKET>(sock_),
#else
        int(sock_),
#endif
        reinterpret_cast<const char*>(&pkt), sizeof(pkt), 0,
        reinterpret_cast<const sockaddr*>(peerAddrBuf_), peerAddrLen_);
}

void DatalinkUdp::poll(float dtSec) {
    if (sock_ < 0) return;
    remote_.lastPacketAgeSec += dtSec;

    DatalinkPacket pkt{};
    sockaddr_in from{};
#if defined(_WIN32)
    int fromLen = sizeof(from);
#else
    socklen_t fromLen = sizeof(from);
#endif
    while (true) {
        int r = int(recvfrom(
#if defined(_WIN32)
            static_cast<SOCKET>(sock_),
#else
            int(sock_),
#endif
            reinterpret_cast<char*>(&pkt), sizeof(pkt), 0,
            reinterpret_cast<sockaddr*>(&from), &fromLen));
        if (r != int(sizeof(pkt))) break;
        if (std::memcmp(pkt.magic, "PDDL", 4) != 0) continue;

        if (role_ == DatalinkRole::Host) {
            std::memcpy(peerAddrBuf_, &from, sizeof(from));
            peerAddrLen_ = int(sizeof(from));
            hasPeer_ = true;
        }
        remote_.prevPos = remote_.connected ? remote_.pos : Vec3{pkt.px, pkt.py, pkt.pz};
        remote_.pos = {pkt.px, pkt.py, pkt.pz};
        remote_.fwd = normalize({pkt.fx, pkt.fy, pkt.fz});
        remote_.up  = normalize({pkt.ux, pkt.uy, pkt.uz});
        remote_.trackIndex = pkt.trackIndex;
        remote_.lap = pkt.lap;
        remote_.speedNorm = pkt.speedNorm;
        remote_.connected = true;
        remote_.lastPacketAgeSec = 0.0f;
    }

    if (remote_.lastPacketAgeSec > 3.0f) {
        remote_.connected = false;
    }
}

std::string DatalinkUdp::statusText() const {
    if (role_ == DatalinkRole::Off) return "DATALINK OFF";
    if (role_ == DatalinkRole::Host) {
        return remote_.connected ? "MASTER CONNECTED (UDP)" : ("MASTER LISTENING :" + std::to_string(localPort_));
    }
    return remote_.connected ? ("SLAVE LINKED " + targetIp_) : ("SLAVE WAITING " + targetIp_);
}

} // namespace pd
