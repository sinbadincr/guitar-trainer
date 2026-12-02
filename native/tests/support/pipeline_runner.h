#pragma once

#include <cstdint>
#include <vector>

#include "gt/dsp/tuner_pipeline.h"

namespace gt::testing {

// Feeds a signal through a TunerPipeline one hop at a time and records every publish.
struct PipelineTrace {
    struct Event {
        uint64_t endFrame;  // frame after the last sample of the hop that produced it
        gt::dsp::PitchReading reading;
    };
    std::vector<Event> events;
    gt::dsp::PitchReading last;
    uint64_t frames = 0;
};

inline PipelineTrace runPipeline(gt::dsp::TunerPipeline& pipeline, const std::vector<float>& signal) {
    constexpr size_t kHop = gt::dsp::TunerPipeline::kHopSamples;
    PipelineTrace trace;
    for (size_t pos = 0; pos + kHop <= signal.size(); pos += kHop) {
        if (pipeline.processHop(signal.data() + pos, trace.frames)) {
            trace.events.push_back({trace.frames + kHop, pipeline.reading()});
        }
        trace.frames += kHop;
    }
    trace.last = pipeline.reading();
    return trace;
}

inline std::vector<float> withLeadingSilence(const std::vector<float>& signal, size_t samples) {
    std::vector<float> out(samples, 0.0f);
    out.insert(out.end(), signal.begin(), signal.end());
    return out;
}

}  // namespace gt::testing
