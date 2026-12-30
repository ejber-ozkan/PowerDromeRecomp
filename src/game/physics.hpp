#pragma once
#include "assets/track_loader.hpp"
#include "math3d.hpp"
#include <array>
#include <cstdint>

namespace pd {

struct PilotInput {
    float steerX = 0.0f;     // -1 (left) .. +1 (right)
    float pitchY = 0.0f;     // -1 (nose down) .. +1 (nose up)
    float throttle = 0.0f;   //  0..1
    float brake = 0.0f;      //  0..1
    bool  boost = false;     //  L-Shift afterburners
    bool  alignTrack = false;//  R-Shift point down track (with centering field)
};

struct ShipDamage {
    float leftWing = 0.0f;   // 0..1
    float rightWing = 0.0f;  // 0..1
    float nose = 0.0f;       // 0..1
    float engine = 0.0f;     // 0..1
    float maxDamage() const {
        return std::max(std::max(leftWing, rightWing), std::max(nose, engine));
    }
    // Returns 0..7 bitmask matching Amiga DAMG0..DAMG56 sprites (bit0=Lwing, bit1=Rwing, bit2=Nose)
    int bobDamageIndex() const {
        int idx = 0;
        if (leftWing > 0.25f)  idx |= 1;
        if (rightWing > 0.25f) idx |= 2;
        if (nose > 0.25f)      idx |= 4;
        return idx;
    }
};

struct TrackFrameSample {
    std::array<Vec3, 4> v{};
    Vec3 floorCenter{};
    Vec3 topCenter{};
    Vec3 hoverCenter{};
    Vec3 fwd{0, 0, 1};
    Vec3 up{0, 1, 0};
    Vec3 right{1, 0, 0};
    float floorHalfW = 600.0f;
    float topHalfW   = 1100.0f;
    float troughH    = 700.0f;
    bool hasRoof     = false;
};

struct PlayerShip {
    // Interpolated render state (prev & curr for silky 60/120/144+ FPS)
    Vec3 prevPos{};
    Vec3 pos{};
    Quat prevRot{};
    Quat rot{};

    // World velocity & wall-bounce knockback impulse ($1da..$1de in PD)
    Vec3 velocity{};
    Vec3 knockback{};

    // Orientation angles
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;

    // Flight state
    float speed = 0.0f;          // forward speed in world units / sec
    float maxSpeed = 4800.0f;
    float vertVel = 0.0f;        // vertical hover/airborne velocity along trackUp
    float fuelBurnMult = 1.0f;   // tuned by FuelGrade
    float filterPenalty = 0.0f;  // extra storm drag on AtmosFilter mismatch
    float fuel = 1.0f;           // 1.0 = full, 0.0 = empty
    bool  engineOn = true;       // Authentic 'E' key Engine On/Off
    int   centeringField = 3;    // Authentic Z/X/C Centering Field (0=OFF .. 9=MAX)
    float engineTempL = 0.20f;   // 0..1 twin engine temp gauges (red > 0.78)
    float engineTempR = 0.20f;
    float wallProximity = 0.0f;  // 0..1 proximity warning intensity
    float relocateTimer = 0.0f;  // >0 while "PLEASE WAIT FOR RELOCATION" active
    bool  pitchLock = true;      // Authentic Powerdrome Y-Lock / Pitch Lock
    bool  airborne = false;
    bool  wrongWay = false;

    // Smoothed visual joystick deflection (-1..+1) for animated JOY0..JOY4 cockpit stick
    float stickVisualX = 0.0f;
    float stickVisualY = 0.0f;

    // Continuous track progression
    float segT = 0.0f;           // continuous fractional segment index [0..N)
    int   segIndex = 0;          // integer segment index ($11e(a6))
    float segProgress = 0.0f;    // cumulative progress for race standings
    bool  passedMidpoint = false;
    int   lap = 1;
    int   totalLaps = 3;
    bool  raceFinished = false;

    // Feedback events
    float damageFlash = 0.0f;    // 0..1 red flash on hard impact
    bool  bumpedThisTick = false;
    float bumpStrength = 0.0f;
    bool  boostActive = false;          // Authentic L-Shift afterburners active this tick ($45a(a6))
    bool  engineLFailed = false;        // Authentic PD 0xde82 Engine 1 failure bit
    bool  engineRFailed = false;        // Authentic PD 0xdf4a Engine 2 failure bit
    bool  overheatWarnThisTick = false; // Authentic PD 0xde46 / 0xdf0e Sounds[14] trigger
    int   engineFailureSideThisTick = -1; // 0 = Left, 1 = Right (PD 0xe0e2 explosion + wind-down)
    bool  relocatedThisTick = false;    // Authentic PD 0xfee2 Pad.l shuttle relocation hum

    ShipDamage damage{};

    void resetOnTrack(const TrackData& track, int startSeg = 1, float lateralOffset = 0.0f);
    void relocateToCenter(const TrackData& track);
    void stepFixed(const TrackData& track, const PilotInput& input, float dt, bool stormActive, float timeSec);

    void getInterpolatedPose(float alpha, Vec3& outPos, Vec3& outFwd, Vec3& outUp) const;
};

// Evaluate smooth interpolated track cross-section & orthonormal frame at continuous fractional segment segT
void evalTrackFrame(const TrackData& trk, float segT, TrackFrameSample& out);

// Convenience spline evaluator (used by autopilot, AI rivals, and camera)
void evalTrackSpline(const TrackData& trk, float segFloat, Vec3& outPos, Vec3& outFwd, Vec3& outUp, Vec3* outRight = nullptr);

// Find continuous closest segT along the track around hintSegT
float findClosestSegT(const TrackData& trk, const Vec3& pos, float hintSegT);

} // namespace pd
