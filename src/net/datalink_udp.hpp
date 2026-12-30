#pragma once
#include "math3d.hpp"
#include <cstdint>
#include <string>

namespace pd {

enum class DatalinkRole {
    Off,
    Host,  // MASTER (matches Powerdrome's original Serial Datalink Master/Slave!)
    Client // SLAVE
};

struct RemoteShipState {
    bool connected = false;
    Vec3 prevPos{};
    Vec3 pos{};
    Vec3 fwd{0, 0, 1};
    Vec3 up{0, 1, 0};
    int trackIndex = 0;
    int lap = 1;
    float speedNorm = 0.0f;
    float lastPacketAgeSec = 999.0f;
};

// Cross-platform non-blocking UDP LAN/Internet Datalink replacing Amiga $DFF018/$DFF030 serial port
class DatalinkUdp {
public:
    ~DatalinkUdp();

    bool startHost(int port);
    bool startClient(const std::string& hostIp, int port);
    void stop();

    void sendLocalPose(const Vec3& pos, const Vec3& fwd, const Vec3& up, int trackIndex, int lap, float speedNorm);
    void poll(float dtSec);

    DatalinkRole role() const { return role_; }
    const RemoteShipState& remote() const { return remote_; }
    std::string statusText() const;

private:
    DatalinkRole role_ = DatalinkRole::Off;
    intptr_t sock_ = -1;
    bool wsaInit_ = false;
    bool hasPeer_ = false;
    uint8_t peerAddrBuf_[64]{};
    int peerAddrLen_ = 0;
    RemoteShipState remote_{};
    int localPort_ = 19890;
    std::string targetIp_;
};

} // namespace pd
