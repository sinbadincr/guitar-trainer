#include "audio_engine.h"

#include <algorithm>

#include <oboe/Oboe.h>

namespace gt::engine {

namespace {
constexpr size_t kSampleRingSize = 8192;
constexpr size_t kTimingRingSize = 64;
constexpr float kExpectedSampleRate = 48000.0f;
}  // namespace

AudioEngine::AudioEngine() : samples_(kSampleRingSize), timing_(kTimingRingSize) {
    sem_init(&hopAvailable_, 0, 0);
}

AudioEngine::~AudioEngine() {
    stop();
    sem_destroy(&hopAvailable_);
}

int AudioEngine::start(bool measure) {
    if (running_) return kStartAlreadyStarted;
    measure_ = measure;

    // No thread uses the rings now, so this thread may act as their consumer to start clean.
    samples_.skip(samples_.readAvailable());
    timing_.skip(timing_.readAvailable());
    while (sem_trywait(&hopAvailable_) == 0) {
    }
    published_.store(gt::dsp::PitchReading{});
    lastReadSeq_ = 0;
    lockedString_.store(0, std::memory_order_relaxed);

    input_ = std::make_unique<AudioInput>(samples_, timing_, hopAvailable_,
                                          gt::dsp::TunerPipeline::kHopSamples);
    const int result = input_->open();
    if (result != static_cast<int>(oboe::Result::OK)) {
        input_.reset();
        return result == static_cast<int>(oboe::Result::ErrorNoService) ? kStartNoInputDevice
                                                                         : kStartOpenFailed;
    }

    const int rate = input_->info().sampleRate;
    worker_ = std::make_unique<AnalysisWorker>(
        samples_, timing_, hopAvailable_, published_, lockedString_,
        rate > 0 ? static_cast<float>(rate) : kExpectedSampleRate
#if defined(GT_ENABLE_RECORDING)
        , recorder_
#endif
    );
    worker_->start();
    running_ = true;
    return kStartOk;
}

void AudioEngine::stop() {
    // Order matters: no more callbacks first, then the consumer, then (by the caller) the
    // storage they shared.
    if (input_) input_->close();
    if (worker_) worker_->stop();
    worker_.reset();
    input_.reset();
    running_ = false;
    lockedString_.store(0, std::memory_order_relaxed);  // the lock ends with the foreground (FR-030)
}

void AudioEngine::setLockedString(int string) {
    lockedString_.store((string >= 1 && string <= 6) ? string : 0, std::memory_order_relaxed);
}

bool AudioEngine::readLatest(gt::dsp::PitchReading& out) {
    out = published_.load();
    const bool changed = out.seq != lastReadSeq_;
    lastReadSeq_ = out.seq;
    return changed;
}

EngineStatus AudioEngine::status() {
    EngineStatus s;
    s.lockedString = lockedString_.load(std::memory_order_relaxed);
    if (!running_ || !input_) {
        s.state = kEngineStopped;
        return s;
    }
    s.input = input_->info();
    s.state = s.input.healthy ? kEngineRunning : kEngineUnavailable;
    return s;
}

}  // namespace gt::engine

#if defined(GT_ENABLE_RECORDING)
namespace gt::engine {

int AudioEngine::startRecording(const std::string& path) {
    if (!running_) return 1;
    if (!recorderStorage_) {
        const uint32_t rate = static_cast<uint32_t>(std::max(input_->info().sampleRate, 1));
        recorderStorage_ = std::make_unique<Recorder>(static_cast<size_t>(rate) * 180, rate);  // 3 minutes
    }
    recordingPath_ = path;
    recorderStorage_->start();
    recorder_.store(recorderStorage_.get(), std::memory_order_release);
    return 0;
}

int AudioEngine::stopRecording() {
    if (!recorderStorage_ || !recorderStorage_->active()) return 1;
    recorderStorage_->stop();
    return recorderStorage_->save(recordingPath_) ? 0 : 2;
}

}  // namespace gt::engine
#endif
