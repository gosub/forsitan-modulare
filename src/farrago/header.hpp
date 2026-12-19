// farrago - Header: the wrong header. The signal is encoded in one format
// and decoded as another, as when a sound file is opened with the wrong
// header, which was SoundHack's best-known trick (ideas.md E5).
//
// The codecs are written here from their published definitions (ITU-T
// G.711 for mu-law and A-law, the IMA ADPCM step and index tables), not
// taken from any implementation. The codec runs at RATE, held between its
// ticks, so it aliases like a sound file played at the wrong rate.
//
// A wrong decode bears no relation to the input's level: a quiet passage in
// mu-law read as A-law comes out near full scale. So the wrong path is
// brought to the correct path's level by a slow follower (0.2 s, at most
// +12 dB): silence in is silence out, and BLEND crossfades two signals of
// about the same loudness.
#pragma once

#include "engine.hpp"

namespace farrago {

namespace codec {

// G.711 mu-law, on 16-bit samples.
inline uint8_t ulawEncode(int s) {
    const int kBias = 0x84, kClip = 32635;
    int sign = 0;
    if (s < 0) { sign = 0x80; s = -s; }
    if (s > kClip) s = kClip;
    s += kBias;
    int exp = 7;
    for (int m = 0x4000; (s & m) == 0 && exp > 0; m >>= 1) exp--;
    int mant = (s >> (exp + 3)) & 0x0f;
    return (uint8_t)~(sign | (exp << 4) | mant);
}

inline int ulawDecode(uint8_t u) {
    u = ~u;
    int exp = (u >> 4) & 7, mant = u & 0x0f;
    int s = (((mant << 3) + 0x84) << exp) - 0x84;
    return (u & 0x80) ? -s : s;
}

// G.711 A-law, on 16-bit samples (the 13-bit code space shifted up by 3).
inline uint8_t alawEncode(int s) {
    int pcm = s >> 3, mask;
    if (pcm >= 0) mask = 0xd5;
    else { mask = 0x55; pcm = -pcm - 1; }
    static const int segEnd[8] = {0x1f, 0x3f, 0x7f, 0xff, 0x1ff, 0x3ff, 0x7ff, 0xfff};
    int seg = 0;
    while (seg < 8 && pcm > segEnd[seg]) seg++;
    int a;
    if (seg >= 8) a = 0x7f;
    else a = (seg << 4) | ((seg < 2 ? pcm >> 1 : pcm >> seg) & 0x0f);
    return (uint8_t)(a ^ mask);
}

inline int alawDecode(uint8_t a) {
    a ^= 0x55;
    int t = (a & 0x0f) << 4;
    int seg = (a & 0x70) >> 4;
    if (seg == 0) t += 8;
    else t = (t + 0x108) << (seg - 1);
    return (a & 0x80) ? t : -t;
}

// IMA ADPCM, four bits a sample.
struct Adpcm {
    int pred = 0, index = 0;
    static int step(int i) {
        static const int16_t kStep[89] = {
            7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
            50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
            253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
            1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
            3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
            11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
            32767};
        return kStep[i];
    }
    void advance(int nib, int vpdiff) {
        static const int kIndex[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
        pred += (nib & 8) ? -vpdiff : vpdiff;
        pred = std::min(32767, std::max(-32768, pred));
        index = std::min(88, std::max(0, index + kIndex[nib & 7]));
    }
    int encode(int s) {
        int st = step(index), diff = s - pred, nib = 0;
        if (diff < 0) { nib = 8; diff = -diff; }
        int vpdiff = st >> 3;
        if (diff >= st) { nib |= 4; diff -= st; vpdiff += st; }
        st >>= 1;
        if (diff >= st) { nib |= 2; diff -= st; vpdiff += st; }
        st >>= 1;
        if (diff >= st) { nib |= 1; vpdiff += st; }
        advance(nib, vpdiff);
        return nib;
    }
    int decode(int nib) {
        int st = step(index);
        int vpdiff = st >> 3;
        if (nib & 4) vpdiff += st;
        if (nib & 2) vpdiff += st >> 1;
        if (nib & 1) vpdiff += st >> 2;
        advance(nib, vpdiff);
        return pred;
    }
    void reset() { pred = index = 0; }
};

} // namespace codec

struct Header : Engine {
    enum { ULAW_AS_ALAW, ALAW_AS_ULAW, BYTE_SWAP, SIGNED_AS_UNSIGNED, ADPCM_AS_ULAW, ULAW_AS_ADPCM, VARIANTS };
    static const int kLoop = 512; // codes HOLD loops over

    struct Channel {
        float phase = 1.f;
        float right = 0.f, wrong = 0.f;
        codec::Adpcm enc, dec, decRight;
        uint32_t ticks = 0;
        int pending = 0;
        uint16_t loop[kLoop];
        int loopW = 0, loopR = 0;
        bool looping = false;
        DcBlock dc; // the wrong decodes can sit off centre
        float powRight = 0.f, powWrong = 0.f, powMix = 0.f;
        OnePole tone;
        void reset() {
            phase = 1.f;
            right = wrong = 0.f;
            enc.reset(); dec.reset(); decRight.reset();
            ticks = 0;
            pending = 0;
            std::fill(loop, loop + kLoop, (uint16_t)0);
            loopW = loopR = 0;
            looping = false;
            dc.reset();
            powRight = powWrong = powMix = 0.f;
            tone.reset();
        }
    };

    Channel ch[2];
    float sr = 48000.f;
    float rate = 1.f;      // codec ticks per sample
    float blend = 0.5f, errorProb = 0.f;
    float follow = 0.001f; // the level followers' coefficient
    bool hold = false;

    const char* name() const override { return "Header"; }
    const char* family() const override { return "Time"; }
    int variantCount() const override { return VARIANTS; }
    const char* variantName(int v) const override {
        static const char* names[VARIANTS] = {"mu-law as A-law", "A-law as mu-law", "Byte swap",
                                              "Signed as unsigned", "ADPCM as mu-law", "mu-law as ADPCM"};
        return names[v];
    }
    const char* paramLabel(int i) const override {
        static const char* labels[4] = {"rate", "blend", "error", "tone"};
        return labels[i];
    }
    void prepare(float s) override {
        sr = s;
        for (int c = 0; c < 2; c++) ch[c].dc.setSampleRate(s);
        follow = 1.f - std::exp(-1.f / (0.2f * s));
    }

    void reset(Context&) override {
        for (int c = 0; c < 2; c++) ch[c].reset();
    }

    void setVariant(int v) override {
        if (v != variant) {
            // the ADPCM decoders and the byte being assembled belong to a format
            for (int c = 0; c < 2; c++) {
                ch[c].enc.reset(); ch[c].dec.reset(); ch[c].decRight.reset();
                ch[c].pending = 0;
            }
        }
        variant = v;
    }

    void control(Context&, const Controls& c) override {
        rate = std::min(1.f, expmap(c.p[0], 2000.f, sr) / sr);
        blend = c.p[1];
        float e = c.p[2];
        errorProb = e * e * e * 0.02f;
        float hz = expmap(c.p[3], 200.f, 20000.f);
        for (int k = 0; k < 2; k++) ch[k].tone.setFreq(sr, hz);
        hold = c.hold;
    }

    // One codec tick: the input sample s (16-bit) to the correct and the
    // wrong decode, both 16-bit.
    void tick(Context& ctx, Channel& c, int s) {
        Rng& rng = *ctx.rng;
        int bits = variant == BYTE_SWAP ? 16 : variant == ADPCM_AS_ULAW ? 4 : 8;
        int code;
        if (hold) {
            // a stuck read: the last kLoop codes over and over
            if (!c.looping) c.loopR = c.loopW;
            c.looping = true;
            code = c.loop[c.loopR];
            c.loopR = (c.loopR + 1) % kLoop;
        } else {
            c.looping = false;
            switch (variant) {
                case ULAW_AS_ALAW: case ULAW_AS_ADPCM: code = codec::ulawEncode(s); break;
                case ALAW_AS_ULAW: code = codec::alawEncode(s); break;
                case BYTE_SWAP: code = s & 0xffff; break;
                case SIGNED_AS_UNSIGNED: code = (s >> 8) & 0xff; break;
                default: code = c.enc.encode(s); break;
            }
            c.loop[c.loopW] = (uint16_t)code;
            c.loopW = (c.loopW + 1) % kLoop;
        }
        // ERROR corrupts what the wrong reader sees; the correct decode
        // stays clean (an ADPCM decoder fed one bad nibble is off for good)
        int bad = code;
        if (errorProb > 0.f && rng.uni() < errorProb) bad ^= 1 << rng.below(bits);
        switch (variant) {
            case ULAW_AS_ALAW:
                c.right = (float)codec::ulawDecode((uint8_t)code);
                c.wrong = (float)codec::alawDecode((uint8_t)bad);
                break;
            case ALAW_AS_ULAW:
                c.right = (float)codec::alawDecode((uint8_t)code);
                c.wrong = (float)codec::ulawDecode((uint8_t)bad);
                break;
            case BYTE_SWAP:
                c.right = (float)(int16_t)code;
                c.wrong = (float)(int16_t)(((bad & 0xff) << 8) | ((bad >> 8) & 0xff));
                break;
            case SIGNED_AS_UNSIGNED:
                c.right = (float)((int8_t)code * 256);
                c.wrong = (float)((int8_t)(bad ^ 0x80) * 256);
                break;
            case ADPCM_AS_ULAW:
                // two nibbles make the byte a mu-law reader sees; it holds
                // each of its samples for the two the nibbles stood for
                c.right = (float)c.decRight.decode(code);
                if (c.ticks & 1) c.wrong = (float)codec::ulawDecode((uint8_t)(c.pending | bad));
                else c.pending = bad << 4;
                break;
            default: // ULAW_AS_ADPCM: each byte read as two nibbles, one a tick
                c.right = (float)codec::ulawDecode((uint8_t)code);
                c.wrong = (float)c.dec.decode((c.ticks & 1) ? bad & 0x0f : (bad >> 4) & 0x0f);
                break;
        }
        c.ticks++;
    }

    void process(Context& ctx, const float* inL, const float* inR, float* outL, float* outR) override {
        const float* in[2] = {inL, inR};
        float* out[2] = {outL, outR};
        for (int k = 0; k < 2; k++) {
            Channel& c = ch[k];
            for (int i = 0; i < kBlock; i++) {
                c.phase += rate;
                if (c.phase >= 1.f) {
                    c.phase -= 1.f;
                    // 1.0 (5 V) is half scale: 10 V fills the 16 bits
                    int s = (int)std::lrint(clampf(in[k][i], -2.f, 2.f) * 16383.f);
                    tick(ctx, c, s);
                }
                float right = c.right * (1.f / 16384.f);
                float wrong = c.dc.step(c.wrong * (1.f / 16384.f));
                c.powRight += follow * (right * right - c.powRight);
                c.powWrong += follow * (wrong * wrong - c.powWrong);
                wrong *= std::min(4.f, std::sqrt((c.powRight + 1e-9f) / (c.powWrong + 1e-9f)));
                float y = right + (wrong - right) * blend;
                // a wrong decode can be the right one turned over, and
                // half of each then cancels: the blend is matched as well
                c.powMix += follow * (y * y - c.powMix);
                y *= std::min(4.f, std::sqrt((c.powRight + 1e-9f) / (c.powMix + 1e-9f)));
                out[k][i] = c.tone.lp(y);
            }
        }
    }
};

} // namespace farrago
