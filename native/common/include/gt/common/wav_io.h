#pragma once

// Float WAV reading and writing for reference recordings (contracts/recording-format.md):
// RIFF/WAVE, format tag 3 (IEEE float), 32-bit, mono. Header-only, no Android dependencies, shared
// by the recorder in the app and by gt_eval on the host.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace gt::common {

namespace wav_detail {

inline void put32(std::FILE* f, uint32_t v) {
    const unsigned char b[4] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8),
                                static_cast<unsigned char>(v >> 16), static_cast<unsigned char>(v >> 24)};
    std::fwrite(b, 1, 4, f);
}
inline void put16(std::FILE* f, uint16_t v) {
    const unsigned char b[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8)};
    std::fwrite(b, 1, 2, f);
}
inline bool get32(std::FILE* f, uint32_t& v) {
    unsigned char b[4];
    if (std::fread(b, 1, 4, f) != 4) return false;
    v = static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) | (static_cast<uint32_t>(b[2]) << 16) |
        (static_cast<uint32_t>(b[3]) << 24);
    return true;
}
inline bool get16(std::FILE* f, uint16_t& v) {
    unsigned char b[2];
    if (std::fread(b, 1, 2, f) != 2) return false;
    v = static_cast<uint16_t>(b[0] | (b[1] << 8));
    return true;
}

}  // namespace wav_detail

// Writes mono 32-bit float samples. Returns false if the file cannot be written completely.
inline bool writeFloatWav(const std::string& path, const float* samples, size_t count, uint32_t sampleRate) {
    using namespace wav_detail;
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    const uint32_t dataBytes = static_cast<uint32_t>(count * sizeof(float));
    std::fwrite("RIFF", 1, 4, f);
    put32(f, 36 + dataBytes);
    std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f);
    put32(f, 16);
    put16(f, 3);  // IEEE float
    put16(f, 1);  // mono
    put32(f, sampleRate);
    put32(f, sampleRate * sizeof(float));
    put16(f, sizeof(float));
    put16(f, 32);
    std::fwrite("data", 1, 4, f);
    put32(f, dataBytes);
    const size_t written = count > 0 ? std::fwrite(samples, sizeof(float), count, f) : 0;
    const bool closed = std::fclose(f) == 0;
    return written == count && closed;
}

// Reads a mono 32-bit float WAV. Returns false on any other format or a truncated file.
inline bool readFloatWav(const std::string& path, std::vector<float>& samples, uint32_t& sampleRate) {
    using namespace wav_detail;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) return false;
    bool ok = false;
    char tag[4];
    uint32_t size = 0;
    if (std::fread(tag, 1, 4, f) == 4 && std::memcmp(tag, "RIFF", 4) == 0 && get32(f, size) &&
        std::fread(tag, 1, 4, f) == 4 && std::memcmp(tag, "WAVE", 4) == 0) {
        bool haveFormat = false;
        uint16_t format = 0, channels = 0, bits = 0;
        for (;;) {
            uint32_t chunk = 0;
            if (std::fread(tag, 1, 4, f) != 4 || !get32(f, chunk)) break;
            if (std::memcmp(tag, "fmt ", 4) == 0) {
                uint32_t rate = 0, byteRate = 0;
                uint16_t align = 0;
                if (!get16(f, format) || !get16(f, channels) || !get32(f, rate) || !get32(f, byteRate) ||
                    !get16(f, align) || !get16(f, bits)) {
                    break;
                }
                sampleRate = rate;
                haveFormat = true;
                if (chunk > 16) std::fseek(f, static_cast<long>(chunk - 16), SEEK_CUR);
            } else if (std::memcmp(tag, "data", 4) == 0) {
                if (!haveFormat || format != 3 || channels != 1 || bits != 32) break;
                samples.resize(chunk / sizeof(float));
                ok = std::fread(samples.data(), sizeof(float), samples.size(), f) == samples.size();
                break;
            } else {
                std::fseek(f, static_cast<long>(chunk + (chunk & 1u)), SEEK_CUR);
            }
        }
    }
    std::fclose(f);
    return ok;
}

}  // namespace gt::common
