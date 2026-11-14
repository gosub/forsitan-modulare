// medulla/fileio.hpp - reading audio files (WAV, FLAC, MP3), resampling, writing WAV
// Rack side: included once, by src/medulla.cpp.

#pragma once

#include "buffers.hpp"

// dr_libs (public domain / MIT-0), compiled here and nowhere else: see
// src/medulla/dr/SOURCES.md
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define DR_WAV_IMPLEMENTATION
#include "dr/dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#include "dr/dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "dr/dr_mp3.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace medulla {

// ---------------------------------------------------------------- audio files

inline std::string lowerExt(const std::string& path) {
    std::string e = system::getExtension(path);
    for (char& c : e) c = (char)std::tolower((unsigned char)c);
    return e;
}

// Decode a WAV, FLAC or MP3 file: up to two channels, as floats in -1..1,
// at most maxSeconds of it (truncated says whether there was more).
inline bool decodeFile(const std::string& path, Original& out, float maxSeconds, bool& truncated) {
    unsigned int channels = 0, rate = 0;
    drwav_uint64 frames = 0;
    float* data = nullptr;
    int lib = 0;   // which library's free goes with the data
    std::string ext = lowerExt(path);
    if (ext == ".wav" || ext == ".wave")
        data = drwav_open_file_and_read_pcm_frames_f32(path.c_str(), &channels, &rate, &frames, nullptr);
    else if (ext == ".flac") {
        drflac_uint64 n = 0;
        data = drflac_open_file_and_read_pcm_frames_f32(path.c_str(), &channels, &rate, &n, nullptr);
        frames = n;
        lib = 1;
    }
    else if (ext == ".mp3") {
        drmp3_config cfg;
        drmp3_uint64 n = 0;
        data = drmp3_open_file_and_read_pcm_frames_f32(path.c_str(), &cfg, &n, nullptr);
        channels = cfg.channels;
        rate = cfg.sampleRate;
        frames = n;
        lib = 2;
    }
    auto release = [&]() {
        if (!data) return;
        if (lib == 1) drflac_free(data, nullptr);
        else if (lib == 2) drmp3_free(data, nullptr);
        else drwav_free(data, nullptr);
    };
    if (!data || channels == 0 || rate == 0 || frames == 0) {
        release();
        return false;
    }
    long n = (long)frames;
    long maxFrames = (long)(maxSeconds * rate);
    truncated = n > maxFrames;
    if (truncated) n = maxFrames;
    int keep = channels >= 2 ? 2 : 1;
    out.channels = keep;
    out.sampleRate = (float)rate;
    for (int c = 0; c < keep; ++c) {
        out.ch[c].resize(n);
        for (long i = 0; i < n; ++i) out.ch[c][i] = data[(size_t)i * channels + c];
    }
    release();
    return true;
}

// Resample every channel of o to rate, in place (speex, through Rack).
inline void resampleTo(Original& o, float rate) {
    if ((int)o.sampleRate == (int)rate || o.length() == 0) {
        o.sampleRate = rate;
        return;
    }
    for (int c = 0; c < o.channels; ++c) {
        dsp::SampleRateConverter<1> src;
        src.setQuality(8);
        src.setRates((int)o.sampleRate, (int)rate);
        const std::vector<float>& in = o.ch[c];
        long want = (long)std::llround((double)in.size() * rate / o.sampleRate);
        std::vector<float> out;
        out.reserve(want + 1024);
        int skip = src.st ? speex_resampler_get_output_latency(src.st) : 0;
        std::vector<float> tail(4096, 0.f);
        std::vector<float> chunk(16384);
        long pos = 0, fed = 0, zeros = (long)tail.size() * 4;
        while ((long)out.size() < want + skip) {
            const float* ip;
            int inN;
            if (pos < (long)in.size()) {
                ip = &in[pos];
                inN = (int)std::min<long>(4096, (long)in.size() - pos);
            }
            else if (fed < zeros) {
                ip = tail.data();
                inN = (int)tail.size();
            }
            else break;
            int outN = (int)chunk.size();
            int used = inN;
            src.process(ip, 1, &used, chunk.data(), 1, &outN);
            if (pos < (long)in.size()) pos += used;
            else fed += used;
            out.insert(out.end(), chunk.begin(), chunk.begin() + outN);
            if (used == 0 && outN == 0) break;
        }
        std::vector<float> fin(want, 0.f);
        for (long i = 0; i < want && i + skip < (long)out.size(); ++i) fin[i] = out[i + skip];
        o.ch[c].swap(fin);
    }
    o.sampleRate = rate;
}

// A stream of 32-bit float WAV frames, written as they come.
struct WavWriter {
    drwav wav;
    bool open = false;
    int channels = 1;
    std::vector<float> inter;
    bool begin(const std::string& path, int ch, float rate) {
        drwav_data_format f;
        f.container = drwav_container_riff;
        f.format = DR_WAVE_FORMAT_IEEE_FLOAT;
        f.channels = (drwav_uint32)ch;
        f.sampleRate = (drwav_uint32)rate;
        f.bitsPerSample = 32;
        channels = ch;
        open = drwav_init_file_write(&wav, path.c_str(), &f, nullptr);
        return open;
    }
    // frames of each channel, in volts
    void write(const float* const* data, long n) {
        inter.resize((size_t)n * channels);
        for (long i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c) inter[(size_t)i * channels + c] = data[c][i] / kVolts;
        drwav_write_pcm_frames(&wav, (drwav_uint64)n, inter.data());
    }
    void end() {
        if (open) drwav_uninit(&wav);
        open = false;
    }
    ~WavWriter() { end(); }
};

inline bool writeWav(const std::string& path, int channels, float rate,
                     const std::vector<float>* ch, long n) {
    WavWriter w;
    if (!w.begin(path, channels, rate)) return false;
    const float* d[2] = { ch[0].data(), channels > 1 ? ch[1].data() : ch[0].data() };
    w.write(d, n);
    w.end();
    return true;
}

} // namespace medulla
