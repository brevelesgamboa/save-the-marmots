#pragma once

#include <cstdint>
#include <memory>
#include <string>

// Soundtrack + lightweight 8-bit SFX controller built on one shared miniaudio engine.
class MusicSystem
{
public:
    MusicSystem();
    ~MusicSystem();

    bool init(const std::string &resourcesDir, bool startAudioDevice = true);
    void shutdown();

    // Update fade-in and 135 BPM quantized music transitions.
    void update(float deltaTime, bool finalTen);

    // Update continuous engine and drift SFX pitch/volume cleanly alongside gameplay state.
    void updateEngineSfx(float deltaTime, float carSpeed, bool throttleHeld,
                         bool boosting, bool drivingActive, bool drifting = false);

    // Trigger retro 8-bit one-shot sound effects (unaffected by music-only mute).
    void playLaser();
    void playBoost();
    void playCrash();
    void playCollect(float pitch = 1.0f);

    // Restart from the main track with a smooth audio fade-in (on launch / R / N reset).
    void reset();

    void setMuted(bool muted);
    void toggleMute();

    bool isMuted() const { return muted; }
    bool isFinalTenTrack() const { return finalTenActive; }
    float getBlend() const { return blend; }
    float getStartupFade() const { return startupFade; }
    float getMainMusicVolume() const;
    float getEngineVolume() const { return engineVolume * startupFade; }
    float getEnginePitch() const { return enginePitch; }
    float getDriftVolume() const { return driftVolume * startupFade; }
    float getBoostSfxCooldown() const { return boostSfxCooldown; }

    bool hasMainTrack() const { return mainLoaded; }
    bool hasTransTrack() const { return transLoaded; }
    bool hasFinalTenTrack() const { return finalTenLoaded; }
    bool hasLaserSfx() const;
    bool hasBoostSfx() const;
    bool hasEngineSfx() const;
    bool hasDriftSfx() const;
    bool hasCrashSfx() const;
    bool hasCollectSfx() const;

    bool isMainTrackPlaying() const;
    bool isTransTrackPlaying() const;
    bool isFinalTenLoopPlaying() const;
    std::uint64_t getTransLengthFrames() const { return transLengthFrames; }
    std::uint64_t getMainStartEngineFrame() const { return mainStartEngineFrame; }
    std::uint64_t getSwitchEngineFrame() const { return switchEngineFrame; }
    std::uint64_t getEngineFrame() const;
    void advanceOfflineFrames(std::uint64_t frames);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    bool engineReady = false;
    bool mainLoaded = false;
    bool transLoaded = false;
    bool finalTenLoaded = false;
    bool engineSfxLoaded = false;
    bool driftSfxLoaded = false;
    bool finalTenActive = false;
    bool switchScheduled = false;
    bool muted = false;
    float blend = 0.0f;       // 0.0 = main track active, 1.0 = transition/final-10 sequence active
    float startupFade = 0.0f; // Soft 0 -> 1 fade-in on startup / reset so audio never blasts abruptly
    float engineVolume = 0.0f;
    float enginePitch = 0.8f;
    float driftVolume = 0.0f;
    float laserSfxCooldown = 0.0f;
    float boostSfxCooldown = 0.0f;
    float crashSfxCooldown = 0.0f;
    std::uint32_t transSampleRate = 0;
    std::uint64_t transLengthFrames = 0;
    std::uint64_t mainStartEngineFrame = 0;
    std::uint64_t switchEngineFrame = 0;

    void stopFinalSequence();
    void stopAllSfx();
    void applyVolumes();
};
