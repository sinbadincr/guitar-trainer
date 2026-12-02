#include "audio_input.h"

#include <time.h>

namespace gt::engine {

namespace {

int64_t monotonicNs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

constexpr int32_t kSampleRate = 48000;

}  // namespace

// Oboe keeps the callback object alive through shared_ptr and may call the error callback on a
// thread of its own after close(). The owner pointer is cleared under the mutex before the
// AudioInput goes away, so a late callback finds nothing to call.
class AudioInput::Callbacks : public oboe::AudioStreamDataCallback,
                              public oboe::AudioStreamErrorCallback {
public:
    explicit Callbacks(AudioInput* owner) : owner_(owner) {}

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* audioData,
                                          int32_t numFrames) override {
        // Real-time thread: no allocation, locks, JNI, logging or file I/O.
        AudioInput* in = owner_.load(std::memory_order_acquire);
        if (in == nullptr) return oboe::DataCallbackResult::Stop;

        const auto* data = static_cast<const float*>(audioData);
        const size_t frames = static_cast<size_t>(numFrames);

        const CallbackTiming timing{in->framesDelivered_, monotonicNs()};
        const size_t written = in->samples_.write(data, frames);
        if (written < frames) {
            in->overflows_.fetch_add(static_cast<int>(frames - written), std::memory_order_relaxed);
        }
        in->framesDelivered_ += frames;
        in->timing_.write(&timing, 1);

        if (in->samples_.readAvailable() >= in->hopSamples_) sem_post(&in->hopAvailable_);
        return oboe::DataCallbackResult::Continue;
    }

    void onErrorAfterClose(oboe::AudioStream*, oboe::Result error) override {
        if (error != oboe::Result::ErrorDisconnected) return;
        std::lock_guard<std::mutex> lock(detachMutex_);
        AudioInput* in = owner_.load(std::memory_order_acquire);
        if (in != nullptr) in->handleDisconnect();
    }

    void detach() {
        std::lock_guard<std::mutex> lock(detachMutex_);
        owner_.store(nullptr, std::memory_order_release);
    }

private:
    std::atomic<AudioInput*> owner_;
    std::mutex detachMutex_;
};

AudioInput::AudioInput(SampleRing& samples, TimingRing& timing, sem_t& hopAvailable,
                       size_t hopSamples)
    : samples_(samples),
      timing_(timing),
      hopAvailable_(hopAvailable),
      hopSamples_(hopSamples),
      callbacks_(std::make_shared<Callbacks>(this)) {}

AudioInput::~AudioInput() {
    close();
    callbacks_->detach();
}

int AudioInput::open() {
    std::lock_guard<std::mutex> lock(mutex_);
    closing_ = false;
    framesDelivered_ = 0;
    overflows_ = 0;
    return static_cast<int>(openLocked());
}

oboe::Result AudioInput::openLocked() {
    // Preference order: Unprocessed before VoiceRecognition (no AGC or noise suppression),
    // Exclusive before Shared (lower latency).
    const oboe::InputPreset presets[] = {oboe::InputPreset::Unprocessed,
                                         oboe::InputPreset::VoiceRecognition};
    const oboe::SharingMode modes[] = {oboe::SharingMode::Exclusive, oboe::SharingMode::Shared};

    oboe::Result result = oboe::Result::ErrorInternal;
    for (oboe::InputPreset preset : presets) {
        for (oboe::SharingMode mode : modes) {
            oboe::AudioStreamBuilder builder;
            builder.setDirection(oboe::Direction::Input)
                ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
                ->setSharingMode(mode)
                ->setSampleRate(kSampleRate)
                ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
                ->setChannelCount(oboe::ChannelCount::Mono)
                ->setFormat(oboe::AudioFormat::Float)
                ->setInputPreset(preset)
                ->setDataCallback(callbacks_)
                ->setErrorCallback(callbacks_);
            result = builder.openStream(stream_);
            if (result != oboe::Result::OK) continue;

            result = stream_->requestStart();
            if (result == oboe::Result::OK) {
                path_ = stream_->getSharingMode() == oboe::SharingMode::Exclusive
                            ? InputPath::Exclusive
                            : InputPath::Shared;
                lastOpenError_ = 0;
                healthy_ = true;
                return result;
            }
            stream_->close();
            stream_.reset();
        }
    }
    path_ = InputPath::None;
    lastOpenError_ = static_cast<int>(result);
    healthy_ = false;
    return result;
}

void AudioInput::handleDisconnect() {
    // Headset plugged, microphone taken by another app, device route changed: open again.
    if (closing_) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (closing_) return;
    healthy_ = false;
    stream_.reset();
    openLocked();
}

void AudioInput::close() {
    closing_ = true;
    std::lock_guard<std::mutex> lock(mutex_);
    healthy_ = false;
    if (stream_) {
        stream_->stop();
        stream_->close();
        stream_.reset();
    }
    path_ = InputPath::None;
}

InputInfo AudioInput::info() {
    std::lock_guard<std::mutex> lock(mutex_);
    InputInfo i;
    i.path = path_;
    i.healthy = healthy_;
    i.lastOpenError = lastOpenError_;
    i.ringOverflows = overflows_.load(std::memory_order_relaxed);
    if (stream_) {
        i.sampleRate = stream_->getSampleRate();
        i.burstFrames = stream_->getFramesPerBurst();
        const auto xruns = stream_->getXRunCount();
        i.xruns = xruns ? xruns.value() : 0;
    }
    return i;
}

}  // namespace gt::engine
