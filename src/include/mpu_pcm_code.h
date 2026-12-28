// Sounds from WAV files in the N64's coding (16 samples in 9 bytes, two predictors before).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mpu_pcm {
    inline std::vector<uint8_t> coded(const std::vector<int16_t>& in, const std::vector<int16_t>& book, int predictors) {
        std::vector<uint8_t> out;
        int s1 = 0, s2 = 0; // the last two, as they come out
        auto clamp16 = [](int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; };
        for (size_t at = 0; at < in.size(); at += 16) {
            uint8_t best[9] = {};
            double least = 1e30;
            int b1 = 0, b2 = 0;
            for (int p = 0; p < predictors; p++) for (int scale = 0; scale <= 12; scale++) {
                uint8_t code[9] = { (uint8_t)(scale << 4 | p) };
                const int16_t* c2 = &book[p * 16], *c1 = c2 + 8;
                int l1 = s1, l2 = s2;
                double off = 0;
                for (int half = 0; half < 2; half++) {
                    int e[8], o[8];
                    for (int i = 0; i < 8; i++) {
                        int64_t sum = (int64_t)c2[i] * l2 + (int64_t)c1[i] * l1;
                        for (int j = 0; j < i; j++) sum += (int64_t)c1[i - 1 - j] * e[j];
                        const int guess = (int)(sum >> 11), want = at + half * 8 + i < in.size() ? in[at + half * 8 + i] : 0;
                        int q = (int)std::lround((double)(want - guess) / (1 << scale));
                        q = q < -8 ? -8 : q > 7 ? 7 : q;
                        e[i] = q * (1 << scale);
                        o[i] = clamp16((int)((sum + ((int64_t)e[i] << 11)) >> 11));
                        off += (double)(o[i] - want) * (o[i] - want);
                        code[1 + half * 4 + i / 2] |= (uint8_t)((q & 15) << (i & 1 ? 0 : 4));
                    }
                    l2 = o[6]; l1 = o[7];
                }
                if (off < least) { least = off; memcpy(best, code, 9); b1 = l1; b2 = l2; }
            }
            s1 = b1; s2 = b2;
            out.insert(out.end(), best, best + 9);
        }
        return out;
    }
    // And back: a wave as the game has it.
    inline std::vector<int16_t> decoded(const uint8_t* code, size_t size, const std::vector<int16_t>& book) {
        std::vector<int16_t> out;
        int l1 = 0, l2 = 0;
        for (size_t at = 0; at + 9 <= size; at += 9) {
            const int scale = code[at] >> 4, p = code[at] & 15;
            if ((size_t)(p + 1) * 16 > book.size()) break;
            const int16_t* c2 = &book[p * 16], *c1 = c2 + 8;
            for (int half = 0; half < 2; half++) {
                int e[8], o[8];
                for (int i = 0; i < 8; i++) {
                    const int q = code[at + 1 + half * 4 + i / 2] >> (i & 1 ? 0 : 4) & 15;
                    e[i] = (q > 7 ? q - 16 : q) * (1 << scale);
                    int64_t sum = (int64_t)c2[i] * l2 + (int64_t)c1[i] * l1 + ((int64_t)e[i] << 11);
                    for (int j = 0; j < i; j++) sum += (int64_t)c1[i - 1 - j] * e[j];
                    const int v = (int)(sum >> 11);
                    o[i] = v < -32768 ? -32768 : v > 32767 ? 32767 : v;
                    out.push_back((int16_t)o[i]);
                }
                l2 = o[6]; l1 = o[7];
            }
        }
        return out;
    }
    // A WAV file's samples (16 bits, mono, 4000 to 32000 Hz, under 5 seconds), else none.
    inline std::vector<int16_t> wav(const std::vector<uint8_t>& f, uint32_t& rate) {
        auto le = [&](size_t i, int n) { uint32_t v = 0; for (int j = n - 1; j >= 0; j--) v = v << 8 | (i + j < f.size() ? f[i + j] : 0); return v; };
        std::vector<int16_t> samples;
        rate = 0;
        if (f.size() < 44 || memcmp(f.data(), "RIFF", 4) != 0 || memcmp(f.data() + 8, "WAVE", 4) != 0) return samples;
        for (size_t at = 12; at + 8 <= f.size();) {
            const uint32_t n = le(at + 4, 4);
            if (memcmp(&f[at], "fmt ", 4) == 0 && le(at + 8, 2) == 1 && le(at + 10, 2) == 1 && le(at + 22, 2) == 16) rate = le(at + 12, 4);
            if (memcmp(&f[at], "data", 4) == 0) for (size_t i = 0; i + 1 < n && at + 9 + i < f.size(); i += 2) samples.push_back((int16_t)le(at + 8 + i, 2));
            at += 8 + (size_t)n + (n & 1);
        }
        if (rate < 4000 || rate > 32000 || samples.size() > 5 * rate) samples.clear();
        return samples;
    }
}
