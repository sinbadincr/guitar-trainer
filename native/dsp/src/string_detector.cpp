#include "gt/dsp/string_detector.h"

#include <algorithm>
#include <cmath>

namespace gt::dsp {

namespace {

constexpr int kMaxSubharmonic = 5;
constexpr int kMaxShorterPeriodDivisor = 40;
constexpr double kMinCheckedLag = 40.0;        // samples (1.2 kHz); below, the first NSDF lobe is still falling
constexpr float kShorterPeriodClarity = 0.85f;
// The harmonic-energy check needs the full window: a Hann window of L samples resolves partials
// about 2 * 48000 / L Hz apart, and the partials of E2 are 82 Hz apart, so only L >= about 1300
// keeps a strong partial out of its neighbours' bins. A shorter frame waits.
constexpr size_t kMinEnergyFrame = 1300;
// Peaks within this of the highest one count as equally tall. The NSDF peak of a short lag is
// lowered by the attack noise and by a resonance ringing; the harmonic-energy check below, not the
// peak height, decides whether the shorter lag is really another string.
constexpr float kTieMargin = 0.10f;
// A string is treated as a possible harmonic of a lower one only when the implied lower pitch is
// within this many cents of that string's target. Beyond it the hypothesis is rare (a string 100
// cents or more out of tune) and would make D3 and G3 wait for a long frame for nothing.
constexpr double kHypothesisWindowCents = 130.0;
constexpr int kEnergyPartials = 8;
// Bins around a partial that count as that partial. Zero: a wider search would reach into the
// main lobe of a neighbouring partial (the window resolves only about 145 Hz, partials of E2 are 82 Hz apart).
constexpr long kBinRadius = 0;
constexpr size_t kInterpolationMargin = 2;  // lags kept free at the end of the NSDF

}  // namespace

// Is there a clear period shorter than `lag`, at a sub-multiple of it that belongs to no string?
// Then the sound is a higher pitch than any string can make (a 400 Hz tone also repeats every
// 480 samples, which is the lag of A2), and the string found at the longer lag is not real. A
// sub-multiple that falls inside a string's window is left to the harmonic check instead.
bool StringDetector::hasShorterPeriodOutsideWindows(double lag, size_t maxLag) const {
    const std::vector<float>& y = nsdf_.nsdf();

    // A clear period shorter than every string's shortest lag: the sound is higher than E4 plus the
    // window, whatever longer lags it also repeats at.
    const size_t shortest = static_cast<size_t>(std::floor(lagRange(openStringAt(kOpenStringCount - 1), sampleRate_).minLag)) - 2;
    for (size_t l = static_cast<size_t>(kMinCheckedLag); l < shortest && l + 1 <= maxLag; ++l) {
        if (y[l] >= kShorterPeriodClarity && y[l] >= y[l - 1] && y[l] >= y[l + 1]) return true;
    }

    for (int m = 2; m <= kMaxShorterPeriodDivisor; ++m) {
        const double target = lag / m;
        if (target < kMinCheckedLag) break;
        bool insideWindow = false;
        for (size_t i = 0; i < kOpenStringCount && !insideWindow; ++i) {
            const LagRange r = lagRange(openStringAt(i), sampleRate_);
            insideWindow = target >= r.minLag - 2.0 && target <= r.maxLag + 2.0;
        }
        if (insideWindow) continue;
        const long centre = std::lround(target);
        float peak = 0.0f;
        for (long l = centre - 2; l <= centre + 2; ++l) {
            if (l < 2 || static_cast<size_t>(l) + 1 > maxLag) continue;
            const size_t i = static_cast<size_t>(l);
            // A peak, not just a high value on a slope.
            if (y[i] >= y[i - 1] && y[i] >= y[i + 1]) peak = std::max(peak, y[i]);
        }
        if (peak >= kShorterPeriodClarity) return true;
    }
    return false;
}

StringDetector::StringDetector(float sampleRate) : sampleRate_(sampleRate), nsdf_(sampleRate) {}

// The highest NSDF peak inside one string's lag window, with parabolic interpolation. Peaks that
// touch the end of the computed lags are not peaks yet.
StringDetector::Peak StringDetector::findPeak(size_t stringIndex, size_t maxLag) const {
    Peak best;
    const LagRange range = lagRange(openStringAt(stringIndex), sampleRate_);
    const size_t lo = static_cast<size_t>(std::ceil(range.minLag));
    const size_t hi = std::min(static_cast<size_t>(std::floor(range.maxLag)),
                               maxLag > kInterpolationMargin ? maxLag - 1 : 0);
    if (lo < 2 || lo >= hi) return best;

    const std::vector<float>& y = nsdf_.nsdf();
    for (size_t i = lo; i <= hi; ++i) {
        if (!(y[i] >= y[i - 1] && y[i] > y[i + 1])) continue;
        const float a = y[i - 1];
        const float b = y[i];
        const float c = y[i + 1];
        const float denom = a - 2.0f * b + c;
        double lag = static_cast<double>(i);
        float value = b;
        if (denom < -1e-12f) {
            const float d = 0.5f * (a - c) / denom;
            lag += d;
            value = b - 0.25f * (a - c) * d;
        }
        if (!best.found || value > best.value) {
            best.found = true;
            best.lag = lag;
            best.value = std::min(value, 1.0f);
        }
    }
    return best;
}

// Share of the harmonic energy (partials 1 .. 8 of `fundamentalHz`) that sits at partials which
// are not multiples of m. A lower string of pitch f/m has such partials; a string of pitch f does
// not. Read from the shared FFT, the maximum of three bins around each partial.
float StringDetector::foreignEnergy(double fundamentalHz, int m) {
    if (!windowedReady_) {
        nsdf_.frame().computeWindowedSpectrum();
        windowedReady_ = true;
    }
    const float* spectrum = nsdf_.frame().windowedSpectrum();
    const double binHz = static_cast<double>(sampleRate_) / SpectralFrame::kFftSize;
    const size_t lastBin = SpectralFrame::kFftSize / 2 - 1;

    double all = 0.0;
    double foreign = 0.0;
    for (int k = 1; k <= kEnergyPartials; ++k) {
        const long centre = std::lround(k * fundamentalHz / binHz);
        double power = 0.0;
        for (long b = centre - kBinRadius; b <= centre + kBinRadius; ++b) {
            if (b < 1 || static_cast<size_t>(b) > lastBin) continue;
            const double re = spectrum[2 * b];
            const double im = spectrum[2 * b + 1];
            power = std::max(power, re * re + im * im);
        }
        all += power;
        if (k % m != 0) foreign += power;
    }
    return all > 0.0 ? static_cast<float>(foreign / all) : 0.0f;
}

StringResult StringDetector::decideAuto(size_t maxLag, bool* waiting) {
    *waiting = false;

    // Candidates are the strings whose peak clears the clarity bar. Any periodic sound has peaks
    // of nearly equal height at multiples of its period, so among the strings within a small margin
    // of the highest peak the one with the shortest lag (the highest string) wins; a lower string
    // wins only when its peak is clearly higher, or when the harmonic check below proves it.
    float highest = 0.0f;
    for (size_t i = 0; i < kOpenStringCount; ++i) {
        if (peaks_[i].found && peaks_[i].value >= kMinClarity) highest = std::max(highest, peaks_[i].value);
    }
    if (highest <= 0.0f) return {};
    int best = -1;
    for (int i = static_cast<int>(kOpenStringCount) - 1; i >= 0; --i) {
        if (peaks_[i].found && peaks_[i].value >= kMinClarity && peaks_[i].value >= highest - kTieMargin) {
            best = i;
            break;
        }
    }

    // Could the winner be a harmonic of a lower string? Check each lower string it could hide.
    bool changed = true;
    while (changed && best > 0) {
        changed = false;
        const double hz = static_cast<double>(sampleRate_) / peaks_[best].lag;
        for (int m = 2; m <= kMaxSubharmonic; ++m) {
            const StringMatch lower = nearestString(hz / m);
            if (lower.string == 0 || std::fabs(lower.cents) > kHypothesisWindowCents) continue;
            const size_t lowerIndex = static_cast<size_t>(6 - lower.string);
            if (lowerIndex >= static_cast<size_t>(best)) continue;

            // m periods of the winner must fit twice in the frame before the lower string can be
            // seen or ruled out.
            const double needed = m * peaks_[best].lag + kInterpolationMargin + 1;
            if (static_cast<double>(maxLag) < needed || nsdf_.frame().length() < kMinEnergyFrame) {
                *waiting = true;
                return {};
            }
            const Peak& low = peaks_[lowerIndex];
            if (!low.found || low.value < kLowerStringClarity) continue;

            const float foreign = foreignEnergy(hz / m, m);
            const bool energy = foreign >= kMinForeignEnergy;
            if (energy) {
                best = static_cast<int>(lowerIndex);
                changed = true;
                break;
            }
        }
    }

    if (hasShorterPeriodOutsideWindows(peaks_[best].lag, maxLag)) return {};

    StringResult r;
    r.valid = true;
    r.string = openStringAt(static_cast<size_t>(best)).number;
    r.frequencyHz = static_cast<double>(sampleRate_) / peaks_[best].lag;
    r.cents = static_cast<float>(centsFromTarget(openStringAt(static_cast<size_t>(best)), r.frequencyHz));
    r.clarity = peaks_[best].value;
    return r;
}

StringResult StringDetector::detect(const float* samples, size_t count, int lockedString) {
    const size_t n = std::min(count, SpectralFrame::kWindowSize);
    const size_t maxLag = std::min(n / 2, SpectralFrame::kFftSize - n - 1);
    if (maxLag < 16) return {};
    if (!nsdf_.computeNsdf(samples, n, maxLag)) return {};
    windowedReady_ = false;

    for (size_t i = 0; i < kOpenStringCount; ++i) peaks_[i] = findPeak(i, maxLag);

    bool waiting = false;
    StringResult automatic = decideAuto(maxLag, &waiting);
    if (lockedString == 0) {
        automatic.waiting = waiting;
        return automatic;
    }

    // Locked mode: only the locked string may be reported.
    StringResult none;
    none.waiting = waiting;
    const OpenString* locked = openStringByNumber(lockedString);
    if (locked == nullptr) return none;
    if (automatic.valid && automatic.string == lockedString) return automatic;
    if (waiting) return none;

    const size_t lockedIndex = static_cast<size_t>(6 - lockedString);
    const Peak& own = peaks_[lockedIndex];
    if (!own.found || own.value < kMinClarity) return none;

    // The automatic decision named another string. That is acceptable only when it is a harmonic of
    // the locked string: the locked string's own partials are then present.
    if (automatic.valid) {
        const double lockedHz = static_cast<double>(sampleRate_) / own.lag;
        bool harmonic = false;
        for (int m = 2; m <= kMaxSubharmonic && !harmonic; ++m) {
            const StringMatch match = nearestString(lockedHz * m);
            if (match.string == automatic.string && foreignEnergy(lockedHz, m) >= kMinLockedForeignEnergy) {
                harmonic = true;
            }
        }
        if (!harmonic) return none;
    }

    StringResult r;
    r.valid = true;
    r.string = lockedString;
    r.frequencyHz = static_cast<double>(sampleRate_) / own.lag;
    r.cents = static_cast<float>(centsFromTarget(*locked, r.frequencyHz));
    r.clarity = own.value;
    return r;
}

}  // namespace gt::dsp
