#include "analysis_worker.h"

#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

namespace gt::engine {

AnalysisWorker::AnalysisWorker(SampleRing& samples, TimingRing& timing, sem_t& hopAvailable,
                               gt::common::Seqlock<gt::dsp::PitchReading>& published,
                               const std::atomic<int>& lockedString, float sampleRate
#if defined(GT_ENABLE_RECORDING)
                               , const std::atomic<Recorder*>& recorder
#endif
                               )
    : samples_(samples),
      timing_(timing),
      hopAvailable_(hopAvailable),
      published_(published),
      lockedString_(lockedString),
#if defined(GT_ENABLE_RECORDING)
      recorder_(recorder),
#endif
      pipeline_(sampleRate) {}

AnalysisWorker::~AnalysisWorker() { stop(); }

void AnalysisWorker::start() {
    if (thread_.joinable()) return;
    stopRequested_ = false;
    thread_ = std::thread([this] { run(); });
}

void AnalysisWorker::stop() {
    if (!thread_.joinable()) return;
    stopRequested_ = true;
    sem_post(&hopAvailable_);  // wake the worker so it sees the flag
    thread_.join();
}

void AnalysisWorker::run() {
    // Best effort: a lower nice value keeps the worker ahead of ordinary app threads. Failure
    // is not an error; the audio callback is the thread that must not be late.
    setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), -16);

    constexpr size_t kHop = gt::dsp::TunerPipeline::kHopSamples;
    float hop[kHop];
    uint64_t frame = 0;

    while (!stopRequested_) {
        // Timed wait so a stop request is noticed even if no audio arrives.
        timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_nsec += 50'000'000;
        if (deadline.tv_nsec >= 1'000'000'000) {
            deadline.tv_sec += 1;
            deadline.tv_nsec -= 1'000'000'000;
        }
        sem_timedwait(&hopAvailable_, &deadline);

        // Collapse any extra posts; the ring is drained below regardless of the count.
        while (sem_trywait(&hopAvailable_) == 0) {
        }

        // Timing entries are consumed by latency measurement (T040); keep the ring from filling.
        timing_.skip(timing_.readAvailable());

        while (!stopRequested_ && samples_.readAvailable() >= kHop) {
            samples_.read(hop, kHop);
#if defined(GT_ENABLE_RECORDING)
            if (Recorder* r = recorder_.load(std::memory_order_acquire)) r->append(hop, kHop);
#endif

            // The lock is applied between hops; a change resets the pipeline to Resting, which
            // the UI must see.
            const int lock = lockedString_.load(std::memory_order_relaxed);
            if (lock != pipeline_.lockedString()) {
                pipeline_.setLockedString(lock);
                published_.store(pipeline_.reading());
            }

            if (pipeline_.processHop(hop, frame)) {
                published_.store(pipeline_.reading());
            }
            frame += kHop;
        }
    }
}

}  // namespace gt::engine
