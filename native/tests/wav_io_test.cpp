#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "gt/common/wav_io.h"

using gt::common::readFloatWav;
using gt::common::writeFloatWav;

namespace {
std::string tempPath(const char* name) { return std::string(::testing::TempDir()) + name; }
}  // namespace

TEST(WavIo, RoundTripKeepsSamplesAndRate) {
    std::vector<float> samples(5000);
    for (size_t i = 0; i < samples.size(); ++i) samples[i] = std::sin(0.01f * static_cast<float>(i)) * 0.7f;
    const std::string path = tempPath("roundtrip.wav");
    ASSERT_TRUE(writeFloatWav(path, samples.data(), samples.size(), 48000));

    std::vector<float> back;
    uint32_t rate = 0;
    ASSERT_TRUE(readFloatWav(path, back, rate));
    EXPECT_EQ(rate, 48000u);
    ASSERT_EQ(back.size(), samples.size());
    for (size_t i = 0; i < samples.size(); ++i) ASSERT_EQ(back[i], samples[i]);
    std::remove(path.c_str());
}

TEST(WavIo, HeaderIsFloatMono32BitWithCorrectSizes) {
    std::vector<float> samples(100, 0.25f);
    const std::string path = tempPath("header.wav");
    ASSERT_TRUE(writeFloatWav(path, samples.data(), samples.size(), 44100));

    std::FILE* f = std::fopen(path.c_str(), "rb");
    ASSERT_NE(f, nullptr);
    unsigned char h[44];
    ASSERT_EQ(std::fread(h, 1, 44, f), 44u);
    std::fclose(f);
    auto u32 = [&](int o) { return h[o] | (h[o + 1] << 8) | (h[o + 2] << 16) | (static_cast<uint32_t>(h[o + 3]) << 24); };
    auto u16 = [&](int o) { return h[o] | (h[o + 1] << 8); };
    EXPECT_EQ(std::string(reinterpret_cast<char*>(h), 4), "RIFF");
    EXPECT_EQ(u32(4), 36u + 400u);
    EXPECT_EQ(std::string(reinterpret_cast<char*>(h + 8), 4), "WAVE");
    EXPECT_EQ(u16(20), 3);   // IEEE float
    EXPECT_EQ(u16(22), 1);   // mono
    EXPECT_EQ(u32(24), 44100u);
    EXPECT_EQ(u32(28), 44100u * 4u);
    EXPECT_EQ(u16(34), 32);
    EXPECT_EQ(std::string(reinterpret_cast<char*>(h + 36), 4), "data");
    EXPECT_EQ(u32(40), 400u);
    std::remove(path.c_str());
}

TEST(WavIo, EmptyRecordingIsValid) {
    const std::string path = tempPath("empty.wav");
    ASSERT_TRUE(writeFloatWav(path, nullptr, 0, 48000));
    std::vector<float> back{1.0f};
    uint32_t rate = 0;
    ASSERT_TRUE(readFloatWav(path, back, rate));
    EXPECT_TRUE(back.empty());
    std::remove(path.c_str());
}

TEST(WavIo, RejectsOtherFormatsAndMissingFiles) {
    std::vector<float> back;
    uint32_t rate = 0;
    EXPECT_FALSE(readFloatWav(tempPath("does_not_exist.wav"), back, rate));

    const std::string path = tempPath("notwav.wav");
    std::FILE* f = std::fopen(path.c_str(), "wb");
    ASSERT_NE(f, nullptr);
    std::fputs("this is not a wav file at all", f);
    std::fclose(f);
    EXPECT_FALSE(readFloatWav(path, back, rate));
    std::remove(path.c_str());
}

TEST(WavIo, WriteFailsForAnUnwritablePath) {
    std::vector<float> samples(10, 0.0f);
    EXPECT_FALSE(writeFloatWav("/nonexistent_dir_for_gt/x.wav", samples.data(), samples.size(), 48000));
}
