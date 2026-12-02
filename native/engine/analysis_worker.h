#pragma once

#include <semaphore.h>

#include <atomic>
#include <thread>

#include "audio_input.h"
#include "gt/common/seqlock.h"
#include "gt/dsp/pitch_reading.h"
#include "gt/dsp/tuner_pipeline.h"

namespace gt::engine {

// Raised-priority thread that waits for the audio callback's semaphore, drains whole hops from
// the sample ring into the TunerPipeline and publishes each new PitchReading through the seqlock
// (research R5). It is the only consumer of the sample and timing rings while running.
class AnalysisWorker {
public:
    AnalysisWorker(SampleRing& samples, TimingRing& timing, sem_t& hopAvailable,
                   gt::common::Seqlock<gt::dsp::PitchReading>& published, float sampleRate);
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
    gt::dsp::TunerPipeline pipeline_;

    std::atomic<bool> stopRequested_{false};
    std::thread thread_;
};

}  // namespace gt::engine
