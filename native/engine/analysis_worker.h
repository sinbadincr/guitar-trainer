#pragma once

#include <semaphore.h>

#include <atomic>
#include <thread>

#include "audio_input.h"
#include "gt/common/seqlock.h"
#include "gt/dsp/pitch_reading.h"
#include "gt/dsp/tuner_pipeline.h"

#if defined(GT_ENABLE_RECORDING)
#include "recorder.h"
#endif

namespace gt::engine {

// Raised-priority thread that waits for the audio callback's semaphore, drains whole hops from
// the sample ring into the TunerPipeline and publishes each new PitchReading through the seqlock
// (research R5). It is the only consumer of the sample and timing rings while running.
class AnalysisWorker {
public:
    AnalysisWorker(SampleRing& samples, TimingRing& timing, sem_t& hopAvailable,
                   gt::common::Seqlock<gt::dsp::PitchReading>& published,
                   const std::atomic<int>& lockedString, float sampleRate
#if defined(GT_ENABLE_RECORDING)
                   , const std::atomic<Recorder*>& recorder
#endif
    );
    ~AnalysisWorker();  // stops and joins

    AnalysisWorker(const AnalysisWorker&) = delete;
    AnalysisWorker& operator=(const AnalysisWorker&) = delete;

    void start();
    void stop();  // idempotent

private:
    void run();

    SampleRing& samples_;
    TimingRing& timing_;
    sem_t& hopAvailable_;
    gt::common::Seqlock<gt::dsp::PitchReading>& published_;
    const std::atomic<int>& lockedString_;  // written by the UI thread, read once per hop
#if defined(GT_ENABLE_RECORDING)
    const std::atomic<Recorder*>& recorder_;  // debug builds only
#endif
    gt::dsp::TunerPipeline pipeline_;

    std::atomic<bool> stopRequested_{false};
    std::thread thread_;
};

}  // namespace gt::engine
