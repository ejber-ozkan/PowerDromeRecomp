#include "game/physics.hpp"
#include <algorithm>
#include <cmath>

namespace pd {

void evalTrackFrame(const TrackData& trk, float segT, TrackFrameSample& out) {
    const int n = int(trk.segments.size());
    if (n < 2) {
        out = TrackFrameSample{};
        return;
    }
    const bool isLoop = (trk.trackIndex < 7);
    float wrapped = segT;
    if (isLoop) {
        wrapped = std::fmod(segT, float(n));
        if (wrapped < 0.0f) wrapped += float(n);
    } else {
        wrapped = std::clamp(segT, 0.0f, float(n - 1) - 1e-4f);
    }

    int i0 = int(std::floor(wrapped));
    int i1 = isLoop ? ((i0 + 1) % n) : std::min(i0 + 1, n - 1);
    float frac = wrapped - std::floor(wrapped);

    const auto& s0 = trk.segments[i0];
    const auto& s1 = trk.segments[i1];
    for (int k = 0; k < 4; ++k) {
        out.v[k] = lerp(s0.v[k], s1.v[k], frac);
    }

    out.floorCenter = (out.v[2] + out.v[3]) * 0.5f;
    out.topCenter   = (out.v[0] + out.v[1]) * 0.5f;
    out.hoverCenter = lerp(out.floorCenter, out.topCenter, 0.22f);

    // Smooth forward tangent across adjacent segments (prevents jerky corners at slice boundaries!)
    auto sliceMid = [&](int idx) -> Vec3 {
        int clamped = isLoop ? ((idx % n + n) % n) : std::clamp(idx, 0, n - 1);
        const auto& s = trk.segments[clamped];
        return (s.v[2] + s.v[3]) * 0.5f;
    };
    Vec3 mPrev = sliceMid(i0 - 1);
    Vec3 m0    = sliceMid(i0);
    Vec3 m1    = sliceMid(i1);
    Vec3 mNext = sliceMid(i1 + 1);

    Vec3 tang0 = normalize(m1 - mPrev);
    Vec3 tang1 = normalize(mNext - m0);
    out.fwd = normalize(lerp(tang0, tang1, frac));

    Vec3 rawUp = out.topCenter - out.floorCenter;
    out.troughH = std::max(120.0f, length(rawUp));
    Vec3 upN = rawUp / out.troughH;

    // Make right & up strictly orthonormal right-handed basis:
    // right = cross(fwd, upN) is ALWAYS OpenGL Screen Right!
    Vec3 rightVec = out.v[3] - out.v[2];
    out.floorHalfW = std::max(250.0f, length(rightVec) * 0.5f);
    out.topHalfW   = std::max(out.floorHalfW, length(out.v[0] - out.v[1]) * 0.5f);

    out.right = normalize(cross(out.fwd, upN));
    out.up = normalize(cross(out.right, out.fwd));
    if (dot(out.up, upN) < 0.0f) {
        out.up = -out.up;
        out.right = -out.right;
    }

    out.hasRoof = (s0.faceColor[0] >= 0);
}

void evalTrackSpline(const TrackData& trk, float segFloat, Vec3& outPos, Vec3& outFwd, Vec3& outUp, Vec3* outRight) {
    const int n = int(trk.segments.size());
    if (n < 4) {
        outPos = {0, 0, 0}; outFwd = {0, 0, 1}; outUp = {0, 1, 0};
        if (outRight) *outRight = {1, 0, 0};
        return;
    }

    const bool isLoop = (trk.trackIndex < 7);
    auto wrapIdx = [&](int idx) -> int {
        return isLoop ? ((idx % n + n) % n) : std::clamp(idx, 0, n - 1);
    };
    auto sliceCenter = [&](int idx) -> Vec3 {
        const auto& s = trk.segments[wrapIdx(idx)];
        Vec3 floorMid = (s.v[2] + s.v[3]) * 0.5f;
        Vec3 topMid   = (s.v[0] + s.v[1]) * 0.5f;
        return lerp(floorMid, topMid, 0.22f);
    };
    auto sliceUp = [&](int idx) -> Vec3 {
        const auto& s = trk.segments[wrapIdx(idx)];
        Vec3 floorMid = (s.v[2] + s.v[3]) * 0.5f;
        Vec3 topMid   = (s.v[0] + s.v[1]) * 0.5f;
        return normalize(topMid - floorMid);
    };

    float wrapped = isLoop ? std::fmod(segFloat, float(n)) : std::clamp(segFloat, 0.0f, float(n - 1) - 1e-4f);
    if (wrapped < 0.0f) wrapped += float(n);
    int i1 = int(std::floor(wrapped));
    int i0 = i1 - 1;
    int i2 = i1 + 1;
    int i3 = i1 + 2;
    float t = wrapped - std::floor(wrapped);
    float t2 = t * t, t3 = t2 * t;

    Vec3 p0 = sliceCenter(i0), p1 = sliceCenter(i1), p2 = sliceCenter(i2), p3 = sliceCenter(i3);
    outPos = ((p1 * 2.0f) +
              (p2 - p0) * t +
              (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2 +
              (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * t3) * 0.5f;

    Vec3 deriv = ((p2 - p0) +
                  (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * (2.0f * t) +
                  (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * (3.0f * t2)) * 0.5f;
    outFwd = normalize(deriv);
    outUp  = normalize(lerp(sliceUp(i1), sliceUp(i2), t));
    Vec3 right = normalize(cross(outFwd, outUp));
    outUp = normalize(cross(right, outFwd));
    if (outRight) *outRight = right;
}

float findClosestSegT(const TrackData& trk, const Vec3& pos, float hintSegT) {
    const int n = int(trk.segments.size());
    if (n < 2) return 0.0f;
    const bool isLoop = (trk.trackIndex < 7);

    auto wrapT = [&](float t) -> float {
        if (!isLoop) return std::clamp(t, 0.0f, float(n - 1) - 1e-4f);
        float w = std::fmod(t, float(n));
        return (w < 0.0f) ? (w + float(n)) : w;
    };

    auto evalDist2 = [&](float t) -> float {
        TrackFrameSample tf;
        evalTrackFrame(trk, t, tf);
        Vec3 d = pos - tf.hoverCenter;
        return dot(d, d);
    };

    // Coarse search across [hint - 3.0, hint + 4.0] in 0.25-segment steps
    float bestT = hintSegT;
    float bestD2 = evalDist2(bestT);
    for (int step = -12; step <= 16; ++step) {
        float cand = hintSegT + float(step) * 0.25f;
        if (!isLoop && (cand < 0.0f || cand > float(n - 1))) continue;
        float d2 = evalDist2(cand);
        if (d2 < bestD2) {
            bestD2 = d2;
            bestT = cand;
        }
    }

    // Fine ternary refinement to ~0.002 segment precision (100% smooth, zero snapping!)
    float lo = bestT - 0.25f;
    float hi = bestT + 0.25f;
    for (int iter = 0; iter < 8; ++iter) {
        float m1 = lo + (hi - lo) / 3.0f;
        float m2 = hi - (hi - lo) / 3.0f;
        if (evalDist2(m1) < evalDist2(m2)) hi = m2;
        else lo = m1;
    }
    return wrapT((lo + hi) * 0.5f);
}

namespace {
Quat quatFromBasis(const Vec3& fwdIn, const Vec3& upHint, float bankRoll) {
    // Pure Right-Handed SO(3) rotation matrix (det == +1):
    // col0 = bankedRight, col1 = bankedUp, col2 = -fwd  (since cross(right, up) == -fwd!)
    // bankRoll > 0 (turning RIGHT): cockpit leans right -> bankedUp tilts toward +right,
    // so the right horizon rises and left horizon drops!
    Vec3 fwd   = normalize(fwdIn);
    Vec3 right = normalize(cross(fwd, upHint));
    Vec3 up    = normalize(cross(right, fwd));

    float cr = std::cos(bankRoll), sr = std::sin(bankRoll);
    Vec3 bankedRight = right * cr - up * sr;
    Vec3 bankedUp    = up * cr + right * sr;

    float m[9] = {
        bankedRight.x, bankedUp.x, -fwd.x,
        bankedRight.y, bankedUp.y, -fwd.y,
        bankedRight.z, bankedUp.z, -fwd.z
    };
    return Quat::fromMat3RowMajor(m);
}
} // namespace

void PlayerShip::resetOnTrack(const TrackData& track, int startSeg, float lateralOffset) {
    const int n = std::max(1, int(track.segments.size()));
    segIndex = startSeg % n;
    segT = float(segIndex);

    TrackFrameSample tf;
    evalTrackFrame(track, segT, tf);
    pos = prevPos = tf.floorCenter + tf.up * 130.0f + tf.right * lateralOffset;
    yaw = std::atan2(tf.fwd.x, tf.fwd.z);
    pitch = std::asin(std::clamp(tf.fwd.y, -0.85f, 0.85f));
    roll = 0.0f;
    rot = prevRot = quatFromBasis(tf.fwd, tf.up, 0.0f);

    velocity = {0, 0, 0};
    knockback = {0, 0, 0};
    speed = 0.0f;
    vertVel = 0.0f;
    fuel = 1.0f;
    engineOn = true;
    engineTempL = 0.20f;
    engineTempR = 0.20f;
    wallProximity = 0.0f;
    relocateTimer = 0.0f;
    airborne = false;
    wrongWay = false;
    stickVisualX = 0.0f;
    stickVisualY = 0.0f;
    segProgress = segT;
    passedMidpoint = false;
    lap = 1;
    raceFinished = false;
    damageFlash = 0.0f;
    bumpedThisTick = false;
    bumpStrength = 0.0f;
    boostActive = false;
    engineLFailed = false;
    engineRFailed = false;
    overheatWarnThisTick = false;
    engineFailureSideThisTick = -1;
    relocatedThisTick = false;
    damage = ShipDamage{};
}

void PlayerShip::relocateToCenter(const TrackData& track) {
    if (track.segments.size() < 2) return;
    TrackFrameSample tf;
    evalTrackFrame(track, segT, tf);
    pos = prevPos = tf.floorCenter + tf.up * 145.0f;
    yaw = std::atan2(tf.fwd.x, tf.fwd.z);
    pitch = std::asin(std::clamp(tf.fwd.y, -0.75f, 0.75f));
    roll = 0.0f;
    rot = prevRot = quatFromBasis(tf.fwd, tf.up, 0.0f);
    velocity = {0, 0, 0};
    knockback = {0, 0, 0};
    speed = std::min(speed, 950.0f);
    vertVel = 0.0f;
    wrongWay = false;
    relocateTimer = 1.15f;
    relocatedThisTick = true;
}

void PlayerShip::stepFixed(const TrackData& track, const PilotInput& input, float dt, bool stormActive, float timeSec) {
    prevPos = pos;
    prevRot = rot;
    bumpedThisTick = false;
    bumpStrength = 0.0f;
    overheatWarnThisTick = false;
    engineFailureSideThisTick = -1;
    relocatedThisTick = false;
    damageFlash = std::max(0.0f, damageFlash - dt * 3.2f);
    relocateTimer = std::max(0.0f, relocateTimer - dt);

    if (track.segments.size() < 2) return;
    const int n = int(track.segments.size());

    // Smooth visual deflection for the animated cockpit joystick (JOY0..JOY4)
    stickVisualX += (std::clamp(input.steerX, -1.0f, 1.0f) - stickVisualX) * std::min(1.0f, dt * 14.0f);
    stickVisualY += (std::clamp(input.pitchY, -1.0f, 1.0f) - stickVisualY) * std::min(1.0f, dt * 14.0f);

    TrackFrameSample tfBefore;
    evalTrackFrame(track, segT, tfBefore);

    // 1. Authentic Hover-Racer Steering (Carving Yaw + Aerodynamic Stabilizer + Banking Roll)
    // Prevents unbounded FPS-style spinning sideways into walls while keeping crisp, responsive
    // corner carving across Keyboard, Mouse, and Gamepad!
    float wingHealth = 1.0f - 0.30f * (damage.leftWing + damage.rightWing) * 0.5f;
    float trackYaw = std::atan2(tfBefore.fwd.x, tfBefore.fwd.z);
    auto wrapAngle = [](float a) -> float {
        return std::atan2(std::sin(a), std::cos(a));
    };

    float steer = std::clamp(input.steerX, -1.0f, 1.0f);
    float turnRate = 1.45f * wingHealth;
    yaw -= steer * turnRate * dt;

    // Aerodynamic tail-fin stabilizer + Authentic Powerdrome Centering Field (0..9 via Z/X/C + R-Shift!)
    float cfNorm = float(std::clamp(centeringField, 0, 9)) / 9.0f;
    float relYaw = wrapAngle(yaw - trackYaw);
    if (input.alignTrack && centeringField > 0) {
        // R-Shift: Point smoothly down the track center!
        relYaw *= std::exp(-(4.5f + 7.5f * cfNorm) * dt);
    } else if (std::fabs(steer) < 0.05f) {
        relYaw *= std::exp(-(1.8f + 4.2f * cfNorm) * dt);
    } else {
        float targetRelYaw = -steer * 0.36f; // ~20.6 deg natural carving lead angle
        relYaw += (targetRelYaw - relYaw) * std::min(1.0f, dt * 3.0f);
    }
    constexpr float kMaxRelYaw = 0.42f; // ~24 deg max heading offset from track tangent
    relYaw = std::clamp(relYaw, -kMaxRelYaw, kMaxRelYaw);
    yaw = wrapAngle(trackYaw + relYaw);

    float targetRoll = std::clamp(steer * 0.42f, -0.52f, 0.52f);
    roll += (targetRoll - roll) * std::min(1.0f, dt * 9.5f);

    if (pitchLock) {
        // Smoothly follow track hill slope when Pitch Lock is engaged
        float trackPitch = std::asin(std::clamp(tfBefore.fwd.y, -0.75f, 0.75f));
        pitch += (trackPitch - pitch) * std::min(1.0f, dt * 7.5f);
    } else {
        pitch = std::clamp(pitch + input.pitchY * 1.35f * dt, -0.58f, 0.58f);
    }

    // Authentic Powerdrome storm wind turbulence gusts
    if (stormActive) {
        float gustYaw = std::sin(timeSec * 3.7f) * std::cos(timeSec * 1.9f) * 0.24f;
        yaw = wrapAngle(yaw + gustYaw * dt);
        roll += std::cos(timeSec * 4.3f) * 0.08f * dt;
    }

    // 2. Smooth Forward Propulsion, Engine On/Off ('E'), Engine Temp & Overheat, Drag, Boost & Fuel Burn
    bool bothEnginesDead = engineLFailed && engineRFailed;
    bool canThrust = engineOn && !bothEnginesDead && fuel > 0.001f;
    bool firingBoost = canThrust && input.boost && input.throttle > 0.05f && fuel > 0.02f;
    boostActive = firingBoost;
    float singleEngineScale = (engineLFailed || engineRFailed) ? 0.65f : 1.0f; // PD 0xde9a halves thrust on 1 failed engine
    float engineHealth = (1.0f - 0.32f * damage.engine) * singleEngineScale;
    float effectiveMax = maxSpeed * engineHealth * (firingBoost ? 1.32f : 1.0f);
    if (!canThrust) effectiveMax *= 0.15f;

    // Authentic twin Engine Temperature gauges (PD 0xde1a..0xdf94: warn in 0xb4..0xe1 [0.78..0.99], blow out at 0xe1 [1.0]!)
    float prevTempL = engineTempL;
    float prevTempR = engineTempR;
    float heatTarget = canThrust ? (0.18f + 0.35f * input.throttle + (firingBoost ? 0.62f : 0.0f) + (stormActive ? filterPenalty * 1.1f : 0.0f)) : 0.05f;
    float heatRate = (heatTarget > engineTempL) ? (firingBoost ? 0.38f : 0.22f) : 0.30f;
    if (!engineLFailed) {
        engineTempL = std::clamp(engineTempL + (heatTarget - engineTempL) * std::min(1.0f, dt * heatRate * 2.0f), 0.05f, 1.0f);
    } else {
        engineTempL = std::max(0.05f, engineTempL - dt * 0.25f);
    }
    if (!engineRFailed) {
        engineTempR = std::clamp(engineTempR + (heatTarget * (0.96f + 0.08f * damage.engine) - engineTempR) * std::min(1.0f, dt * heatRate * 2.0f), 0.05f, 1.0f);
    } else {
        engineTempR = std::max(0.05f, engineTempR - dt * 0.25f);
    }
    if ((!engineLFailed && engineTempL >= 0.78f && engineTempL > prevTempL + 1e-4f) ||
        (!engineRFailed && engineTempR >= 0.78f && engineTempR > prevTempR + 1e-4f)) {
        overheatWarnThisTick = true;
    }
    if (!engineLFailed && engineTempL >= 0.99f) {
        engineLFailed = true;
        engineFailureSideThisTick = 0;
        damage.engine = std::min(1.0f, damage.engine + 0.45f);
        damageFlash = 0.85f;
    } else if (!engineRFailed && engineTempR >= 0.99f) {
        engineRFailed = true;
        engineFailureSideThisTick = 1;
        damage.engine = std::min(1.0f, damage.engine + 0.45f);
        damageFlash = 0.85f;
    } else if (engineTempL > 0.92f || engineTempR > 0.92f) {
        damage.engine = std::min(1.0f, damage.engine + dt * 0.12f);
    }

    float accel = 3200.0f * engineHealth * (firingBoost ? 1.55f : 1.0f);
    if (canThrust && input.throttle > 0.01f) {
        speed += accel * input.throttle * dt;
    }
    if (input.brake > 0.01f) {
        speed -= 4200.0f * input.brake * dt;
    }
    // Natural aerodynamic drag (never prevents accelerating forward!)
    float dragFactor = (canThrust ? 0.34f : 0.95f) + 0.25f * damage.nose + (stormActive ? (0.10f + filterPenalty) : 0.0f);
    speed -= speed * dragFactor * dt;
    speed = std::clamp(speed, 0.0f, effectiveMax);

    float burnRate = canThrust
        ? ((0.0038f + 0.0052f * (firingBoost ? 1.0f : 0.0f)) * (0.20f + 0.80f * (speed / maxSpeed)) * fuelBurnMult)
        : 0.0f;
    fuel = std::max(0.0f, fuel - burnRate * dt);

    // 3. Advance World Position (forward thrust + responsive lateral carving + Centering Field pull!)
    Vec3 fwd = normalize({
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        std::cos(yaw) * std::cos(pitch)
    });
    float curLatBefore = dot(pos - tfBefore.floorCenter, tfBefore.right);
    float centerPull = (centeringField > 0 && (std::fabs(steer) < 0.05f || input.alignTrack))
        ? (-curLatBefore * (0.35f + 1.85f * cfNorm) * (input.alignTrack ? 2.2f : 1.0f))
        : 0.0f;
    float lateralCarve = steer * (460.0f + 0.22f * speed) * wingHealth + centerPull;
    velocity = fwd * speed + tfBefore.right * lateralCarve;
    pos = pos + (velocity + knockback) * dt;
    knockback = knockback * std::pow(0.03f, dt);

    // 4. Continuous Interpolated Track-Trough Hover Cushion & Banked Wall Collision!
    // (Eliminates discrete-plane wall traps and floor pinning completely!)
    int prevSeg = segIndex;
    segT = findClosestSegT(track, pos, segT);
    segIndex = int(std::floor(segT)) % n;

    TrackFrameSample tf;
    evalTrackFrame(track, segT, tf);

    wrongWay = (dot(fwd, tf.fwd) < -0.15f);

    Vec3 rel = pos - tf.floorCenter;
    float lateral = dot(rel, tf.right);
    float height  = dot(rel, tf.up);

    // Magnetic anti-grav hover cushion keeps ship gliding effortlessly above the trough floor!
    constexpr float kCruiseHeight = 135.0f;
    constexpr float kMinHeight    = 85.0f;
    if (height < kCruiseHeight) {
        airborne = false;
        float lift = (kCruiseHeight - height) * 11.0f;
        vertVel = std::max(vertVel * 0.7f, lift);
    } else if (height > kCruiseHeight + 25.0f) {
        // Gentle gravity when cresting a steep rise or pitching nose-up
        airborne = true;
        vertVel -= 980.0f * dt;
    } else {
        airborne = false;
        vertVel *= 0.82f;
    }
    height += vertVel * dt;
    if (height < kMinHeight) {
        height = kMinHeight;
        if (vertVel < 0.0f) vertVel = 0.0f;
    }

    // Tunnel ceiling deflection (only where roof polygon exists!)
    if (tf.hasRoof && height > tf.troughH - 95.0f) {
        height = tf.troughH - 95.0f;
        if (vertVel > 0.0f) vertVel = -vertVel * 0.35f;
        pitch = std::min(pitch, 0.0f);
    } else if (height > tf.troughH + 180.0f) {
        // Soft open-sky ceiling so ship stays over the track trough
        height = tf.troughH + 180.0f;
        vertVel = std::min(vertVel, -120.0f);
    }

    // Exact trapezoidal banked side-wall width at ship's current height!
    float heightFrac = std::clamp(height / tf.troughH, 0.0f, 1.0f);
    float wallHalfW = lerp(tf.floorHalfW, tf.topHalfW, heightFrac) - 105.0f;
    wallProximity = std::clamp((std::fabs(lateral) / std::max(wallHalfW, 1.0f) - 0.62f) / 0.38f, 0.0f, 1.0f);
    if (std::fabs(lateral) > wallHalfW) {
        float sideSign = (lateral >= 0.0f) ? 1.0f : -1.0f; // +1 = right wall, -1 = left wall
        lateral = sideSign * wallHalfW;

        // Check how hard the ship hit the wall laterally
        float intoWallVel = dot(velocity, tf.right) * sideSign;
        if (intoWallVel > 950.0f) {
            // Hard wall impact -> crisp bounce + damage + red flash + SFX
            float impact = std::min(1.0f, (intoWallVel - 850.0f) / 2400.0f);
            knockback = knockback - tf.right * (sideSign * (320.0f + intoWallVel * 0.42f));
            speed *= (1.0f - 0.16f * impact);
            bumpedThisTick = true;
            bumpStrength = std::max(bumpStrength, impact);
            damageFlash = std::max(damageFlash, 0.25f + 0.55f * impact);
            if (sideSign < 0.0f) damage.leftWing  = std::min(1.0f, damage.leftWing  + impact * 0.10f);
            else                 damage.rightWing = std::min(1.0f, damage.rightWing + impact * 0.10f);
        } else {
            // Glancing banked wall ride -> keep forward momentum flowing cleanly!
            speed *= 0.996f;
        }

        // Smoothly align nose parallel to the wall tangent so you ALWAYS look down the track!
        float wallYaw = std::atan2(tf.fwd.x, tf.fwd.z);
        float diffYaw = std::atan2(std::sin(wallYaw - yaw), std::cos(wallYaw - yaw));
        yaw += diffYaw * std::min(1.0f, dt * 16.0f);
    }

    // Reconstruct clean constrained world position along the continuous interpolated track frame!
    float alongOff = dot(pos - tf.floorCenter, tf.fwd);
    pos = tf.floorCenter + tf.fwd * alongOff + tf.right * lateral + tf.up * height;

    // 5. Midpoint-Checked Lap Counting
    if (track.trackIndex < 7 && n > 10) {
        if (segIndex > n / 3 && segIndex < (2 * n) / 3) {
            passedMidpoint = true;
        }
        int delta = segIndex - prevSeg;
        if (delta < -(n / 2) && passedMidpoint) {
            passedMidpoint = false;
            if (lap < totalLaps) ++lap;
            else raceFinished = true;
        }
        segProgress = float((lap - 1) * n) + segT;
    }

    // Combine ship heading with track banking roll
    Vec3 finalFwd = normalize({
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        std::cos(yaw) * std::cos(pitch)
    });
    rot = quatFromBasis(finalFwd, tf.up, roll);
}

void PlayerShip::getInterpolatedPose(float alpha, Vec3& outPos, Vec3& outFwd, Vec3& outUp) const {
    outPos = lerp(prevPos, pos, alpha);
    Quat q = Quat::slerp(prevRot, rot, alpha);
    float m[9];
    q.toMat3RowMajor(m);
    // Columns of m are (bankedRight, bankedUp, -fwd)
    outUp  = normalize({ m[1],  m[4],  m[7]});
    outFwd = normalize({-m[2], -m[5], -m[8]});
}

} // namespace pd
