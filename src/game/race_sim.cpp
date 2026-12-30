#include "game/race_sim.hpp"
#include <algorithm>
#include <cmath>

namespace pd {

void AiRacer::getInterpolatedTransform(const TrackData& track, float alpha, Vec3& outPos, Vec3& outFwd, Vec3& outUp) const {
    float tSeg = prevSegT + (segT - prevSegT) * alpha;
    float tLane = prevLane + (lane - prevLane) * alpha;

    TrackFrameSample tf, tfAhead;
    evalTrackFrame(track, tSeg, tf);
    evalTrackFrame(track, tSeg + 2.2f, tfAhead);

    // Bank smoothly INTO curves (turnRight > 0 => right turn => up tilts toward +right!)
    float turnRight = dot(tfAhead.fwd, tf.right);
    Vec3 bankedUp = normalize(tf.up + tf.right * std::clamp(turnRight * 2.4f, -0.60f, 0.60f));

    // Gentle hover height above floor + wall-hugging lift on banked walls
    float lateralFrac = std::clamp(std::fabs(tLane) / std::max(300.0f, tf.floorHalfW), 0.0f, 1.0f);
    float hoverH = 125.0f + lateralFrac * lateralFrac * 55.0f;
    outPos = tf.floorCenter + tf.right * tLane + tf.up * hoverH;
    outFwd = tf.fwd;
    outUp  = bankedUp;
}

void RaceSim::startRace(const TrackData& track, int totalLaps, int playerGridPos) {
    playerGridPos = std::clamp(playerGridPos, 1, 5);
    const float n = float(std::max<size_t>(1, track.segments.size()));
    auto advanceByWorldDist = [&](float startSegT, float dist) -> float {
        float t = startSegT;
        float rem = dist;
        for (int guard = 0; guard < 64 && rem > 1.0f; ++guard) {
            Vec3 p0, p1, f, u;
            evalTrackSpline(track, t, p0, f, u);
            evalTrackSpline(track, t + 0.5f, p1, f, u);
            float stepDist = std::max(40.0f, length(p1 - p0));
            float stepT = std::min(0.5f, 0.5f * (rem / stepDist));
            t += stepT;
            rem -= stepDist * (stepT / 0.5f);
        }
        return std::fmod(t, n);
    };

    // 5 staggered starting grid slots (slot 0 = Pole / 1st -> slot 4 = 5th)
    const float slotDist[5] = {1750.0f, 1300.0f, 900.0f, 520.0f, 0.0f};
    const float slotLane[5] = {-210.0f,  210.0f, -180.0f, 180.0f, 0.0f};
    int playerSlot = playerGridPos - 1;
    float pSegT = advanceByWorldDist(1.0f, slotDist[playerSlot]);
    player_.resetOnTrack(track, int(std::floor(pSegT)), slotLane[playerSlot]);
    // Snap smoothly to exact fractional grid position
    {
        TrackFrameSample tf;
        evalTrackFrame(track, pSegT, tf);
        player_.segT = pSegT;
        player_.pos = player_.prevPos = tf.floorCenter + tf.up * 130.0f + tf.right * slotLane[playerSlot];
        player_.segProgress = pSegT;
    }
    player_.totalLaps = totalLaps;

    rivals_.clear();
    // Authentic 4 Championship Pilots from PD string table (0x330a..0x35f5)!
    struct RivalSpec { const char* name; const char* ship; Vec3 col; Vec3 acc; float worldSpeed; };
    const RivalSpec specs[4] = {
        {"DEVLIN THORN",     "NORTIN 588",          {0.92f, 0.14f, 0.14f}, {0.96f, 0.96f, 0.99f}, 4350.0f},
        {"KURT STEINHAUS",   "FAUSCH MARK III",     {0.14f, 0.42f, 0.96f}, {0.94f, 0.94f, 0.98f}, 4100.0f},
        {"NILS NEILSEN",     "THAAKSTRIG SPECIAL",  {0.96f, 0.80f, 0.12f}, {0.14f, 0.14f, 0.18f}, 3850.0f},
        {"POP YOSHIWAKI",    "YASAKI TYPE 7",       {0.16f, 0.82f, 0.32f}, {0.96f, 0.96f, 0.96f}, 3600.0f},
    };

    int rivalIdx = 0;
    for (int slot = 0; slot < 5 && rivalIdx < 4; ++slot) {
        if (slot == playerSlot) continue;
        const auto& sp = specs[rivalIdx];
        AiRacer r;
        r.pilotName = sp.name;
        r.shipName  = sp.ship;
        r.primaryColor = sp.col;
        r.accentColor  = sp.acc;
        r.segT = r.prevSegT = advanceByWorldDist(1.0f, slotDist[slot]);
        r.lane = r.prevLane = r.targetLane = slotLane[slot];
        r.baseWorldSpeed = sp.worldSpeed;
        r.laneTimer = 1.5f + float(rivalIdx) * 0.9f;
        r.lap = 1;
        r.totalProgress = r.segT;
        rivals_.push_back(std::move(r));
        ++rivalIdx;
    }

    phase_ = RacePhase::Countdown;
    countdownSec_ = 2.8f;
    lastCountdownInt_ = 3;
    elapsedTime_ = 0.0f;
    currentLapTime_ = 0.0f;
    bestLapTime_ = 0.0f;
    prevPlayerLap_ = 1;
    playerRank_ = playerGridPos;
    beepTriggered_ = false;
    goTriggered_ = false;
    lapCompletedThisTick_ = false;
    raceFinishedThisTick_ = false;
    nearestRivalDist_ = 99999.0f;
    prevNearestRivalDist_ = 99999.0f;
    nearestRivalApproachSpeed_ = 0.0f;
}

void RaceSim::startSoloSession(const TrackData& track, int totalLaps) {
    player_.resetOnTrack(track, 1, 0.0f);
    player_.totalLaps = totalLaps;
    rivals_.clear();
    phase_ = RacePhase::Racing;
    countdownSec_ = 0.0f;
    lastCountdownInt_ = 0;
    elapsedTime_ = 0.0f;
    currentLapTime_ = 0.0f;
    bestLapTime_ = 0.0f;
    prevPlayerLap_ = 1;
    playerRank_ = 1;
    beepTriggered_ = false;
    goTriggered_ = false;
    lapCompletedThisTick_ = false;
    raceFinishedThisTick_ = false;
    nearestRivalDist_ = 99999.0f;
    prevNearestRivalDist_ = 99999.0f;
    nearestRivalApproachSpeed_ = 0.0f;
}

int RaceSim::computeQualifyingGridPos(const TrackData& track) const {
    if (bestLapTime_ <= 0.5f || track.segments.size() < 4) return 5;
    float totalLen = 0.0f;
    const size_t n = track.segments.size();
    for (size_t i = 0; i < n; ++i) {
        Vec3 c0 = (track.segments[i].v[2] + track.segments[i].v[3]) * 0.5f;
        Vec3 c1 = (track.segments[(i + 1) % n].v[2] + track.segments[(i + 1) % n].v[3]) * 0.5f;
        totalLen += length(c1 - c0);
    }
    // Compare player's best qualifying lap against the 4 championship pilots' pace
    const float rivalSpeeds[4] = {4200.0f, 3900.0f, 3600.0f, 3300.0f};
    int pos = 1;
    for (float sp : rivalSpeeds) {
        float aiLap = totalLen / sp;
        if (bestLapTime_ > aiLap) ++pos;
    }
    return std::clamp(pos, 1, 5);
}

void RaceSim::stepFixed(const TrackData& track, const PilotInput& input, float dt, bool stormActive, float timeSec) {
    beepTriggered_ = false;
    goTriggered_ = false;
    lapCompletedThisTick_ = false;
    raceFinishedThisTick_ = false;
    const float n = float(std::max<size_t>(1, track.segments.size()));

    if (phase_ == RacePhase::Countdown) {
        countdownSec_ -= dt;
        int curInt = int(std::ceil(countdownSec_));
        if (curInt < lastCountdownInt_ && curInt >= 1) {
            lastCountdownInt_ = curInt;
            beepTriggered_ = true;
        }
        if (countdownSec_ <= 0.0f) {
            phase_ = RacePhase::Racing;
            goTriggered_ = true;
        }
        // Keep poses frozen on starting grid
        player_.prevPos = player_.pos;
        player_.prevRot = player_.rot;
        for (auto& r : rivals_) { r.prevSegT = r.segT; r.prevLane = r.lane; }
        return;
    }

    if (phase_ == RacePhase::Racing) {
        elapsedTime_ += dt;
        currentLapTime_ += dt;
    }

    // 1. Step Player Physics
    player_.stepFixed(track, input, dt, stormActive, timeSec);
    if (player_.lap > prevPlayerLap_) {
        if (bestLapTime_ <= 0.0f || currentLapTime_ < bestLapTime_) {
            bestLapTime_ = currentLapTime_;
        }
        currentLapTime_ = 0.0f;
        prevPlayerLap_ = player_.lap;
        lapCompletedThisTick_ = true;
    }
    if (player_.raceFinished && phase_ == RacePhase::Racing) {
        if (bestLapTime_ <= 0.0f || currentLapTime_ < bestLapTime_) {
            bestLapTime_ = currentLapTime_;
        }
        phase_ = RacePhase::Finished;
        raceFinishedThisTick_ = true;
    }

    // 2. Step 4 AI Rivals (smooth gliding along track segments + lane weaving + ship-to-ship collision)
    float minRivalDist = 99999.0f;
    for (size_t i = 0; i < rivals_.size(); ++i) {
        auto& r = rivals_[i];
        r.prevSegT = r.segT;
        r.prevLane = r.lane;

        // Subtle dynamic pace modulation in true world units/sec (segment-length independent!)
        float paceMod = 1.0f + 0.06f * std::sin(timeSec * 0.7f + float(i) * 1.9f);
        if (stormActive) paceMod *= 0.92f;
        // Ramp smoothly from launch off starting grid
        float launchFactor = std::min(1.0f, elapsedTime_ * 0.65f + 0.15f);
        Vec3 p0, p1, fTmp, uTmp;
        evalTrackSpline(track, r.segT, p0, fTmp, uTmp);
        evalTrackSpline(track, r.segT + 1.0f, p1, fTmp, uTmp);
        float segLen = std::max(80.0f, length(p1 - p0));
        r.segT += (r.baseWorldSpeed * paceMod * launchFactor * dt) / segLen;
        if (r.segT >= n) {
            r.segT -= n;
            r.prevSegT -= n;
            ++r.lap;
        }

        // Smooth lane changes
        r.laneTimer -= dt;
        if (r.laneTimer <= 0.0f) {
            r.laneTimer = 2.0f + std::fmod(timeSec * 1.37f + float(i) * 2.1f, 3.0f);
            r.targetLane = std::sin(timeSec * 1.9f + float(i) * 2.3f) * 270.0f;
        }
        r.lane += (r.targetLane - r.lane) * std::min(1.0f, dt * 1.8f);
        r.totalProgress = float(r.lap - 1) * n + r.segT;

        // Ship-to-ship collision check against player + nearest rival Doppler distance!
        Vec3 rPos, rFwd, rUp;
        r.getInterpolatedTransform(track, 1.0f, rPos, rFwd, rUp);
        Vec3 diff = player_.pos - rPos;
        float dist = length(diff);
        if (dist < minRivalDist) minRivalDist = dist;
        if (dist < 190.0f && dist > 1e-3f) {
            Vec3 pushDir = diff / dist;
            player_.pos = player_.pos + pushDir * (190.0f - dist);
            player_.knockback = player_.knockback + pushDir * 680.0f;
            player_.bumpedThisTick = true;
            player_.bumpStrength = std::max(player_.bumpStrength, 0.55f);
            player_.damageFlash = std::max(player_.damageFlash, 0.45f);
            player_.damage.nose = std::min(1.0f, player_.damage.nose + 0.05f);
        }
    }

    // Authentic PD 0xd776..0xd7f0 nearest-rival distance & closing velocity for Ch 2 Doppler audio
    if (minRivalDist < 90000.0f) {
        if (prevNearestRivalDist_ < 90000.0f && dt > 1e-4f) {
            float rawApproach = (prevNearestRivalDist_ - minRivalDist) / dt; // >0 = closing in!
            nearestRivalApproachSpeed_ += (rawApproach - nearestRivalApproachSpeed_) * std::min(1.0f, dt * 8.0f);
        } else {
            nearestRivalApproachSpeed_ = 0.0f;
        }
        nearestRivalDist_ = minRivalDist;
        prevNearestRivalDist_ = minRivalDist;
    } else {
        nearestRivalDist_ = 99999.0f;
        prevNearestRivalDist_ = 99999.0f;
        nearestRivalApproachSpeed_ = 0.0f;
    }

    // 3. Compute live player rank (1..5)
    int ahead = 0;
    for (const auto& r : rivals_) {
        if (r.totalProgress > player_.segProgress) ++ahead;
    }
    playerRank_ = 1 + ahead;
}

void RaceSim::collectShipInstances(const TrackData& track, float alpha, std::vector<ShipRenderInstance>& out) const {
    out.clear();
    out.reserve(rivals_.size());
    for (const auto& r : rivals_) {
        ShipRenderInstance inst;
        r.getInterpolatedTransform(track, alpha, inst.pos, inst.fwd, inst.up);

        // Compute grounded track-floor shadow position directly underneath the rival ship!
        float tSeg = r.prevSegT + (r.segT - r.prevSegT) * alpha;
        float tLane = r.prevLane + (r.lane - r.prevLane) * alpha;
        TrackFrameSample tf;
        evalTrackFrame(track, tSeg, tf);
        float clampedLane = std::clamp(tLane, -tf.floorHalfW + 80.0f, tf.floorHalfW - 80.0f);
        inst.shadowPos = tf.floorCenter + tf.right * clampedLane + tf.up * 8.0f;
        inst.shadowUp  = tf.up;

        inst.primaryColor = r.primaryColor;
        inst.accentColor  = r.accentColor;
        inst.thrustGlow   = (phase_ == RacePhase::Countdown) ? 0.45f : 1.45f;
        out.push_back(inst);
    }
}

} // namespace pd
