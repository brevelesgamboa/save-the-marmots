#include "MusicSystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace
{
// Keep both music and SFX conservative so laptop max-volume demos never blast speakers.
constexpr float kMusicVolume = 0.29f;
constexpr float kFadeInSeconds = 1.6f;
// Main and transition tracks are 135 BPM in 4/4, so 4 bars = 16 beats = 64/9 seconds.
constexpr double kBeatsPerFourBarPhrase = 16.0;
constexpr double kTrackBpm = 135.0;

std::string findAudioFile(const std::string &dir, const std::string &stem)
{
    const char *exts[] = {".wav", ".mp3", ".flac"};
    for (const char *ext : exts) {
        std::string path = dir + "/" + stem + ext;
        std::ifstream probe(path.c_str(), std::ios::binary);
        if (probe.good()) return path;
    }
    return {};
}

void resetSound(ma_sound &sound, bool loaded)
{
    if (!loaded) return;
    ma_sound_stop(&sound);
    ma_sound_reset_stop_time(&sound);
    ma_sound_reset_start_time(&sound);
    ma_sound_seek_to_pcm_frame(&sound, 0);
}

struct SfxPool
{
    static constexpr std::size_t kVoices = 4;
    std::array<ma_sound, kVoices> voices{};
    std::size_t nextVoice = 0;
    float baseVolume = 0.22f;
    bool loaded = false;
};

void loadSfxPool(ma_engine &engine, const std::string &path, SfxPool &pool, float volume)
{
    pool.baseVolume = volume;
    pool.nextVoice = 0;
    pool.loaded = false;
    if (path.empty()) return;

    ma_uint32 flags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION;
    std::size_t okCount = 0;
    for (std::size_t i = 0; i < SfxPool::kVoices; ++i) {
        if (ma_sound_init_from_file(&engine, path.c_str(), flags, nullptr, nullptr, &pool.voices[i]) == MA_SUCCESS) {
            ++okCount;
        } else {
            break;
        }
    }
    if (okCount == SfxPool::kVoices) {
        pool.loaded = true;
    } else {
        for (std::size_t i = 0; i < okCount; ++i) {
            ma_sound_uninit(&pool.voices[i]);
        }
    }
}

void uninitSfxPool(SfxPool &pool)
{
    if (!pool.loaded) return;
    for (std::size_t i = 0; i < SfxPool::kVoices; ++i) {
        ma_sound_uninit(&pool.voices[i]);
    }
    pool.loaded = false;
    pool.nextVoice = 0;
}

void stopSfxPool(SfxPool &pool)
{
    if (!pool.loaded) return;
    for (std::size_t i = 0; i < SfxPool::kVoices; ++i) {
        ma_sound_stop(&pool.voices[i]);
        ma_sound_seek_to_pcm_frame(&pool.voices[i], 0);
    }
}

void updatePoolVolumes(SfxPool &pool, float fadeScale)
{
    if (!pool.loaded) return;
    float v = pool.baseVolume * fadeScale;
    for (std::size_t i = 0; i < SfxPool::kVoices; ++i) {
        ma_sound_set_volume(&pool.voices[i], v);
    }
}

void loadLoopSfx(ma_engine &engine, const std::string &path, ma_sound &sound, bool &loadedFlag)
{
    loadedFlag = false;
    if (path.empty()) return;
    ma_uint32 sfxFlags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION;
    if (ma_sound_init_from_file(&engine, path.c_str(), sfxFlags, nullptr, nullptr, &sound) == MA_SUCCESS) {
        ma_sound_set_looping(&sound, MA_TRUE);
        loadedFlag = true;
    }
}

void resetLoopSfx(ma_sound &sound, bool loadedFlag, float initialPitch)
{
    if (!loadedFlag) return;
    ma_sound_stop(&sound);
    ma_sound_seek_to_pcm_frame(&sound, 0);
    ma_sound_set_volume(&sound, 0.0f);
    ma_sound_set_pitch(&sound, initialPitch);
    ma_sound_start(&sound);
}

void triggerPool(SfxPool &pool, float pitch, float fadeScale)
{
    if (!pool.loaded) return;
    ma_sound &voice = pool.voices[pool.nextVoice];
    pool.nextVoice = (pool.nextVoice + 1) % SfxPool::kVoices;
    ma_sound_stop(&voice);
    ma_sound_seek_to_pcm_frame(&voice, 0);
    ma_sound_set_pitch(&voice, pitch);
    ma_sound_set_volume(&voice, pool.baseVolume * fadeScale);
    ma_sound_start(&voice);
}
}

struct MusicSystem::Impl
{
    ma_engine engine{};
    ma_sound mainTrack{};
    ma_sound transTrack{};
    ma_sound finalTenTrack{};
    ma_sound engineSfx{};
    ma_sound driftSfx{};
    SfxPool laserPool{};
    SfxPool boostPool{};
    SfxPool crashPool{};
    SfxPool collectPool{};
};

MusicSystem::MusicSystem() : impl(new Impl()) {}

MusicSystem::~MusicSystem()
{
    shutdown();
}

bool MusicSystem::init(const std::string &resourcesDir, bool startAudioDevice)
{
    shutdown();

    std::string mainPath = findAudioFile(resourcesDir, "music_main");
    std::string transPath = findAudioFile(resourcesDir, "music_trans");
    std::string finalPath = findAudioFile(resourcesDir, "music_final10");
    std::string laserPath = findAudioFile(resourcesDir, "sfx_laser");
    std::string boostPath = findAudioFile(resourcesDir, "sfx_boost");
    std::string enginePath = findAudioFile(resourcesDir, "sfx_engine");
    std::string driftPath = findAudioFile(resourcesDir, "sfx_drift");
    std::string crashPath = findAudioFile(resourcesDir, "sfx_crash");
    std::string collectPath = findAudioFile(resourcesDir, "sfx_collect");

    bool anyMusic = !mainPath.empty() || !transPath.empty() || !finalPath.empty();
    bool anySfx = !laserPath.empty() || !boostPath.empty() || !enginePath.empty() ||
                  !driftPath.empty() || !crashPath.empty() || !collectPath.empty();
    if (!anyMusic && !anySfx) {
        std::cout << "Music: drop music_main.{wav,mp3,flac}, music_trans.{wav,mp3,flac}, "
                  << "and music_final10.{wav,mp3,flac} into " << resourcesDir
                  << " to enable soundtrack playback." << std::endl;
        return false;
    }

    ma_engine_config cfg = ma_engine_config_init();
    if (!startAudioDevice) {
        cfg.noDevice = MA_TRUE;
        cfg.channels = 2;
        cfg.sampleRate = 48000;
    }
    if (ma_engine_init(&cfg, &impl->engine) != MA_SUCCESS) {
        std::cerr << "Music: audio device unavailable; running without audio." << std::endl;
        return false;
    }
    engineReady = true;

    auto loadTrack = [&](const std::string &path, ma_sound &sound, bool &loadedFlag, bool loop) {
        if (path.empty()) return;
        ma_uint32 flags = MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION;
        if (ma_sound_init_from_file(&impl->engine, path.c_str(), flags, nullptr, nullptr, &sound) == MA_SUCCESS) {
            ma_sound_set_looping(&sound, loop ? MA_TRUE : MA_FALSE);
            loadedFlag = true;
        } else {
            std::cerr << "Music: failed to load " << path << std::endl;
        }
    };
    loadTrack(mainPath, impl->mainTrack, mainLoaded, true);
    loadTrack(transPath, impl->transTrack, transLoaded, false);
    loadTrack(finalPath, impl->finalTenTrack, finalTenLoaded, true);

    if (transLoaded) {
        ma_uint32 sr = 0;
        ma_uint64 frames = 0;
        ma_sound_get_data_format(&impl->transTrack, nullptr, nullptr, &sr, nullptr, 0);
        ma_sound_get_length_in_pcm_frames(&impl->transTrack, &frames);
        transSampleRate = sr;
        transLengthFrames = static_cast<std::uint64_t>(frames);
    }

    loadSfxPool(impl->engine, laserPath, impl->laserPool, 0.10f);
    loadSfxPool(impl->engine, boostPath, impl->boostPool, 0.055f);
    loadSfxPool(impl->engine, crashPath, impl->crashPool, 0.12f);
    loadSfxPool(impl->engine, collectPath, impl->collectPool, 0.22f);
    loadLoopSfx(impl->engine, enginePath, impl->engineSfx, engineSfxLoaded);
    loadLoopSfx(impl->engine, driftPath, impl->driftSfx, driftSfxLoaded);

    if (!mainLoaded && !transLoaded && !finalTenLoaded &&
        !impl->laserPool.loaded && !impl->boostPool.loaded &&
        !impl->crashPool.loaded && !impl->collectPool.loaded &&
        !engineSfxLoaded && !driftSfxLoaded) {
        shutdown();
        return false;
    }

    reset();
    return true;
}

void MusicSystem::shutdown()
{
    if (mainLoaded) {
        ma_sound_uninit(&impl->mainTrack);
        mainLoaded = false;
    }
    if (transLoaded) {
        ma_sound_uninit(&impl->transTrack);
        transLoaded = false;
    }
    if (finalTenLoaded) {
        ma_sound_uninit(&impl->finalTenTrack);
        finalTenLoaded = false;
    }
    uninitSfxPool(impl->laserPool);
    uninitSfxPool(impl->boostPool);
    uninitSfxPool(impl->crashPool);
    uninitSfxPool(impl->collectPool);
    if (engineSfxLoaded) {
        ma_sound_uninit(&impl->engineSfx);
        engineSfxLoaded = false;
    }
    if (driftSfxLoaded) {
        ma_sound_uninit(&impl->driftSfx);
        driftSfxLoaded = false;
    }
    if (engineReady) {
        ma_engine_uninit(&impl->engine);
        engineReady = false;
    }
    finalTenActive = false;
    switchScheduled = false;
    blend = 0.0f;
    startupFade = 0.0f;
    engineVolume = 0.0f;
    enginePitch = 0.8f;
    driftVolume = 0.0f;
    laserSfxCooldown = 0.0f;
    boostSfxCooldown = 0.0f;
    crashSfxCooldown = 0.0f;
    transSampleRate = 0;
    transLengthFrames = 0;
    mainStartEngineFrame = 0;
    switchEngineFrame = 0;
}

void MusicSystem::stopFinalSequence()
{
    resetSound(impl->transTrack, transLoaded);
    resetSound(impl->finalTenTrack, finalTenLoaded);
}

void MusicSystem::stopAllSfx()
{
    stopSfxPool(impl->laserPool);
    stopSfxPool(impl->boostPool);
    stopSfxPool(impl->crashPool);
    stopSfxPool(impl->collectPool);
}

void MusicSystem::reset()
{
    finalTenActive = false;
    switchScheduled = false;
    switchEngineFrame = 0;
    blend = 0.0f;
    startupFade = 0.0f;
    engineVolume = 0.0f;
    enginePitch = 0.78f;
    driftVolume = 0.0f;
    laserSfxCooldown = 0.0f;
    boostSfxCooldown = 0.0f;
    crashSfxCooldown = 0.0f;
    stopFinalSequence();
    stopAllSfx();

    if (mainLoaded) {
        ma_uint32 engineRate = ma_engine_get_sample_rate(&impl->engine);
        ma_uint64 lookahead = engineRate / 50; // 20ms guard for sample-accurate start alignment
        ma_sound_stop(&impl->mainTrack);
        ma_sound_reset_stop_time(&impl->mainTrack);
        mainStartEngineFrame =
            static_cast<std::uint64_t>(ma_engine_get_time_in_pcm_frames(&impl->engine)) + lookahead;
        ma_sound_set_start_time_in_pcm_frames(&impl->mainTrack, mainStartEngineFrame);
        ma_sound_seek_to_pcm_frame(&impl->mainTrack, 0);
        ma_sound_start(&impl->mainTrack);
    } else {
        mainStartEngineFrame = 0;
    }

    resetLoopSfx(impl->engineSfx, engineSfxLoaded, enginePitch);
    resetLoopSfx(impl->driftSfx, driftSfxLoaded, 1.0f);
    applyVolumes();
}

void MusicSystem::update(float deltaTime, bool finalTen)
{
    if (!engineReady) return;

    if (deltaTime > 0.0f) {
        float dt = std::min(deltaTime, 0.1f);
        if (startupFade < 1.0f) {
            startupFade = std::min(1.0f, startupFade + dt / kFadeInSeconds);
        }
        if (laserSfxCooldown > 0.0f) laserSfxCooldown = std::max(0.0f, laserSfxCooldown - dt);
        if (boostSfxCooldown > 0.0f) boostSfxCooldown = std::max(0.0f, boostSfxCooldown - dt);
        if (crashSfxCooldown > 0.0f) crashSfxCooldown = std::max(0.0f, crashSfxCooldown - dt);
    }

    if (!mainLoaded && !transLoaded && !finalTenLoaded) {
        applyVolumes();
        return;
    }

    ma_uint32 engineRate = ma_engine_get_sample_rate(&impl->engine);
    ma_uint64 now = ma_engine_get_time_in_pcm_frames(&impl->engine);

    bool wantFinalTen = finalTen && (transLoaded || finalTenLoaded);
    if (wantFinalTen && !finalTenActive) {
        finalTenActive = true;
        stopFinalSequence();

        ma_uint64 lookahead = engineRate / 50; // 20ms margin so mixer swaps cleanly on the boundary
        ma_uint64 minSwitch = now + lookahead;
        ma_uint64 switchAt = minSwitch;

        if (mainLoaded && engineRate > 0) {
            // Convert 4 bars (16 beats) at 135 BPM into exact PCM frames and snap the switch to
            // the next 4-bar boundary so music_main finishes its current phrase on the beat.
            double fourBarFrames =
                (kBeatsPerFourBarPhrase * 60.0 / kTrackBpm) * static_cast<double>(engineRate);
            ma_uint64 elapsed = (minSwitch > mainStartEngineFrame) ? (minSwitch - mainStartEngineFrame) : 0;
            std::uint64_t phraseIdx = std::max<std::uint64_t>(
                1, static_cast<std::uint64_t>(std::ceil(static_cast<double>(elapsed) / fourBarFrames)));
            switchAt = mainStartEngineFrame +
                       static_cast<ma_uint64>(std::llround(static_cast<double>(phraseIdx) * fourBarFrames));
            ma_sound_set_stop_time_in_pcm_frames(&impl->mainTrack, switchAt);
        }

        switchEngineFrame = static_cast<std::uint64_t>(switchAt);
        switchScheduled = true;

        if (transLoaded && finalTenLoaded && transLengthFrames > 0) {
            // Schedule trans at switchAt and final10 right after trans ends in the same audio timeline.
            ma_uint64 delayFrames = (engineRate > 0 && transSampleRate > 0)
                ? (transLengthFrames * static_cast<std::uint64_t>(engineRate)) /
                  static_cast<std::uint64_t>(transSampleRate)
                : transLengthFrames;

            ma_sound_set_start_time_in_pcm_frames(&impl->transTrack, switchAt);
            ma_sound_set_start_time_in_pcm_frames(&impl->finalTenTrack, switchAt + delayFrames);
            ma_sound_start(&impl->transTrack);
            ma_sound_start(&impl->finalTenTrack);
        } else if (finalTenLoaded) {
            ma_sound_set_start_time_in_pcm_frames(&impl->finalTenTrack, switchAt);
            ma_sound_start(&impl->finalTenTrack);
        } else if (transLoaded) {
            ma_sound_set_start_time_in_pcm_frames(&impl->transTrack, switchAt);
            ma_sound_start(&impl->transTrack);
        }
    } else if (!wantFinalTen && finalTenActive) {
        finalTenActive = false;
        switchScheduled = false;
        switchEngineFrame = 0;
        stopFinalSequence();
        if (mainLoaded) {
            ma_sound_reset_stop_time(&impl->mainTrack);
            if (ma_sound_is_playing(&impl->mainTrack) != MA_TRUE) {
                ma_uint64 lookahead = engineRate / 50;
                ma_sound_stop(&impl->mainTrack);
                mainStartEngineFrame = static_cast<std::uint64_t>(now + lookahead);
                ma_sound_set_start_time_in_pcm_frames(&impl->mainTrack, mainStartEngineFrame);
                ma_sound_seek_to_pcm_frame(&impl->mainTrack, 0);
                ma_sound_start(&impl->mainTrack);
            }
        }
    }

    if (!finalTenActive) {
        blend = 0.0f;
    } else if (switchScheduled) {
        blend = (static_cast<std::uint64_t>(now) >= switchEngineFrame) ? 1.0f : 0.0f;
    } else {
        blend = 1.0f;
    }
    applyVolumes();
}

void MusicSystem::updateEngineSfx(float deltaTime, float carSpeed, bool throttleHeld,
                                  bool boosting, bool drivingActive, bool drifting)
{
    if (!engineReady || (!engineSfxLoaded && !driftSfxLoaded)) return;

    float dt = std::max(0.0f, std::min(deltaTime, 0.1f));
    float targetVol = 0.0f;
    if (drivingActive) {
        if (boosting) {
            targetVol = 0.13f;
        } else if (throttleHeld || std::abs(carSpeed) > 1.5f) {
            targetVol = 0.095f;
        } else {
            targetVol = 0.055f;
        }
    }

    float speedNorm = std::min(1.3f, std::max(0.0f, std::abs(carSpeed) / 36.0f));
    float targetPitch = 0.78f + 0.76f * speedNorm + (boosting ? 0.24f : 0.0f);
    float targetDriftVol = (drivingActive && drifting) ? 0.055f : 0.0f;

    if (dt > 0.0f) {
        float volAlpha = 1.0f - std::exp(-8.0f * dt);
        float pitchAlpha = 1.0f - std::exp(-10.0f * dt);
        float driftAlpha = 1.0f - std::exp(-12.0f * dt);
        engineVolume += (targetVol - engineVolume) * volAlpha;
        enginePitch += (targetPitch - enginePitch) * pitchAlpha;
        driftVolume += (targetDriftVol - driftVolume) * driftAlpha;
    }

    if (engineSfxLoaded) {
        ma_sound_set_volume(&impl->engineSfx, engineVolume * startupFade);
        ma_sound_set_pitch(&impl->engineSfx, enginePitch);
    }
    if (driftSfxLoaded) {
        ma_sound_set_volume(&impl->driftSfx, driftVolume * startupFade);
        ma_sound_set_pitch(&impl->driftSfx, 0.92f + 0.22f * speedNorm);
    }
}

void MusicSystem::playLaser()
{
    if (!engineReady || laserSfxCooldown > 0.0f) return;
    laserSfxCooldown = 0.07f;
    triggerPool(impl->laserPool, 1.0f, startupFade);
}

void MusicSystem::playBoost()
{
    if (!engineReady || boostSfxCooldown > 0.0f) return;
    boostSfxCooldown = 3.0f;
    triggerPool(impl->boostPool, 1.0f, startupFade);
}

void MusicSystem::playCrash()
{
    if (!engineReady || crashSfxCooldown > 0.0f) return;
    crashSfxCooldown = 0.06f;
    triggerPool(impl->crashPool, 1.0f, startupFade);
}

void MusicSystem::playCollect(float pitch)
{
    if (!engineReady) return;
    triggerPool(impl->collectPool, pitch, startupFade);
}

void MusicSystem::setMuted(bool mute)
{
    muted = mute;
    applyVolumes();
}

void MusicSystem::toggleMute()
{
    setMuted(!muted);
}

float MusicSystem::getMainMusicVolume() const
{
    return muted ? 0.0f : (1.0f - blend) * kMusicVolume * startupFade;
}

bool MusicSystem::hasLaserSfx() const { return impl->laserPool.loaded; }
bool MusicSystem::hasBoostSfx() const { return impl->boostPool.loaded; }
bool MusicSystem::hasEngineSfx() const { return engineSfxLoaded; }
bool MusicSystem::hasDriftSfx() const { return driftSfxLoaded; }
bool MusicSystem::hasCrashSfx() const { return impl->crashPool.loaded; }
bool MusicSystem::hasCollectSfx() const { return impl->collectPool.loaded; }

bool MusicSystem::isMainTrackPlaying() const
{
    return mainLoaded && ma_sound_is_playing(&impl->mainTrack) == MA_TRUE;
}

bool MusicSystem::isTransTrackPlaying() const
{
    return transLoaded && ma_sound_is_playing(&impl->transTrack) == MA_TRUE;
}

bool MusicSystem::isFinalTenLoopPlaying() const
{
    return finalTenLoaded && ma_sound_is_playing(&impl->finalTenTrack) == MA_TRUE;
}

std::uint64_t MusicSystem::getEngineFrame() const
{
    return engineReady ? static_cast<std::uint64_t>(ma_engine_get_time_in_pcm_frames(&impl->engine)) : 0;
}

void MusicSystem::advanceOfflineFrames(std::uint64_t frames)
{
    if (!engineReady || frames == 0) return;
    constexpr std::uint64_t chunk = 1024;
    std::vector<float> discard(chunk * 2, 0.0f);
    std::uint64_t remaining = frames;
    while (remaining > 0) {
        std::uint64_t n = std::min(remaining, chunk);
        ma_engine_read_pcm_frames(&impl->engine, discard.data(), n, nullptr);
        remaining -= n;
    }
}

void MusicSystem::applyVolumes()
{
    float musicScale = muted ? 0.0f : (kMusicVolume * startupFade);
    if (mainLoaded) {
        ma_sound_set_volume(&impl->mainTrack, (1.0f - blend) * musicScale);
    }
    if (transLoaded) {
        ma_sound_set_volume(&impl->transTrack, finalTenActive ? musicScale : 0.0f);
    }
    if (finalTenLoaded) {
        ma_sound_set_volume(&impl->finalTenTrack, finalTenActive ? musicScale : 0.0f);
    }
    updatePoolVolumes(impl->laserPool, startupFade);
    updatePoolVolumes(impl->boostPool, startupFade);
    updatePoolVolumes(impl->crashPool, startupFade);
    updatePoolVolumes(impl->collectPool, startupFade);
    if (engineSfxLoaded) {
        ma_sound_set_volume(&impl->engineSfx, engineVolume * startupFade);
    }
    if (driftSfxLoaded) {
        ma_sound_set_volume(&impl->driftSfx, driftVolume * startupFade);
    }
}
