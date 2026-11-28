#include "align.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <filesystem>
#include <system_error>
#include <cstdio>
#include <numeric>
#include <sstream>

#include "core/winstr.h"

namespace fcvideo {

namespace {

// The rate both sides are decoded at for matching. Each sample is an eighth
// of a millisecond, finer than any frame.
constexpr int kRate = 8000;
// How long each probe's stretch of the video's audio is (README).
constexpr double kStretchS = 20.0;
// How many probes a full-speed run takes; two decodes each make the README's
// ten small decodes.
constexpr int kProbes = 5;
// A slowed run takes more looks (README). How many more is this tool's own
// choice.
constexpr int kSlowProbes = 9;
// The fewest agreeing probes believed (README).
constexpr int kMinAgreeing = 3;
// How close two probes' offsets must be to agree. This tool's own choice: a
// probe that locks onto a repeat of a riff lands far more than this away.
constexpr double kAgreeMs = 50.0;
// How far past the two durations' difference a probe looks each way. This
// tool's own choice.
constexpr double kBandMarginS = 2.0;

using Cpx = std::complex<double>;

void fft(std::vector<Cpx>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    const double pi = std::acos(-1.0);
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2 * pi / static_cast<double>(len) * (inverse ? 1 : -1);
        const Cpx wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            Cpx w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const Cpx u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (inverse)
        for (Cpx& x : a) x /= static_cast<double>(n);
}

size_t pow2_at_least(size_t n) {
    size_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

std::vector<float> to_float(const Samples& s) {
    std::vector<float> f(s.size());
    for (size_t i = 0; i < s.size(); ++i) f[i] = static_cast<float>(s[i]) / 32768.0f;
    return f;
}

// Writes 16-bit mono samples as a WAV file, so ffmpeg can play a verified
// stretch back at another tempo.
void write_wav(const std::string& path, const Samples& s, int rate) {
    std::FILE* f = hydra::fopen_utf8(path, L"wb");
    if (!f) throw RunError("could not write the scratch audio file " + path);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    const uint32_t data = static_cast<uint32_t>(s.size() * 2);
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + data);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16);
    u16(1);
    u16(1);
    u32(static_cast<uint32_t>(rate));
    u32(static_cast<uint32_t>(rate) * 2);
    u16(2);
    u16(16);
    std::fwrite("data", 1, 4, f);
    u32(data);
    std::fwrite(s.data(), 2, s.size(), f);
    const bool ok = std::fclose(f) == 0;
    if (!ok) throw RunError("could not write the scratch audio file " + path);
}

std::string scratch_wav_path() {
    wchar_t dir[MAX_PATH + 1];
    const DWORD n = GetTempPathW(MAX_PATH + 1, dir);
    if (n == 0 || n > MAX_PATH) throw RunError("Windows gives no temporary folder for the scratch audio file");
    return hydra::wide_to_utf8(dir) + "hydra_fcvideo_" + std::to_string(GetCurrentProcessId()) + ".wav";
}

// A stretch of the video's audio that two decodes from different seek points
// agree on sample for sample (README: a seek can start a few samples out).
// Each pair of seek points starts further back; the stretch is unread when no
// pair agrees.
Samples verified_stretch(const Programs& p, const std::string& video, double start_s, int64_t count,
                         std::string* unread) {
    // Lead-ins before the stretch, in whole seconds so both decodes start on
    // the same sample grid.
    static const double kLeadIns[][2] = {{2, 3}, {3, 5}, {5, 8}};
    for (const auto& pair : kLeadIns) {
        const double a_s = std::min(pair[0], start_s), b_s = std::min(pair[1], start_s);
        if (a_s == b_s) break;  // too near the start for two different seeks
        const Samples a = decode_audio(p, video, start_s - a_s, std::llround(a_s * kRate), count, kRate);
        const Samples b = decode_audio(p, video, start_s - b_s, std::llround(b_s * kRate), count, kRate);
        if (a.size() == static_cast<size_t>(count) && a == b) return a;
    }
    if (start_s < 3) {
        // So near the start a decode from the very beginning needs no seek.
        const Samples a = decode_audio(p, video, 0, std::llround(start_s * kRate), count, kRate);
        if (a.size() == static_cast<size_t>(count)) return a;
    }
    *unread = "two decodes from different seek points never agreed sample for sample";
    return {};
}

struct ProbePlan {
    double video_s;         // where the stretch starts in the video
    double video_len_s;     // how much video it spans
    double song_from_s;     // the song window it is matched in
    double song_to_s;
};

// Where each probe looks. With the song starting `offset` seconds into the
// video, and every offset between 0 and the durations' difference possible,
// a stretch placed between that difference and the song's end in video time
// lies inside the song whatever the offset is.
std::vector<ProbePlan> plan_probes(double video_s, double song_s, double speed, int n) {
    const double song_in_video = song_s / speed;
    const double slack = std::max(0.0, video_s - song_in_video);
    const double stretch_video = kStretchS / speed;
    double lo = slack, hi = song_in_video - stretch_video;
    if (hi <= lo) {
        lo = 0;
        hi = std::max(0.0, video_s - stretch_video);
    }
    std::vector<ProbePlan> out;
    for (int i = 0; i < n; ++i) {
        const double v = lo + (hi - lo) * (i + 0.5) / n;
        ProbePlan pp;
        pp.video_s = v;
        pp.video_len_s = stretch_video;
        // Song time of the stretch's start for an offset o is (v - o) * speed.
        pp.song_from_s = std::max(0.0, (v - slack - kBandMarginS) * speed);
        pp.song_to_s = std::min(song_s, (v + kBandMarginS) * speed + kStretchS);
        out.push_back(pp);
    }
    return out;
}

std::vector<float> slice(const std::vector<float>& s, double from_s, double to_s) {
    const size_t a = std::min(s.size(), static_cast<size_t>(std::max(0.0, from_s) * kRate));
    const size_t b = std::min(s.size(), static_cast<size_t>(std::max(0.0, to_s) * kRate));
    return std::vector<float>(s.begin() + a, s.begin() + std::max(a, b));
}

// Settles the probes' agreement and the line through the agreeing ones.
// Returns false when fewer than kMinAgreeing agree.
bool settle(Alignment& al) {
    std::vector<double> offsets;
    std::vector<size_t> read;
    for (size_t i = 0; i < al.probes.size(); ++i)
        if (al.probes[i].unread.empty()) {
            offsets.push_back(al.probes[i].offset_ms);
            read.push_back(i);
        }
    const std::vector<size_t> group = largest_agreeing_group(offsets, kAgreeMs);
    std::vector<double> xs, ys;
    double sum = 0;
    for (size_t g : group) {
        Probe& pr = al.probes[read[g]];
        pr.agrees = true;
        xs.push_back(pr.video_ms);
        ys.push_back(pr.song_ms);
        sum += pr.offset_ms;
    }
    al.agreeing = static_cast<int>(group.size());
    if (group.size() >= 2) {
        const Line l = fit_line(xs, ys);
        al.speed_traced = l.slope;
        al.drift_ms = l.worst_miss;
    }
    if (!group.empty()) al.offset_ms = sum / static_cast<double>(group.size());
    return al.agreeing >= kMinAgreeing;
}

std::string describe(const Alignment& al) {
    std::ostringstream o;
    o << al.method << " probes:";
    for (const Probe& pr : al.probes) {
        o << "\n  video " << std::llround(pr.video_ms) << " ms: ";
        if (!pr.unread.empty())
            o << "unread (" << pr.unread << ")";
        else
            o << "song " << std::llround(pr.song_ms) << " ms, offset " << std::llround(pr.offset_ms)
              << " ms, score " << pr.score << (pr.agrees ? ", agrees" : "");
    }
    if (al.agreeing >= 2) o << "\n  the agreeing probes trace a playback speed of " << al.speed_traced << "x";
    return o.str();
}

}  // namespace

std::vector<size_t> largest_agreeing_group(const std::vector<double>& offsets, double tolerance_ms) {
    std::vector<size_t> order(offsets.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return offsets[a] < offsets[b]; });
    size_t best_from = 0, best_len = 0;
    for (size_t i = 0, j = 0; i < order.size(); ++i) {
        if (j < i) j = i;
        while (j + 1 < order.size() && offsets[order[j + 1]] - offsets[order[i]] <= tolerance_ms) ++j;
        if (j - i + 1 > best_len) {
            best_len = j - i + 1;
            best_from = i;
        }
    }
    if (order.empty()) return {};
    std::vector<size_t> out(order.begin() + best_from, order.begin() + best_from + best_len);
    std::sort(out.begin(), out.end());
    return out;
}

Match best_waveform_match(const std::vector<float>& needle, const std::vector<float>& hay) {
    Match best{0, -2};
    const size_t n = needle.size(), m = hay.size();
    if (n == 0 || m < n) return best;
    const size_t size = pow2_at_least(n + m);
    std::vector<Cpx> a(size), b(size);
    for (size_t i = 0; i < m; ++i) a[i] = hay[i];
    for (size_t i = 0; i < n; ++i) b[i] = needle[i];
    fft(a, false);
    fft(b, false);
    for (size_t i = 0; i < size; ++i) a[i] *= std::conj(b[i]);
    fft(a, true);
    double needle_energy = 0;
    for (float v : needle) needle_energy += static_cast<double>(v) * v;
    std::vector<double> prefix(m + 1, 0);
    for (size_t i = 0; i < m; ++i) prefix[i + 1] = prefix[i] + static_cast<double>(hay[i]) * hay[i];
    for (size_t k = 0; k + n <= m; ++k) {
        const double e = (prefix[k + n] - prefix[k]) * needle_energy;
        if (e <= 0) continue;
        const double score = a[k].real() / std::sqrt(e);
        if (score > best.score) best = Match{static_cast<long long>(k), score};
    }
    return best;
}

std::vector<std::vector<float>> log_mel(const std::vector<float>& audio, int rate) {
    const int hop = rate * kMelHopMs / 1000;
    const int win = rate * kMelWindowMs / 1000;
    const size_t nfft = pow2_at_least(static_cast<size_t>(win));
    const double pi = std::acos(-1.0);
    auto mel = [](double f) { return 2595.0 * std::log10(1.0 + f / 700.0); };
    auto hz = [](double m) { return 700.0 * (std::pow(10.0, m / 2595.0) - 1.0); };
    // Triangle filters spaced evenly on the mel scale from 0 to half the rate.
    std::vector<double> edges(kMelBands + 2);
    for (int i = 0; i < kMelBands + 2; ++i) edges[i] = hz(mel(rate / 2.0) * i / (kMelBands + 1));
    const size_t bins = nfft / 2 + 1;
    std::vector<std::vector<double>> weights(kMelBands, std::vector<double>(bins, 0));
    for (int b = 0; b < kMelBands; ++b)
        for (size_t k = 0; k < bins; ++k) {
            const double f = static_cast<double>(k) * rate / static_cast<double>(nfft);
            if (f > edges[b] && f < edges[b + 1]) weights[b][k] = (f - edges[b]) / (edges[b + 1] - edges[b]);
            else if (f >= edges[b + 1] && f < edges[b + 2])
                weights[b][k] = (edges[b + 2] - f) / (edges[b + 2] - edges[b + 1]);
        }
    std::vector<std::vector<float>> rows;
    std::vector<Cpx> frame(nfft);
    for (size_t start = 0; start + static_cast<size_t>(win) <= audio.size(); start += static_cast<size_t>(hop)) {
        std::fill(frame.begin(), frame.end(), Cpx(0));
        for (int i = 0; i < win; ++i)
            frame[i] = audio[start + i] * (0.5 - 0.5 * std::cos(2 * pi * i / (win - 1)));
        fft(frame, false);
        std::vector<float> row(kMelBands);
        for (int b = 0; b < kMelBands; ++b) {
            double e = 0;
            for (size_t k = 0; k < bins; ++k) e += weights[b][k] * std::norm(frame[k]);
            row[b] = static_cast<float>(std::log(e + 1e-10));
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

Match best_picture_match(const std::vector<std::vector<float>>& needle, const std::vector<std::vector<float>>& hay) {
    Match best{0, -2};
    const size_t n = needle.size(), m = hay.size();
    if (n == 0 || m < n) return best;
    const size_t bands = needle[0].size();
    // Pearson correlation of the two pictures, cell by cell, at each lag.
    double nmean = 0;
    for (const auto& r : needle)
        for (float v : r) nmean += v;
    nmean /= static_cast<double>(n * bands);
    std::vector<std::vector<double>> nc(n, std::vector<double>(bands));
    double nvar = 0;
    for (size_t i = 0; i < n; ++i)
        for (size_t b = 0; b < bands; ++b) {
            nc[i][b] = needle[i][b] - nmean;
            nvar += nc[i][b] * nc[i][b];
        }
    if (nvar <= 0) return best;
    for (size_t k = 0; k + n <= m; ++k) {
        double sum = 0, sum2 = 0, cross = 0;
        for (size_t i = 0; i < n; ++i)
            for (size_t b = 0; b < bands; ++b) {
                const double h = hay[k + i][b];
                sum += h;
                sum2 += h * h;
                cross += nc[i][b] * h;
            }
        const double cells = static_cast<double>(n * bands);
        const double hvar = sum2 - sum * sum / cells;
        if (hvar <= 0) continue;
        const double score = cross / std::sqrt(nvar * hvar);
        if (score > best.score) best = Match{static_cast<long long>(k), score};
    }
    return best;
}

Line fit_line(const std::vector<double>& x, const std::vector<double>& y) {
    Line l;
    const size_t n = std::min(x.size(), y.size());
    if (n < 2) return l;
    double mx = 0, my = 0;
    for (size_t i = 0; i < n; ++i) {
        mx += x[i];
        my += y[i];
    }
    mx /= static_cast<double>(n);
    my /= static_cast<double>(n);
    double sxy = 0, sxx = 0;
    for (size_t i = 0; i < n; ++i) {
        sxy += (x[i] - mx) * (y[i] - my);
        sxx += (x[i] - mx) * (x[i] - mx);
    }
    if (sxx <= 0) return l;
    l.slope = sxy / sxx;
    l.intercept = my - l.slope * mx;
    for (size_t i = 0; i < n; ++i) l.worst_miss = std::max(l.worst_miss, std::abs(y[i] - (l.slope * x[i] + l.intercept)));
    return l;
}

Alignment align(const Programs& p, const std::string& video, const VideoInfo& info,
                const std::vector<std::string>& stems, double declared_speed) {
    if (!(declared_speed > 0)) throw RunError("--speed must be a fraction of full speed above 0");
    const std::vector<float> song = to_float(decode_mix(p, stems, kRate));
    const double song_s = static_cast<double>(song.size()) / kRate;
    if (song_s < kStretchS) throw RunError("the song's stems hold under " + std::to_string(kStretchS) + " s of audio");
    const int n = declared_speed < 1.0 ? kSlowProbes : kProbes;
    const std::vector<ProbePlan> plans = plan_probes(info.duration_s, song_s, declared_speed, n);
    const std::string wav = declared_speed != 1.0 ? scratch_wav_path() : std::string();

    // Each probe's stretch, on the song's clock: a slowed run's audio is
    // played back at 1/speed first (README, "Runs played below full speed").
    std::vector<std::vector<float>> stretches(plans.size());
    Alignment wave;
    wave.method = "waveform";
    wave.declared_speed = declared_speed;
    for (size_t i = 0; i < plans.size(); ++i) {
        Probe pr;
        pr.video_ms = plans[i].video_s * 1000.0;
        const int64_t video_count = std::llround(plans[i].video_len_s * kRate);
        Samples raw = verified_stretch(p, video, plans[i].video_s, video_count, &pr.unread);
        if (pr.unread.empty() && declared_speed != 1.0) {
            write_wav(wav, raw, kRate);
            raw = decode_audio(p, wav, 0, 0, std::llround(kStretchS * kRate), kRate, 1.0 / declared_speed);
            std::error_code ignored;
            std::filesystem::remove(hydra::os_path(wav), ignored);
        }
        if (pr.unread.empty()) stretches[i] = to_float(raw);
        wave.probes.push_back(pr);
    }

    for (size_t i = 0; i < plans.size(); ++i) {
        Probe& pr = wave.probes[i];
        if (!pr.unread.empty()) continue;
        const std::vector<float> hay = slice(song, plans[i].song_from_s, plans[i].song_to_s);
        if (hay.size() < stretches[i].size()) {
            pr.unread = "the song window is shorter than the stretch";
            continue;
        }
        const Match m = best_waveform_match(stretches[i], hay);
        pr.song_ms = plans[i].song_from_s * 1000.0 + static_cast<double>(m.at) * 1000.0 / kRate;
        pr.score = m.score;
        pr.offset_ms = pr.video_ms - pr.song_ms / declared_speed;
    }
    if (settle(wave)) return wave;

    // The waveforms did not settle: ask the same question of what the audio
    // sounds like (README).
    Alignment pic;
    pic.method = "log-mel";
    pic.declared_speed = declared_speed;
    for (size_t i = 0; i < plans.size(); ++i) {
        Probe pr;
        pr.video_ms = wave.probes[i].video_ms;
        if (stretches[i].empty()) {
            pr.unread = wave.probes[i].unread;
        } else {
            const std::vector<float> hay = slice(song, plans[i].song_from_s, plans[i].song_to_s);
            const Match m = best_picture_match(log_mel(stretches[i], kRate), log_mel(hay, kRate));
            pr.song_ms = plans[i].song_from_s * 1000.0 + static_cast<double>(m.at) * kMelHopMs;
            pr.score = m.score;
            pr.offset_ms = pr.video_ms - pr.song_ms / declared_speed;
        }
        pic.probes.push_back(pr);
    }
    pic.waveform_probes = wave.probes;
    if (settle(pic)) return pic;

    throw RunError("the video's audio does not line up with the song: fewer than " + std::to_string(kMinAgreeing) +
                   " probes agree. The chart may be the wrong one, the video may skip or have a varying frame "
                   "rate, or the run was slowed and not declared with --speed.\n" +
                   describe(wave) + "\n" + describe(pic));
}

}  // namespace fcvideo
