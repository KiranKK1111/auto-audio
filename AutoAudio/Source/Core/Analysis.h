#pragma once
// Deterministic listening engine (DSP revision 4). No learned models: FFT, BS.1770 metering,
// histograms, autocorrelation and a harmonic-series test only.
#include "Types.h"
#include "ebur128.h"
#include <complex>
#include <numeric>
namespace autoaudio {
class Analysis {
  ebur128_state *meter = nullptr;
  double sr = 48000;
  int channels = 2;
  static constexpr int N = 4096;
  std::array<std::array<std::complex<double>, N>, 2> fft{};
  int position = 0;
  std::array<double, N> window{};
  std::array<double, N / 2> finePower{};
  std::array<uint64_t, N / 2> resonanceVotes{};
  std::array<uint64_t, 81> levelHistogram{};  // active 20 ms windows, -80..0 dBFS
  std::array<uint64_t, 101> allHistogram{};   // every 20 ms window above -100 dBFS
  std::array<float, 1500> onsets{};
  size_t onsetPosition = 0, onsetCount = 0;
  uint64_t levelFrames = 0, activeWindows = 0, allWindows = 0, clipped = 0, transients = 0;
  double levelEnergy = 0, sumL = 0, sumR = 0, flatnessSum = 0;
  float previousLevel = -80, estimatedTempo = 0, rhythmStrength = 0;
  // Low-frequency (< 150 Hz) stereo relationship from one-pole lowpassed channels.
  double lowCoef = 0, lowL = 0, lowR = 0, lowLL = 0, lowRR = 0, lowLR = 0;
  // Recording-quality detectors (DSP revision 5).
  double lowWindowEnergy = 0;                   // low-band energy of the current 20 ms window
  float previousLowLevel = -100;
  double sibilantWeighted = 0, sibilantWeight = 0; // centre of energy of the sibilant frames
  std::array<double, 64> noteLevel{};   // summed level (dB) of the frames in which this bin was the low note
  std::array<uint32_t, 64> noteCount{};
  uint64_t sibilantFrames = 0;
  uint64_t lowBursts = 0;                       // low-band-only onsets (plosive-like)
  double diffRate = 0, fastRate = 0;            // rates of the two estimates below, set in reset()
  double diffPower[2] = {1.e-6, 1.e-6};         // slow (50 ms) power of the second difference
  double diffFast[2] = {1.e-6, 1.e-6};          // fast (2 ms) power, clamped so a spike cannot lift it
  float prev1[2] = {0, 0}, prev2[2] = {0, 0};
  int64_t spikeStart[2] = {-1, -1}, spikeLast[2] = {-1, -1}; // current spike event (merged runs)
  uint64_t clicks = 0;
  int flatRun[2] = {0, 0}, hotRun[2] = {0, 0};
  uint64_t clipRunCount = 0;
  float clipTop = 0;
  // Decay after onsets: level at the onset, measured five windows (100 ms) later.
  int decayCountdown = 0;
  float decayStart = 0;
  double decaySum = 0;
  uint64_t decayCount = 0;
  // Per-frame log power at the 50 Hz and 60 Hz bins: hum is steady, music is not.
  double humLog[2] = {0, 0}, humLogSq[2] = {0, 0};
  // Tail after a phrase ending: windows needed to fall from 10 dB to 25 dB below the phrase level.
  std::array<float, 10> recentLevels{};
  size_t recentPosition = 0;
  float tailReference = -100;
  int tailWindows = -1; // -1 = not falling
  std::array<uint32_t, 76> tailHistogram{};
  uint64_t tailCount = 0;
  void estimateRhythm() {
    if (onsetCount < 400)
      return;
    const size_t count = std::min(onsetCount, onsets.size());
    auto value = [&](size_t i) {
      return onsets[(onsetPosition + onsets.size() - count + i) % onsets.size()];
    };
    float best = 0;
    int lagBest = 0;
    for (int lag = 17; lag <= 50; ++lag) {
      double cross = 0, a = 0, b = 0;
      for (size_t i = size_t(lag); i < count; ++i) {
        const double x = value(i), y = value(i - size_t(lag));
        cross += x * y;
        a += x * x;
        b += y * y;
      }
      float score = float(cross / std::max(1.e-9, std::sqrt(a * b)));
      if (score > best) {
        best = score;
        lagBest = lag;
      }
    }
    rhythmStrength = best;
    estimatedTempo = best > .45f && lagBest ? 3000.f / float(lagBest) : 0;
  }
  std::array<double, bands> power{};
  uint64_t frames = 0, fftFrames = 0;
  mutable uint64_t lastPeakAnalysis = ~uint64_t(0);
  mutable std::array<float, 3> cachedPeakHz{500, 2000, 6000}, cachedPeakDepth{};
  bool belongsToHarmonicSeries(int bin) const {
    // Look for the fundamental and at least two other persistent integer partials.
    auto persistentNear = [&](double expected) {
      int center = int(std::round(expected));
      for (int k = std::max(5, center - 1); k <= std::min(N / 2 - 6, center + 1); ++k)
        if (resonanceVotes[size_t(k)] >= .4 * fftFrames &&
            finePower[size_t(k)] >= std::max(finePower[size_t(k - 1)], finePower[size_t(k + 1)]))
          return true;
      return false;
    };
    for (int order = 1; order <= 8; ++order) {
      double spacing = double(bin) / order, fundamentalHz = spacing * sr / N;
      if (spacing < 4 || fundamentalHz < 55 || fundamentalHz > 1800 || !persistentNear(spacing))
        continue;
      int matches = 1;
      for (int h = 2; h <= 8 && spacing * h < N / 2 - 6; ++h)
        if (persistentNear(spacing * h) && ++matches >= 3)
          return true;
    }
    return false;
  }
  double energy = 0, ll = 0, rr = 0, lr = 0, active = 0;
  float peak = 0, blockPeak = 0;
  // Peak of the signal cut off at 16 kHz (eighth-order low-pass), as lossy encoders cut it. A
  // limited signal overshoots when its top octave is removed; the amount is what an encoded file
  // can exceed the measured true peak by.
  double codecB[4][3]{}, codecA[4][2]{}, codecZ[2][4][2]{};
  float codecMax = 0;
  bool codecOn = false;
  void transform(std::array<std::complex<double>, N> &x) {
    for (int i = 1, j = 0; i < N; i++) {
      int bit = N >> 1;
      for (; j & bit; bit >>= 1)
        j ^= bit;
      j ^= bit;
      if (i < j)
        std::swap(x[i], x[j]);
    }
    for (int len = 2; len <= N; len <<= 1) {
      std::complex<double> wlen = std::polar(1., -2 * pi / len);
      for (int i = 0; i < N; i += len) {
        std::complex<double> w = 1;
        for (int j = 0; j < len / 2; j++) {
          auto u = x[i + j], v = x[i + j + len / 2] * w;
          x[i + j] = u + v;
          x[i + j + len / 2] = u - v;
          w *= wlen;
        }
      }
    }
  }

public:
  Analysis() = default;
  ~Analysis() {
    if (meter)
      ebur128_destroy(&meter);
  }
  Analysis(const Analysis &) = delete;
  Analysis &operator=(const Analysis &) = delete;
  // `encoderCut` switches the 16 kHz cut on (two eighth-order filters per sample). Only the
  // output of a master needs it; without it codecPeak reads as the true peak.
  void reset(double rate, int ch, bool encoderCut = true) {
    sr = rate;
    channels = ch;
    diffRate = 1 - std::exp(-1 / (sr * .05));
    fastRate = 1 - std::exp(-1 / (sr * .002));
    if (meter)
      ebur128_destroy(&meter);
    meter = ebur128_init(unsigned(ch), static_cast<unsigned long>(rate),
                         EBUR128_MODE_I | EBUR128_MODE_S | EBUR128_MODE_LRA |
                             EBUR128_MODE_TRUE_PEAK | EBUR128_MODE_HISTOGRAM);
    if (!meter)
      throw std::bad_alloc();
    position = 0;
    codecOn = encoderCut && rate >= 40000;
    codecMax = 0;
    for (auto &channel : codecZ)
      for (auto &section : channel)
        section[0] = section[1] = 0;
    if (codecOn) {
      static const double q[4] = {.50979558, .60134489, .89997622, 2.56291545}; // Butterworth, order 8
      const double w = 2 * pi * 16000 / rate, cs = std::cos(w), sn = std::sin(w);
      for (int k = 0; k < 4; ++k) {
        const double alpha = sn / (2 * q[k]), a0 = 1 + alpha;
        codecB[k][0] = codecB[k][2] = (1 - cs) / 2 / a0;
        codecB[k][1] = (1 - cs) / a0;
        codecA[k][0] = -2 * cs / a0;
        codecA[k][1] = (1 - alpha) / a0;
      }
    }
    lastPeakAnalysis = ~uint64_t(0);
    power.fill(0);
    finePower.fill(0);
    resonanceVotes.fill(0);
    levelHistogram.fill(0);
    allHistogram.fill(0);
    onsets.fill(0);
    onsetPosition = onsetCount = 0;
    levelFrames = activeWindows = allWindows = clipped = transients = 0;
    levelEnergy = sumL = sumR = flatnessSum = 0;
    previousLevel = -80;
    estimatedTempo = rhythmStrength = 0;
    lowCoef = 1 - std::exp(-2 * pi * 150 / sr);
    lowL = lowR = lowLL = lowRR = lowLR = 0;
    lowWindowEnergy = 0;
    previousLowLevel = -100;
    lowBursts = clicks = clipRunCount = decayCount = 0;
    for (int c = 0; c < 2; ++c) {
      diffPower[c] = diffFast[c] = 1.e-6;
      prev1[c] = prev2[c] = 0;
      spikeStart[c] = spikeLast[c] = -1;
      flatRun[c] = hotRun[c] = 0;
    }
    clipTop = 0;
    decayCountdown = 0;
    decayStart = 0;
    decaySum = 0;
    humLog[0] = humLog[1] = humLogSq[0] = humLogSq[1] = 0;
    recentLevels.fill(-100.f);
    recentPosition = 0;
    tailReference = -100;
    tailWindows = -1;
    tailHistogram.fill(0);
    tailCount = 0;
    for (int i = 0; i < N; ++i)
      window[size_t(i)] = .5 - .5 * std::cos(2 * pi * i / (N - 1));
    frames = fftFrames = 0;
    sibilantWeighted = sibilantWeight = 0;
    sibilantFrames = 0;
    noteLevel.fill(0);
    noteCount.fill(0);
    energy = ll = rr = lr = active = 0;
    peak = 0;
  }
  void add(const float *interleaved, size_t count) {
    if (!meter)
      return;
    ebur128_add_frames_float(meter, interleaved, count);
    blockPeak = 0;
    for (size_t n = 0; n < count; n++) {
      float l = finite(interleaved[n * channels]),
            r = channels == 2 ? finite(interleaved[n * channels + 1]) : l;
      double e = (double(l) * l + double(r) * r) / 2;
      energy += e;
      ll += double(l) * l;
      rr += double(r) * r;
      lr += double(l) * r;
      lowL += lowCoef * (l - lowL);
      lowR += lowCoef * (r - lowR);
      lowLL += lowL * lowL;
      lowRR += lowR * lowR;
      lowLR += lowL * lowR;
      lowWindowEnergy += (lowL * lowL + lowR * lowR) / 2;
      // Clicks: second-difference spikes far above BOTH a slow (50 ms) and a fast (2 ms) local
      // power estimate. Spikes closer than 32 samples belong to one event; an event counts as a
      // click only if it spans at most 16 samples. Noise bursts (hi-hats, snares) keep spiking while
      // the fast estimate ramps up, so their events grow long and are not counted. Flat tops: runs
      // of (nearly) identical loud samples, which survive normalisation below full scale.
      const float sample[2] = {l, r};
      const int64_t index = int64_t(frames);
      for (int c = 0; c < (channels == 2 ? 2 : 1); ++c) {
        const float x = sample[c];
        const float d = x - 2 * prev1[c] + prev2[c];
        const double d2 = double(d) * d;
        const bool spike = d2 > 100 * diffPower[c] && d2 > 100 * diffFast[c] && std::abs(d) > .02f;
        if (spikeStart[c] >= 0 && index - spikeLast[c] > 32) {
          if (spikeLast[c] - spikeStart[c] < 16)
            clicks++;
          spikeStart[c] = -1;
        }
        if (spike) {
          if (spikeStart[c] < 0)
            spikeStart[c] = index;
          spikeLast[c] = index;
        } else
          diffPower[c] += diffRate * (d2 - diffPower[c]);
        diffFast[c] += fastRate * (std::min(d2, 25 * diffFast[c] + 1.e-9) - diffFast[c]);
        const bool flat = std::abs(x - prev1[c]) < 1.e-4f && std::abs(x) > .5f;
        flatRun[c] = flat ? flatRun[c] + 1 : 0;
        hotRun[c] = std::abs(x) >= .985f ? hotRun[c] + 1 : 0;
        if (flatRun[c] == 4 || hotRun[c] == 3) {
          clipRunCount++;
          clipTop = std::max(clipTop, std::abs(x));
        }
        prev2[c] = prev1[c];
        prev1[c] = x;
      }
      if (codecOn)
        for (int c = 0; c < 2; ++c) {
          double x = c ? r : l;
          for (int k = 0; k < 4; ++k) {
            const double y = codecB[k][0] * x + codecZ[c][k][0];
            codecZ[c][k][0] = codecB[k][1] * x - codecA[k][0] * y + codecZ[c][k][1];
            codecZ[c][k][1] = codecB[k][2] * x - codecA[k][1] * y;
            x = y;
          }
          codecMax = std::max(codecMax, float(std::abs(x)));
        }
      blockPeak = std::max({blockPeak, std::abs(l), std::abs(r)});
      peak = std::max(peak, blockPeak);
      frames++;
      sumL += l;
      sumR += r;
      clipped += uint64_t(std::abs(l) >= 1) + (channels == 2 ? uint64_t(std::abs(r) >= 1) : 0);
      levelEnergy += e;
      if (++levelFrames >= uint64_t(std::max(1., sr * .02))) {
        const float level =
            float(10 * std::log10(std::max(1.e-16, levelEnergy / double(levelFrames))));
        if (level > -100) {
          allHistogram[size_t(std::clamp(int(std::round(level + 100)), 0, 100))]++;
          allWindows++;
        }
        if (level > -60) {
          levelHistogram[size_t(std::clamp(int(std::round(level + 80)), 0, 80))]++;
          activeWindows++;
          active += double(levelFrames) / sr;
        }
        const float onset = level > -45 ? std::clamp(level - previousLevel - 3, 0.f, 20.f) : 0.f;
        onsets[onsetPosition] = onset;
        if (onset >= 6)
          transients++;
        // Decay 100 ms after an onset (one measurement at a time).
        if (decayCountdown > 0 && --decayCountdown == 0 && level > -100) {
          decaySum += std::max(0.f, decayStart - level);
          decayCount++;
        }
        if (onset >= 6 && decayCountdown == 0) {
          decayCountdown = 5;
          decayStart = level;
        }
        // Tail: once the level has fallen 10 dB below the loudest of the last 200 ms, count the
        // windows until it is 25 dB below. A new onset or 1.5 s without reaching it discards the
        // event (bleed and noise are not a tail). Dry sources take one or two windows.
        if (tailWindows >= 0) {
          ++tailWindows;
          if (level <= tailReference - 25) {
            tailHistogram[size_t(std::min(tailWindows, 75))]++;
            tailCount++;
            tailWindows = -1;
          } else if (level > tailReference - 8 || tailWindows > 75)
            tailWindows = -1;
        } else {
          const float recent = *std::max_element(recentLevels.begin(), recentLevels.end());
          if (recent > -40 && level <= recent - 10) {
            tailReference = recent;
            tailWindows = 0;
            if (level <= recent - 25) {
              tailHistogram[0]++;
              tailCount++;
              tailWindows = -1;
            }
          }
        }
        recentLevels[recentPosition] = level;
        recentPosition = (recentPosition + 1) % recentLevels.size();
        // Plosive-like bursts: the low band suddenly dominates a window although it sat well below
        // the programme in the previous one (a kick track keeps its lows dominant and is not counted).
        const float lowLevel =
            float(10 * std::log10(std::max(1.e-16, lowWindowEnergy / double(levelFrames))));
        if (lowLevel > -50 && lowLevel - previousLowLevel >= 8 && lowLevel >= level - 6 &&
            previousLowLevel <= previousLevel - 10)
          lowBursts++;
        previousLowLevel = lowLevel;
        lowWindowEnergy = 0;
        onsetPosition = (onsetPosition + 1) % onsets.size();
        if (++onsetCount % 100 == 0)
          estimateRhythm();
        previousLevel = level;
        levelEnergy = 0;
        levelFrames = 0;
      }
      fft[0][position] = l * window[size_t(position)];
      fft[1][position] = r * window[size_t(position)];
      if (++position == N) {
        position = 0;
        for (auto &f : fft)
          transform(f);
        std::array<double, N / 2> framePower{};
        double sum = 0, logs = 0;
        int bins = 0;
        for (int k = 1; k < N / 2; k++) {
          const double v = (std::norm(fft[0][k]) + std::norm(fft[1][k])) / (N * N * .75);
          framePower[size_t(k)] = v;
          finePower[size_t(k)] += v;
          const double hz = k * sr / N;
          if (hz >= 100 && hz <= std::min(16000., sr * .45)) {
            sum += v;
            logs += std::log(std::max(1.e-20, v));
            ++bins;
          }
        }
        if (bins && sum > 1.e-14)
          flatnessSum += std::exp(logs / bins) / (sum / bins);
        {
          // Low notes: the strongest component between 35 and 260 Hz of this frame is the note
          // being played; its level is filed under that note. A note whose usual level stands
          // above that of the other notes rings (instrument or room), however often it is played.
          int strongest = -1;
          double most = 0;
          for (int k = 1; k < N / 2 && k < int(noteLevel.size()); k++) {
            const double hz = k * sr / N;
            if (hz >= 35 && hz <= 260 && framePower[size_t(k)] > most) {
              most = framePower[size_t(k)];
              strongest = k;
            }
          }
          if (strongest > 0 && most > 1.e-8) {
            noteLevel[size_t(strongest)] += 10 * std::log10(most);
            noteCount[size_t(strongest)]++;
          }
        }
        {
          // Sibilant frames: the range from 4 to 12 kHz carries more than everything below it.
          // Their centre of energy between 3 and 14 kHz is where this source's "s" sounds sit.
          double high = 0, rest = 0, weighted = 0, weight = 0;
          for (int k = 1; k < N / 2; k++) {
            const double hz = k * sr / N, v = framePower[size_t(k)];
            if (hz >= 4000 && hz <= 12000)
              high += v;
            else if (hz >= 150 && hz < 4000)
              rest += v;
            if (hz >= 3000 && hz <= 14000) {
              weighted += hz * v;
              weight += v;
            }
          }
          if (high > rest && high > 1.e-7 && weight > 0) {
            sibilantWeighted += weighted;
            sibilantWeight += weight;
            ++sibilantFrames;
          }
        }
        for (int h = 0; h < 2; ++h) {
          const int k = int(std::round((h ? 60. : 50.) * N / sr));
          double p = 0;
          for (int j = std::max(1, k - 1); j <= std::min(N / 2 - 1, k + 1); ++j)
            p = std::max(p, framePower[size_t(j)]);
          const double lp = 10 * std::log10(std::max(1.e-20, p));
          humLog[h] += lp;
          humLogSq[h] += lp * lp;
        }
        for (int k = 5; k < N / 2 - 5; ++k) {
          double background = 0;
          for (int j : {-5, -4, -3, 3, 4, 5})
            background += framePower[size_t(k + j)];
          if (framePower[size_t(k)] > 1.e-9 && framePower[size_t(k)] > 6.3 * background / 6)
            resonanceVotes[size_t(k)]++;
        }
        for (int k = 1; k < N / 2; k++) {
          double hz = k * sr / N;
          if (hz < 20 || hz > sr / 2)
            continue;
          int b = int(std::round(std::log(hz / 30) / std::log(600.) * (bands - 1)));
          if (b >= 0 && b < bands)
            power[size_t(b)] += (std::norm(fft[0][k]) + std::norm(fft[1][k])) / (N * N * .75);
        }
        fftFrames++;
      }
    }
  }
  Features get() const {
    Features f;
    f.seconds = double(frames) / sr;
    f.activeSeconds = active;
    f.valid = active >= limits::minimumAnalysisSeconds;
    f.peak = db(peak);
    f.livePeak = db(blockPeak);
    f.rms = frames ? float(10 * std::log10(std::max(1.e-16, energy / frames))) : -100;
    f.crest = f.peak - f.rms;
    f.correlation = float(lr / std::max(1.e-15, std::sqrt(ll * rr)));
    f.lowCorrelation = lowLL + lowRR > 1.e-12
                           ? float(lowLR / std::max(1.e-15, std::sqrt(lowLL * lowRR)))
                           : 1.f;
    f.sideRatio = float(std::max(0., ll + rr - 2 * lr) / std::max(1.e-15, ll + rr + 2 * lr));
    double value = 0;
    if (meter) {
      ebur128_loudness_global(meter, &value);
      f.lufs = std::isfinite(value) ? float(value) : -100;
      ebur128_loudness_momentary(meter, &value);
      f.momentary = std::isfinite(value) ? float(value) : -100;
      ebur128_loudness_shortterm(meter, &value);
      f.shortTerm = std::isfinite(value) ? float(value) : -100;
      double tp = 0;
      for (int c = 0; c < channels; c++) {
        ebur128_true_peak(meter, unsigned(c), &value);
        tp = std::max(tp, value);
      }
      f.truePeak = db(float(tp));
      f.codecPeak = codecOn && peak > 1.e-6f ? f.truePeak + std::max(0.f, db(codecMax) - db(peak)) : f.truePeak;
      if (ebur128_loudness_range(meter, &value) == EBUR128_SUCCESS && std::isfinite(value))
        f.lra = float(value);
    }
    f.decayDb = decayCount ? float(decaySum / double(decayCount)) : 0.f;
    f.balanceDb = (ll > 1.e-9 || rr > 1.e-9) ? float(10 * std::log10(std::max(1.e-12, ll) / std::max(1.e-12, rr))) : 0.f;
    f.balanceDb = std::clamp(f.balanceDb, -60.f, 60.f);
    if (tailCount >= 8) {
      uint64_t seen = 0;
      for (size_t i = 0; i < tailHistogram.size(); ++i) {
        seen += tailHistogram[i];
        if (seen * 2 >= tailCount) {
          f.tailMs = 20.f * float(i) + 10.f;
          break;
        }
      }
    }
    f.plosiveRate = active > 0 ? float(double(lowBursts) / active) : 0;
    f.sibilantHz = sibilantFrames >= 4 && sibilantWeight > 0 ? float(sibilantWeighted / sibilantWeight) : 0.f;
    {
      // Notes heard at least eight times; the usual note level is their median weighted by count.
      std::vector<std::pair<double, uint32_t>> notes;
      uint64_t total = 0;
      for (size_t k = 0; k < noteLevel.size(); ++k)
        if (noteCount[k] >= 8) {
          notes.push_back({noteLevel[k] / noteCount[k], noteCount[k]});
          total += noteCount[k];
        }
      if (notes.size() >= 3) {
        std::sort(notes.begin(), notes.end());
        double median = notes.back().first;
        uint64_t seen = 0;
        for (auto &n : notes) {
          seen += n.second;
          if (2 * seen >= total) {
            median = n.first;
            break;
          }
        }
        for (size_t k = 0; k < noteLevel.size(); ++k) {
          if (noteCount[k] < 8)
            continue;
          const float excess = float(noteLevel[k] / noteCount[k] - median);
          if (excess < 3)
            continue;
          const float hz = float(double(k) * sr / N);
          if (excess > f.hotDb[0]) {
            f.hotDb[1] = f.hotDb[0];
            f.hotHz[1] = f.hotHz[0];
            f.hotDb[0] = excess;
            f.hotHz[0] = hz;
          } else if (excess > f.hotDb[1]) {
            f.hotDb[1] = excess;
            f.hotHz[1] = hz;
          }
        }
      }
    }
    f.clickRate = frames ? float(double(clicks) / (double(frames) / sr)) : 0;
    f.clipRuns = clipRunCount;
    f.clipLevel = clipRunCount >= 3 ? clipTop : 0.f;
    double sum = 0, weighted = 0;
    for (int b = 0; b < bands; b++) {
      double p = power[b] / std::max(uint64_t(1), fftFrames);
      f.spectrum[b] = float(10 * std::log10(std::max(1.e-16, p)));
      sum += p;
      weighted += p * bandHz(b);
    }
    f.centroid = float(weighted / std::max(1.e-15, sum));
    f.flatness = float(flatnessSum / std::max(uint64_t(1), fftFrames));
    f.activity = f.seconds > 0 ? float(active / f.seconds) : 0;
    f.transientDensity = active > 0 ? float(double(transients) / active) : 0;
    f.tempo = estimatedTempo;
    f.tempoStrength = rhythmStrength;
    f.clippedSamples = clipped;
    f.dcDb = frames ? db(float(std::max(std::abs(sumL), std::abs(sumR)) / double(frames))) : -100;
    auto percentile = [](const auto &histogram, uint64_t total, double q, int offset) {
      uint64_t seen = 0;
      for (size_t i = 0; i < histogram.size(); ++i) {
        seen += histogram[i];
        if (double(seen) >= double(total) * q)
          return float(int(i) - offset);
      }
      return float(-offset);
    };
    f.levelSpread = activeWindows ? percentile(levelHistogram, activeWindows, .9, 80) -
                                        percentile(levelHistogram, activeWindows, .1, 80)
                                  : 0;
    f.noiseFloor = allWindows ? percentile(allHistogram, allWindows, .1, 100) : -100;
    // Mains hum: a 50 or 60 Hz fundamental plus at least two harmonics, each narrow against the
    // bins two steps away (harmonics are only 4-5 bins apart at this resolution), and steady from
    // frame to frame (standard deviation under 4 dB): music at those frequencies comes and goes.
    if (fftFrames >= 8) {
      auto contrastAt = [&](int k) {
        double partial = 0;
        for (int j = std::max(1, k - 1); j <= std::min(N / 2 - 1, k + 1); ++j)
          partial = std::max(partial, finePower[size_t(j)]);
        const double bg = (finePower[size_t(std::max(1, k - 2))] + finePower[size_t(k + 2)]) / 2;
        return float(10 * std::log10(std::max(1.e-20, partial) / std::max(1.e-20, bg)));
      };
      for (int h = 0; h < 2; ++h) {
        const float f0 = h ? 60.f : 50.f;
        const double mean = humLog[h] / double(fftFrames);
        const double variance = std::max(0., humLogSq[h] / double(fftFrames) - mean * mean);
        if (std::sqrt(variance) > 4)
          continue;
        int persistent = 0;
        float fundamental = 0, total = 0;
        for (int order = 1; order <= 4; ++order) {
          const int k = int(std::round(f0 * order * N / sr));
          if (k < 3 || k >= N / 2 - 3)
            continue;
          const float contrast = contrastAt(k);
          if (order == 1)
            fundamental = contrast;
          if (contrast >= 10) {
            persistent++;
            total += contrast;
          }
        }
        if (persistent >= 3 && fundamental >= 10 && total / 3 > f.humDb) {
          f.humHz = f0;
          f.humDb = total / 3;
        }
      }
    }
    // Conservative harmonic protection: do not mistake a strongly tonal signal's
    // intentional partials for unwanted resonances.
    if (f.valid && f.flatness >= .08f) {
      if (lastPeakAnalysis == fftFrames) {
        f.resonanceHz = cachedPeakHz;
        f.resonanceDb = cachedPeakDepth;
        return f;
      }
      std::array<int, 3> chosen{-1, -1, -1};
      for (int slot = 0; slot < 3; ++slot) {
        float best = 8;
        for (int k = 5; k < N / 2 - 5; ++k) {
          const float hz = float(k * sr / N);
          if (hz < 180 || hz > 9000 || resonanceVotes[size_t(k)] < fftFrames * .4)
            continue;
          bool close = false;
          for (int j = 0; j < slot; ++j)
            if (chosen[size_t(j)] >= 0 &&
                std::abs(std::log2(float(k) / float(chosen[size_t(j)]))) < .45f)
              close = true;
          if (close)
            continue;
          double bg = 0;
          for (int j : {-5, -4, -3, 3, 4, 5})
            bg += finePower[size_t(k + j)];
          const float contrast = float(
              10 * std::log10(std::max(1.e-20, finePower[size_t(k)]) / std::max(1.e-20, bg / 6)));
          if (contrast > best &&
              finePower[size_t(k)] >=
                  std::max(finePower[size_t(k - 1)], finePower[size_t(k + 1)]) &&
              !belongsToHarmonicSeries(k)) {
            best = contrast;
            chosen[size_t(slot)] = k;
          }
        }
        if (chosen[size_t(slot)] >= 0) {
          f.resonanceHz[size_t(slot)] = float(chosen[size_t(slot)] * sr / N);
          f.resonanceDb[size_t(slot)] = best;
        }
      }
      cachedPeakHz = f.resonanceHz;
      cachedPeakDepth = f.resonanceDb;
      lastPeakAnalysis = fftFrames;
    }
    return f;
  }
};
} // namespace autoaudio
