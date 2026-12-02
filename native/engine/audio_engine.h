#pragma once

#include <semaphore.h>

#include <memory>

#include "analysis_worker.h"
#include "audio_input.h"
#include "gt/common/seqlock.h"
#include "gt/dsp/pitch_reading.h"

namespace gt::engine {

// Status codes returned by start() (contracts/jni-bridge.md).
enum StartStatus : int {
    kStartOk = 0,
    kStartPermissionMissing = 1,
    kStartNoInputDevice = 2,
    kStartOpenFailed = 3,
    kStartAlreadyStarted = 4,
};

// Engine state reported by status().
enum EngineState : int {
    kEngineStopped = 0,
    kEngineRunning = 1,
    kEngineUnavailable = 2,  // stream failed to open, or a disconnect could not be recovered
};

struct EngineStatus {
    EngineState state = kEngineStopped;
    InputInfo input;
};

// Owns the rings, the semaphore, the seqlock, the analysis worker and the input stream.
//
// Members are declared so that destruction runs in the order data-model.md requires: the
// stream is closed and the worker joined (explicitly, in stop()) before the ring, semaphore and
// seqlock they use are destroyed.
class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // Control thread (main). `measure` enables latency stamps, handled by later tasks.
    int start(bool measure);
    void stop();  // idempotent

    // UI thread. Copies the latest reading; returns true if seq changed since the last call.
    bool readLatest(gt::dsp::PitchReading& out);

    EngineStatus status();

private:
    SampleRing samples_;
    TimingRing timing_;
    sem_t hopAvailable_;
    gt::common::Seqlock<gt::dsp::PitchReading> published_;

    std::unique_ptr<AudioInput> input_;
    std::unique_ptr<AnalysisWorker> worker_;
    bool running_ = false;
    bool measure_ = false;
    uint64_t lastReadSeq_ = 0;  // UI thread only
};

}  // namespace gt::engine
