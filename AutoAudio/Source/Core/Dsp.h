#pragma once
// Fixed-cost, allocation-free processing blocks (DSP revision 5). Everything here runs on the
// audio thread after prepare(); no block allocates, locks or waits while processing.
#include "Types.h"
#include <vector>
namespace autoaudio {
class Biquad {
  double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

public:
  void reset() { z1 = z2 = 0; }
  enum Kind { Lowpass, Highpass, Bandpass, Bell, LowShelf, HighShelf, Notch };
  void set(Kind type, double sr, double hz, double dB = 0, double q = .70710678) {
    hz = std::clamp(hz, 5., sr * .45);
    const double w = 2 * pi * hz / sr, c = std::cos(w), s = std::sin(w), A = std::pow(10., dB / 40),
                 alpha = s / (2 * q);
    double x0 = 1, x1 = 0, x2 = 0, y0 = 1, y1 = 0, y2 = 0;
    if (type == Lowpass) {
      x0 = (1 - c) / 2;
      x1 = 1 - c;
      x2 = x0;
      y0 = 1 + alpha;
      y1 = -2 * c;
      y2 = 1 - alpha;
    }
    if (type == Highpass) {
      x0 = (1 + c) / 2;
      x1 = -(1 + c);
      x2 = x0;
      y0 = 1 + alpha;
      y1 = -2 * c;
      y2 = 1 - alpha;
    }
    if (type == Bandpass) {
      x0 = alpha;
      x1 = 0;
      x2 = -alpha;
      y0 = 1 + alpha;
      y1 = -2 * c;
      y2 = 1 - alpha;
    }
    if (type == Notch) {
      x0 = 1;
      x1 = -2 * c;
      x2 = 1;
      y0 = 1 + alpha;
      y1 = -2 * c;
      y2 = 1 - alpha;
    }
    if (type == Bell) {
      x0 = 1 + alpha * A;
      x1 = -2 * c;
      x2 = 1 - alpha * A;
      y0 = 1 + alpha / A;
      y1 = -2 * c;
      y2 = 1 - alpha / A;
    }
    const double t = 2 * std::sqrt(A) * alpha;
    if (type == LowShelf) {
      x0 = A * ((A + 1) - (A - 1) * c + t);
      x1 = 2 * A * ((A - 1) - (A + 1) * c);
      x2 = A * ((A + 1) - (A - 1) * c - t);
      y0 = (A + 1) + (A - 1) * c + t;
      y1 = -2 * ((A - 1) + (A + 1) * c);
      y2 = (A + 1) + (A - 1) * c - t;
    }
    if (type == HighShelf) {
      x0 = A * ((A + 1) + (A - 1) * c + t);
      x1 = -2 * A * ((A - 1) + (A + 1) * c);
      x2 = A * ((A + 1) + (A - 1) * c - t);
      y0 = (A + 1) - (A - 1) * c + t;
      y1 = 2 * ((A - 1) - (A + 1) * c);
      y2 = (A + 1) - (A - 1) * c - t;
    }
    b0 = x0 / y0;
    b1 = x1 / y0;
    b2 = x2 / y0;
    a1 = y1 / y0;
    a2 = y2 / y0;
  }
  float tick(float x) {
    double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    if (!std::isfinite(y)) {
      reset();
      return 0;
    }
    return float(y);
  }
  // Steady-state magnitude response at `hz`, dB (interface display of the planned curve).
  double magnitudeDb(double hz, double sr) const {
    const double w = 2 * pi * std::clamp(hz, 1., sr * .499) / sr;
    const double c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
    const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
    const double dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
    const double mag = std::sqrt((nr * nr + ni * ni) / std::max(1.e-24, dr * dr + di * di));
    return 20 * std::log10(std::max(1.e-12, mag));
  }
};
// Magnitude of the static EQ stages of a snapshot at `hz`, dB (what the plan intends tonally).
inline double eqResponseDb(const Settings &s, double hz, double sr) {
  Biquad f;
  double total = 0;
  f.set(Biquad::Highpass, sr, s.hpf);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::LowShelf, sr, s.lowHz, s.lowDb);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::Bell, sr, s.midHz, s.midDb, 1);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::HighShelf, sr, s.highHz, s.highDb);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::Lowpass, sr, std::min(double(s.lpf), sr * .45));
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::Bell, sr, s.bodyHz, s.bodyDb, 1);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::Bell, sr, s.presenceHz, s.presenceDb, 1);
  total += f.magnitudeDb(hz, sr);
  f.set(Biquad::HighShelf, sr, s.airHz, s.airDb);
  total += f.magnitudeDb(hz, sr);
  return total;
}
class Compressor {
  float env = 0, reduction = 0;
  double sr = 48000, at = .99, rel = .999;

public:
  void prepare(double rate) {
    sr = rate;
    env = reduction = 0;
  }
  void times(float attack, float release) {
    at = std::exp(-1 / (.001 * std::max(attack, .1f) * sr));
    rel = std::exp(-1 / (.001 * std::max(release, 10.f) * sr));
  }
  float tick(float peak, float threshold, float ratio, float maxReduction = 1.e9f) {
    double coeff = peak > env ? at : rel;
    env = float(coeff * env + (1 - coeff) * peak);
    float over = db(env) - threshold;
    constexpr float knee = 6;
    float gr = over <= -knee / 2
                   ? 0
                   : (over >= knee / 2 ? over : std::pow(over + knee / 2, 2) / (2 * knee));
    reduction = std::min(maxReduction, std::max(0.f, gr) * (1 - 1 / std::max(1.f, ratio)));
    return gain(-reduction);
  }
  float gr() const { return reduction; }
};
// Gentle downward expander (2:1 below the detector level, bounded depth).
class Expander {
  float env = 0, reduction = 0;
  double at = .99, rel = .999;

public:
  void prepare(double sr) {
    env = reduction = 0;
    at = std::exp(-1 / (.002 * sr));
    rel = std::exp(-1 / (.12 * sr));
  }
  float tick(float peak, float thresholdDb, float depthDb) {
    double coeff = peak > env ? at : rel;
    env = float(coeff * env + (1 - coeff) * peak);
    if (depthDb <= .001f) {
      reduction = 0;
      return 1;
    }
    const float under = thresholdDb - db(env);
    reduction = under <= 0 ? 0.f : std::min(depthDb, under * .5f);
    return gain(-reduction);
  }
  float gr() const { return reduction; }
};
// Stereo-linked, self-triggered cut measured relative to broadband energy.
class DynamicBell {
  Biquad detector[2], filter[2];
  double sr = 48000, attack = .99, release = .999, wideRate = .999;
  float hz = 1000, q = 2, depth = 0, threshold = -12;
  float bandPower = 0, widePower = 0, reduction = 0;
  unsigned control = 0;

public:
  void prepare(double rate) {
    sr = rate;
    attack = std::exp(-1 / (sr * .008));
    release = std::exp(-1 / (sr * .12));
    wideRate = std::exp(-1 / (sr * .05));
    bandPower = widePower = reduction = 0;
    control = 0;
    for (int c = 0; c < 2; ++c) {
      detector[c].reset();
      filter[c].reset();
    }
  }
  void configure(float frequency, float quality, float maxCut, float trigger) {
    hz = std::clamp(frequency, 40.f, float(sr * .4));
    q = std::clamp(quality, .5f, 8.f);
    depth = std::clamp(maxCut, 0.f, 6.f);
    threshold = std::clamp(trigger, -36.f, -1.f);
    for (auto &f : detector)
      f.set(Biquad::Bandpass, sr, hz, 0, q);
  }
  float reductionDb() const { return reduction; }
  void process(float &l, float &r) {
    if (depth < .001f && reduction < .001f)
      return;
    float dl = detector[0].tick(l), dr = detector[1].tick(r);
    float bp = .5f * (dl * dl + dr * dr), wp = .5f * (l * l + r * r);
    double rate = bp > bandPower ? attack : release;
    bandPower = float(rate * bandPower + (1 - rate) * bp);
    widePower = float(wideRate * widePower + (1 - wideRate) * wp);
    if (control++ % 64 == 0) {
      float relative = 10 * std::log10(std::max(1.e-16f, bandPower) / std::max(1.e-16f, widePower));
      float wanted =
          widePower > 1.e-10f ? depth * std::clamp((relative - threshold) / 6, 0.f, 1.f) : 0;
      reduction += .15f * (wanted - reduction);
      for (auto &f : filter)
        f.set(Biquad::Bell, sr, hz, -reduction, q);
    }
    l = filter[0].tick(l);
    r = filter[1].tick(r);
  }
};
class LevelRider {
  double fastRate = 0, slowRate = 0, downRate = 0, upRate = 0, sr = 48000;
  float fast = 0, slow = 0, correction = 0;
  uint64_t samples = 0;

public:
  void prepare(double rate) {
    sr = rate;
    fast = slow = correction = 0;
    samples = 0;
    fastRate = std::exp(-1 / (sr * .08));
    slowRate = std::exp(-1 / (sr * 12)); // long-term reference: the level the phrases are ridden toward
    downRate = std::exp(-1 / (sr * .02)); // a loud phrase is caught within 20 ms
    upRate = std::exp(-1 / (sr * .3));    // quiet phrases are lifted over 300 ms, never ahead of a consonant
  }
  void process(float &l, float &r, float strength) {
    const float power = .5f * (l * l + r * r);
    fast = float(fastRate * fast + (1 - fastRate) * power);
    if (samples == uint64_t(sr))
      slow = fast; // seed the long-term reference from the first second
    slow = float(slowRate * slow + (1 - slowRate) * power);
    ++samples;
    if (strength <= 1.e-6f && std::abs(correction) <= 1.e-6f)
      return;
    // Lifts up to 2 + 4·strength dB, cuts up to 2 + 8·strength dB; silence (below -45 dBFS) is never lifted.
    const float s1 = std::clamp(strength, 0.f, 1.f);
    const float wanted =
        samples > uint64_t(sr) && fast > 3.16e-5f
            ? std::clamp(10 * std::log10(std::max(1.e-12f, slow) / fast) * s1, -(2 + 8 * s1), 2 + 4 * s1)
            : 0;
    const double rate = wanted < correction ? downRate : upRate;
    correction = float(rate * correction + (1 - rate) * wanted);
    float g = gain(correction);
    l *= g;
    r *= g;
  }
  float adjustment() const { return correction; }
};
class Delay {
  std::vector<float> buffer;
  size_t pos = 0;

public:
  void prepare(int n) {
    buffer.assign(size_t(std::max(1, n)), 0);
    pos = 0;
  }
  float tick(float x) {
    float y = buffer[pos];
    buffer[pos] = x;
    pos = (pos + 1) % buffer.size();
    return y;
  }
};
// De-click and de-clip with a short lookahead. A damaged region (impulsive discontinuity or a run
// of flat-topped / full-scale samples) is replaced by a cubic Hermite curve between the last clean
// samples before it and the first clean samples after it. Only information already present on
// both sides is used; nothing is claimed to be restored beyond that.
class Repair {
  struct Channel {
    std::vector<float> ring;
    double diffPower = 1.e-6, diffFast = 1.e-6;
    float p1 = 0, p2 = 0;
    bool active = false, fromClip = false;
    int64_t start = 0, end = 0, clean = 0;
    double level = 1.e-6; // broadband power over the last 40 ms of undamaged signal
  };
  std::array<Channel, 2> ch;
  size_t size = 1;
  int look = 1;
  int64_t n = 0;
  double diffRate = 0, fastRate = 0, levelRate = 0;
  bool declick = false;
  float clipLevel = 0;
  float &at(Channel &c, int64_t index) {
    const int64_t m = int64_t(size);
    return c.ring[size_t(((index % m) + m) % m)];
  }
  // A click inside a quiet gap (below -40 dBFS) is erased with a raised-cosine dip to -30 dB: in
  // near-silence the dip is inaudible, and nothing of a codec-smeared click survives it.
  void dip(Channel &c, int64_t a, int64_t b) {
    if (b - a > int64_t(size) - 6 || a - 2 < n - int64_t(size) + 1)
      return;
    const double span = double(b - a + 2);
    for (int64_t i = a; i <= b; ++i) {
      const double w = .5 - .5 * std::cos(2 * pi * double(i - a + 1) / span);
      at(c, i) *= float(1 - .97 * w);
    }
  }
  void interpolate(Channel &c, int64_t a, int64_t b) {
    // Replace samples a..b using p(a-1), p(b+1) and their one-sided slopes.
    if (b - a > int64_t(size) - 6 || a - 2 < n - int64_t(size) + 1)
      return;
    const float y0 = at(c, a - 1), y1 = at(c, b + 1);
    const float m0 = y0 - at(c, a - 2), m1 = at(c, b + 2) - y1;
    const float span = float(b - a + 2);
    for (int64_t i = a; i <= b; ++i) {
      const float t = float(i - a + 1) / span, t2 = t * t, t3 = t2 * t;
      float v = (2 * t3 - 3 * t2 + 1) * y0 + (t3 - 2 * t2 + t) * m0 * span +
                (-2 * t3 + 3 * t2) * y1 + (t3 - t2) * m1 * span;
      at(c, i) = std::clamp(v, -2.f, 2.f);
    }
  }

public:
  void prepare(double sr) {
    look = std::max(8, int(std::round(sr * limits::repairLookaheadSeconds)));
    size = size_t(look + 64);
    for (auto &c : ch) {
      c.ring.assign(size, 0);
      c.diffPower = c.diffFast = 1.e-6;
      c.p1 = c.p2 = 0;
      c.active = c.fromClip = false;
      c.start = c.end = c.clean = 0;
    }
    n = 0;
    diffRate = 1 - std::exp(-1 / (sr * .05));
    fastRate = 1 - std::exp(-1 / (sr * .002));
    levelRate = 1 - std::exp(-1 / (sr * .04));
    for (auto &c : ch)
      c.level = 1.e-6;
  }
  int latency() const { return look; }
  void configure(bool clicks, float clipThreshold) {
    declick = clicks;
    clipLevel = clipThreshold;
  }
  void process(float &l, float &r) {
    float in[2] = {l, r}, out[2];
    for (int k = 0; k < 2; ++k) {
      auto &c = ch[size_t(k)];
      const float x = in[k];
      at(c, n) = x;
      bool damaged = false, clipped = false;
      if (declick) {
        const float d = x - 2 * c.p1 + c.p2;
        const double d2 = double(d) * d;
        // Quiet clicks in gaps are far below -34 dBFS: the repair triggers from -44 dBFS, the ratio
        // tests keep normal programme out of it.
        damaged = d2 > 100 * c.diffPower && d2 > 100 * c.diffFast && std::abs(d) > .006f;
        if (!damaged) {
          c.diffPower += diffRate * (d2 - c.diffPower);
          c.level += levelRate * (double(x) * x - c.level);
        }
        c.diffFast += fastRate * (std::min(d2, 25 * c.diffFast + 1.e-9) - c.diffFast);
      }
      if (clipLevel > 0 && std::abs(x) >= clipLevel)
        damaged = clipped = true;
      c.p2 = c.p1;
      c.p1 = x;
      if (damaged) {
        if (!c.active) {
          c.active = true;
          c.fromClip = clipped;
          c.start = n - 1;
        }
        c.fromClip = c.fromClip || clipped;
        c.end = n;
        c.clean = 0;
      } else if (c.active && ++c.clean >= (c.fromClip ? 3 : 32)) {
        // Clipping regions close after 3 clean samples; click regions wait 32 clean samples so a
        // burst of spikes (noise) is recognised as one long event and left alone.
        c.active = false;
        if (c.end - c.start < look - 6 && (c.fromClip || c.end - c.start <= 32)) {
          // Clicks (often smeared by a codec) ring past the samples that trip the detector: the
          // repaired span starts 8 samples early and runs 24 past the last spike, all of it
          // already inside the ring. In a quiet gap the span is dipped away; elsewhere it is
          // interpolated.
          const int64_t a = c.start - (c.fromClip ? 0 : 8), b = std::min(c.end + (c.fromClip ? 0 : 24), n - 3);
          if (!c.fromClip && c.level < 1.e-4)
            dip(c, a, b);
          else
            interpolate(c, a, b);
        }
      }
      // A region that outgrows the lookahead is left as it is.
      if (c.active && n - c.start >= look - 4)
        c.active = false;
      out[k] = at(c, n - look);
    }
    ++n;
    l = out[0];
    r = out[1];
  }
};
// Mouth-click remover (DSP revision 11). Lip smacks and tongue clicks are bursts of the range above
// about 2 kHz that last a few milliseconds, at any level: between words and on top of a sung note.
// Consonants and sibilants are bursts too, but they last longer. The stage looks 5 ms ahead: a
// burst that rises 12 dB above the recent level of that range and is over within 4 ms is a click,
// and the range is turned down by 16 dB under a smooth window around it, in the delayed signal, so
// nothing before or after is touched. A burst that lasts longer is speech and passes.
// The range is separated with a linear-phase low-pass (2 ms long, 2 kHz) and its complement, so
// the two parts add up to the delayed input exactly and the body of the voice is never changed.
class MouthDeclick {
  struct Channel {
    std::vector<float> input, low, high, gainRing;
    float fastHf = 0, slowHf = 0, peak = 0;
    int64_t start = -1; // centre index of the running burst, -1 = none
    bool tooLong = false;
  };
  std::array<Channel, 2> ch;
  std::vector<float> taps;
  float fastRate = 0, slowRate = 0, reduction = 0;
  int look = 1, half = 0, maxBurst = 1, pre = 1;
  int64_t n = 0;
  size_t size = 1, inputSize = 1;
  bool enabled = false;
  uint64_t removed = 0;
  size_t index(int64_t i) const {
    const int64_t m = int64_t(size);
    return size_t(((i % m) + m) % m);
  }

public:
  void prepare(double sr) {
    fastRate = float(1 - std::exp(-1 / (sr * .0003)));
    slowRate = float(1 - std::exp(-1 / (sr * .04)));
    look = std::max(16, int(std::round(sr * limits::mouthLookaheadSeconds)));
    half = std::max(8, int(std::round(sr * .001)));
    maxBurst = int(sr * .004);
    pre = std::max(2, int(sr * .0007));
    // Hann-windowed sinc, cutoff 2 kHz, unity gain at DC.
    const int count = 2 * half + 1;
    taps.assign(size_t(count), 0.f);
    double sum = 0;
    for (int k = 0; k < count; ++k) {
      const double t = k - half, x = 2 * pi * 2000 * t / sr;
      const double sinc = std::abs(t) < 1.e-9 ? 1. : std::sin(x) / x;
      const double w = .5 - .5 * std::cos(2 * pi * (k + 1) / double(count + 1));
      taps[size_t(k)] = float(sinc * w);
      sum += sinc * w;
    }
    for (auto &t : taps)
      t = float(t / sum);
    size = size_t(look + 8);
    inputSize = size_t(count);
    for (auto &c : ch) {
      c = Channel{};
      c.input.assign(inputSize, 0);
      c.low.assign(size, 0);
      c.high.assign(size, 0);
      c.gainRing.assign(size, 1);
    }
    n = 0;
    reduction = 0;
    removed = 0;
  }
  int latency() const { return look + half; }
  void configure(bool on) { enabled = on; }
  float reductionDb() const { return reduction; }
  uint64_t count() const { return removed; }
  void process(float &l, float &r) {
    float *v[2] = {&l, &r};
    float deepest = 1;
    const int64_t m = n - half; // the sample the split is centred on
    for (int k = 0; k < 2; ++k) {
      auto &c = ch[size_t(k)];
      const size_t in = size_t(n % int64_t(inputSize));
      c.input[in] = *v[k];
      double lowSum = 0;
      size_t at = in;
      for (size_t t = 0; t < inputSize; ++t) {
        lowSum += double(taps[t]) * c.input[at];
        at = at == 0 ? inputSize - 1 : at - 1;
      }
      const float centre = c.input[size_t((((n - half) % int64_t(inputSize)) + int64_t(inputSize)) % int64_t(inputSize))];
      const float lowNow = float(lowSum), hf = centre - lowNow, p = hf * hf;
      c.low[index(m)] = lowNow;
      c.high[index(m)] = hf;
      c.gainRing[index(m)] = 1;
      c.fastHf += fastRate * (p - c.fastHf);
      const bool above = c.fastHf > 16 * c.slowHf + 1.e-9f && c.fastHf > 1.e-7f;
      if (c.start < 0) {
        if (enabled && above) {
          c.start = m;
          c.tooLong = false;
          c.peak = c.fastHf;
        } else
          c.slowHf += slowRate * (p - c.slowHf);
      } else {
        c.peak = std::max(c.peak, c.fastHf);
        if (m - c.start > maxBurst)
          c.tooLong = true; // speech, not a click: it passes
        // Over when the range has fallen 15 dB from the burst's peak, or back to its usual level.
        if (c.fastHf <= 4 * c.slowHf + 1.e-9f || c.fastHf < c.peak * .03f || m - c.start > 8 * maxBurst) {
          if (!c.tooLong) {
            // A click: a dip with a flat bottom and cosine edges over the burst and a short
            // shoulder before it, all of it still inside the delay line.
            const int64_t a = std::max(c.start - pre, m - int64_t(look) + 1), b = m;
            const double span = double(b - a + 1);
            for (int64_t i = a; i <= b; ++i) {
              const double t = double(i - a) / span;
              const double w = t < .12 ? .5 - .5 * std::cos(pi * t / .12) : t > .88 ? .5 - .5 * std::cos(pi * (1 - t) / .12) : 1.;
              c.gainRing[index(i)] = std::min(c.gainRing[index(i)], float(1 - .842 * w)); // -16 dB
            }
            ++removed;
            c.slowHf = std::max(c.slowHf, c.fastHf * .25f); // the decaying rest of this click is not a new one
          }
          c.start = -1;
        }
        if (c.tooLong)
          c.slowHf += slowRate * (p - c.slowHf);
      }
      const size_t o = index(m - look);
      const float g = c.gainRing[o];
      deepest = std::min(deepest, g);
      *v[k] = c.low[o] + c.high[o] * g;
    }
    ++n;
    reduction = -db(deepest);
  }
};
// Mains-hum notches at the fundamental and three harmonics.
class HumFilter {
  Biquad notch[2][4];
  double sr = 48000;
  float hz = 0;

public:
  void prepare(double rate) {
    sr = rate;
    for (auto &c : notch)
      for (auto &f : c)
        f.reset();
  }
  void configure(float fundamental) {
    hz = fundamental;
    if (hz <= 0)
      return;
    for (int c = 0; c < 2; ++c)
      for (int h = 0; h < 4; ++h)
        notch[c][h].set(Biquad::Notch, sr, hz * (h + 1), 0, 30);
  }
  void process(float &l, float &r) {
    if (hz <= 0)
      return;
    for (int h = 0; h < 4; ++h) {
      l = notch[0][h].tick(l);
      r = notch[1][h].tick(r);
    }
  }
};
// Transient shaper: the difference between a fast and a slow envelope drives a bounded gain.
class TransientShaper {
  float fast = 0, slow = 0, tail = 0, tailGain = 1;
  double fastAt = 0, fastRel = 0, slowAt = 0, slowRel = 0, tailRel = 0, tailSmooth = 0;

public:
  void prepare(double sr) {
    fast = slow = 0;
    fastAt = std::exp(-1 / (sr * .0005));
    fastRel = std::exp(-1 / (sr * .02));
    slowAt = std::exp(-1 / (sr * .02));
    slowRel = std::exp(-1 / (sr * .15));
    tailRel = std::exp(-1 / (sr * .6));
    tailSmooth = std::exp(-1 / (sr * .008));
    tail = 0;
    tailGain = 1;
  }
  // Tail reduction (recorded room / echo): while the fast envelope sits below a slowly released one
  // the phrase is over and what remains is its tail; the gain falls with the distance, up to
  // sustainDb at 10 dB. Held notes keep both envelopes together and pass untouched.
  float tickTail(float peak, float sustainDb) {
    tail = peak > tail ? float(slowAt * tail + (1 - slowAt) * peak) : float(tailRel * tail + (1 - tailRel) * peak);
    if (sustainDb > -.01f) {
      tailGain = 1;
      return 1;
    }
    const float below = db(std::max(tail, 1.e-7f)) - db(std::max(fast, 1.e-7f));
    const float wanted = gain(sustainDb * std::clamp((below - 2) / 8, 0.f, 1.f));
    tailGain = float(tailSmooth * tailGain + (1 - tailSmooth) * wanted);
    return tailGain;
  }
  float tick(float peak, float attackDb) {
    fast = float((peak > fast ? fastAt : fastRel) * fast + (1 - (peak > fast ? fastAt : fastRel)) * peak);
    slow = float((peak > slow ? slowAt : slowRel) * slow + (1 - (peak > slow ? slowAt : slowRel)) * peak);
    if (std::abs(attackDb) < .001f)
      return 1;
    const float difference = db(fast) - db(slow);
    return gain(attackDb * std::clamp(difference / 12, 0.f, 1.f));
  }
};
// Soft saturation with unity small-signal gain. Drive is bounded to a few dB so aliasing stays far
// below the programme without oversampling this stage.
inline float saturate(float x, float driveDb) {
  if (driveDb <= .001f)
    return x;
  const float g = gain(driveDb);
  return std::tanh(g * x) / g;
}
// Soft knee above a threshold; transparent below it.
inline float softClip(float x, float threshold) {
  const float a = std::abs(x);
  if (a <= threshold)
    return x;
  const float over = (a - threshold) / (1 - threshold);
  return (x < 0 ? -1.f : 1.f) * (threshold + (1 - threshold) * std::tanh(over));
}
// Saturation at twice the sample rate (DSP revision 13). A curve bends the signal and so adds
// harmonics; at the plain rate the ones above half the rate fold back as inharmonic tones. The
// signal is brought to twice the rate with a linear-phase half-band filter (47 taps, about 60 dB),
// shaped there and brought back with the same filter, so harmonics up to the plain sample rate are
// removed instead of folding back. The stage costs 23 samples of delay, which is reported; while
// no saturation is asked for the signal only passes the equal delay.
class Saturator {
public:
  static constexpr int taps = 47, latencySamples = 23;

private:
  static const std::array<float, taps> &kernel() {
    static const std::array<float, taps> k = [] {
      std::array<float, taps> h{};
      auto bessel = [](double x) {
        double sum = 1, term = 1;
        for (int n = 1; n < 30; ++n) {
          term *= (x / (2 * n)) * (x / (2 * n));
          sum += term;
        }
        return sum;
      };
      const double beta = 5.65;
      double total = 0;
      for (int n = 0; n < taps; ++n) {
        const double m = n - (taps - 1) / 2.;
        const double sinc = m == 0 ? .5 : std::sin(pi * m / 2) / (pi * m);
        const double r = 2 * m / (taps - 1);
        const double w = bessel(beta * std::sqrt(std::max(0., 1 - r * r))) / bessel(beta);
        h[size_t(n)] = float(sinc * w);
        total += sinc * w;
      }
      for (auto &v : h)
        v = float(v / total);
      return h;
    }();
    return k;
  }
  static constexpr int size = 64, mask = 63;
  std::array<float, size> up{}, down{};
  std::array<float, 32> dry{};
  int pos = 0, dryPos = 0;
  float mix = 0;

public:
  void reset() {
    up.fill(0);
    down.fill(0);
    dry.fill(0);
    pos = dryPos = 0;
    mix = 0;
  }
  float process(float x, float driveDb) {
    const auto &h = kernel();
    // The equal delay for the untouched path.
    const float delayed = dry[size_t((dryPos + 32 - latencySamples) & 31)];
    dry[size_t(dryPos)] = x;
    dryPos = (dryPos + 1) & 31;
    const float wanted = std::clamp(driveDb / .25f, 0.f, 1.f);
    mix += .002f * (wanted - mix);
    const bool active = mix > 1.e-4f || wanted > 0;
    float out = 0;
    for (int phase = 0; phase < 2; ++phase) {
      up[size_t(pos)] = phase == 0 ? 2 * x : 0.f; // zero-stuffed, gain restored
      float y = 0;
      if (active) {
        for (int n = 0; n < taps; ++n)
          y += h[size_t(n)] * up[size_t((pos - n) & mask)];
        y = saturate(y, driveDb);
      }
      down[size_t(pos)] = y;
      if (phase == 1 && active)
        for (int n = 0; n < taps; ++n)
          out += h[size_t(n)] * down[size_t((pos - n) & mask)];
      pos = (pos + 1) & mask;
    }
    return active ? delayed + mix * (out - delayed) : delayed;
  }
};
// Lookahead limiter with a monotonic peak queue and program-dependent release.
class PeakLimiter {
  std::array<Delay, 2> delay;
  struct Peak {
    uint64_t index = 0;
    float value = 0;
  };
  std::vector<Peak> queue;
  size_t head = 0, tail = 0;
  uint64_t index = 0;
  int look = 0;
  float env = 1, maxReduction = 0;
  double release = .999, slowRelease = .9999, reductionSum = 0;
  uint64_t reductionSamples = 0;
  // Gain shaping (DSP revision 13): the gain that plays is the mean of the last `look` values of
  // the envelope. A peak that enters the window therefore lowers the gain along a ramp that ends
  // just before the peak leaves the delay, instead of in one step. Every averaged value already
  // protects the sample that is leaving, so the ceiling still holds.
  std::vector<float> history;
  size_t historyPos = 0;
  double historySum = 0;

public:
  void prepare(double sr, int lookahead) {
    look = std::max(1, lookahead);
    for (auto &d : delay)
      d.prepare(look);
    queue.assign(size_t(look + 2), {});
    head = tail = 0;
    index = 0;
    env = 1;
    history.assign(size_t(look), 1.f);
    historyPos = 0;
    historySum = double(look);
    release = std::exp(-1 / (sr * .06));
    slowRelease = std::exp(-1 / (sr * .24));
    resetStatistics();
  }
  void resetStatistics() {
    maxReduction = 0;
    reductionSum = 0;
    reductionSamples = 0;
  }
  float peakReductionDb() const { return maxReduction; }
  float meanReductionDb() const {
    return reductionSamples ? float(reductionSum / double(reductionSamples)) : 0.f;
  }
  void process(float &l, float &r, float ceiling) {
    float p = std::max(std::abs(l), std::abs(r));
    const size_t cap = queue.size();
    while (head != tail && queue[head].index + uint64_t(look) < index)
      head = (head + 1) % cap;
    while (head != tail) {
      size_t back = (tail + cap - 1) % cap;
      if (queue[back].value > p)
        break;
      tail = back;
    }
    queue[tail] = {index++, p};
    tail = (tail + 1) % cap;
    float peak = queue[head].value;
    float needed = peak > ceiling ? ceiling / peak : 1.f;
    double rate = release + (slowRelease - release) * std::clamp(2.f * (1 - env), 0.f, 1.f);
    env = std::min(needed, float(rate * env + (1 - rate)));
    historySum += double(env) - double(history[historyPos]);
    history[historyPos] = env;
    if (++historyPos == history.size()) {
      historyPos = 0;
      historySum = 0; // exact again once per turn of the buffer
      for (float h : history)
        historySum += h;
    }
    const float shaped = std::min(1.f, float(historySum / double(history.size())));
    const float reductionDb = -db(shaped);
    maxReduction = std::max(maxReduction, reductionDb);
    reductionSum += reductionDb;
    ++reductionSamples;
    l = delay[0].tick(l) * shaped;
    r = delay[1].tick(r) * shaped;
  }
};
// Room (DSP revision 13): a feedback delay network. Eight delay lines of unrelated lengths feed
// each other through a mixing matrix that keeps the energy, so the echoes multiply into a dense
// tail without the fixed ringing pitches of parallel comb filters. Each line loses level and
// treble per pass according to the decay time; two lines are read at a slowly moving position so
// that no resonance stands still. Six early reflections give the size of the room; the input is
// delayed first (pre-delay) so the source stays in front of its room.
class Reverb {
  static constexpr int lines = 8, taps = 6;
  struct Line {
    std::vector<float> data;
    size_t pos = 0;
    float damp = 0, gain = .7f;
  };
  std::array<Line, lines> line;
  struct Allpass {
    std::vector<float> data;
    size_t pos = 0;
    float tick(float x) {
      const float d = data[pos], y = d - .6f * x;
      data[pos] = x + .6f * d;
      pos = (pos + 1) % data.size();
      return y;
    }
  };
  std::array<std::array<Allpass, 2>, 2> diffuser;
  std::array<std::vector<float>, 2> early;
  std::array<std::array<int, taps>, 2> tapAt{};
  size_t earlyPos = 0, prePos = 0;
  std::array<std::vector<float>, 2> pre;
  int preSamples = 1;
  Biquad hp[2], lp[2];
  double sr = 48000, phase = 0, phaseStep = 0;
  float damping = .3f, decayNow = -1, preNow = -1, highNow = -1;

public:
  void prepare(double rate) {
    sr = rate;
    static const int length[lines] = {1447, 1741, 2063, 2371, 2713, 3089, 3463, 3847};
    for (int k = 0; k < lines; ++k) {
      line[size_t(k)].data.assign(size_t(length[k] * sr / 48000) + 16, 0);
      line[size_t(k)].pos = 0;
      line[size_t(k)].damp = 0;
    }
    static const int ap[2][2] = {{211, 149}, {229, 163}};
    static const int tapMs[2][taps] = {{7, 13, 19, 27, 34, 43}, {9, 15, 22, 29, 37, 46}};
    for (int c = 0; c < 2; ++c) {
      for (int k = 0; k < 2; ++k) {
        diffuser[size_t(c)][size_t(k)].data.assign(size_t(ap[c][k] * sr / 48000), 0);
        diffuser[size_t(c)][size_t(k)].pos = 0;
      }
      early[size_t(c)].assign(size_t(sr * .05) + 4, 0);
      for (int k = 0; k < taps; ++k)
        tapAt[size_t(c)][size_t(k)] = int(tapMs[c][k] * sr / 1000);
      pre[size_t(c)].assign(size_t(sr * .125) + 4, 0);
      hp[c].reset();
      lp[c].reset();
      hp[c].set(Biquad::Highpass, sr, 180);
    }
    earlyPos = prePos = 0;
    phase = 0;
    phaseStep = 2 * pi * .43 / sr;
    decayNow = preNow = highNow = -1;
    configure(.5f);
  }
  // decay 0..1 is a decay time of 0.5 to 2.6 s (level down by 60 dB); the treble falls about twice
  // as fast. The pre-delay is in ms (0..120) and the return is cut above `highHz`.
  void configure(float decay, float preMs = 12, float highHz = 9000) {
    if (decay == decayNow && preMs == preNow && highHz == highNow)
      return;
    decayNow = decay;
    preNow = preMs;
    highNow = highHz;
    const double seconds = .5 + 2.1 * std::clamp(decay, 0.f, 1.f);
    for (auto &q : line)
      q.gain = float(std::pow(10., -3. * double(q.data.size() - 16) / (seconds * sr)));
    damping = .25f + .2f * std::clamp(decay, 0.f, 1.f);
    preSamples = std::clamp(int(preMs * sr / 1000), 1, int(pre[0].size()) - 2);
    for (auto &f : lp)
      f.set(Biquad::Lowpass, sr, std::clamp(double(highHz), 2000., sr * .45));
  }
  // Empties the room (after it has stood still, so that no old tail plays).
  void clear() {
    for (auto &q : line) {
      std::fill(q.data.begin(), q.data.end(), 0.f);
      q.damp = 0;
    }
    for (auto &pair : diffuser)
      for (auto &a : pair)
        std::fill(a.data.begin(), a.data.end(), 0.f);
    for (int c = 0; c < 2; ++c) {
      std::fill(early[size_t(c)].begin(), early[size_t(c)].end(), 0.f);
      std::fill(pre[size_t(c)].begin(), pre[size_t(c)].end(), 0.f);
      hp[c].reset();
      lp[c].reset();
    }
  }
  void process(float inL, float inR, float &outL, float &outR) {
    const float in[2] = {inL, inR};
    float fed[2], first[2] = {0, 0};
    const size_t preSize = pre[0].size(), earlySize = early[0].size();
    for (int c = 0; c < 2; ++c) {
      pre[size_t(c)][prePos] = in[c];
      float x = pre[size_t(c)][(prePos + preSize - size_t(preSamples)) % preSize];
      x = float(lp[c].tick(hp[c].tick(x))) * .1f;
      early[size_t(c)][earlyPos] = x;
      static const float tapGain[taps] = {.85f, -.7f, .6f, -.5f, .4f, .32f};
      for (int k = 0; k < taps; ++k)
        first[c] += tapGain[k] * early[size_t(c)][(earlyPos + earlySize - size_t(tapAt[size_t(c)][size_t(k)])) % earlySize];
      for (auto &a : diffuser[size_t(c)])
        x = a.tick(x);
      fed[c] = x;
    }
    prePos = (prePos + 1) % preSize;
    earlyPos = (earlyPos + 1) % earlySize;
    // Read the lines (two of them at a slowly moving position), take the treble and level loss.
    float v[lines];
    phase += phaseStep;
    if (phase > 2 * pi)
      phase -= 2 * pi;
    const float wobble[2] = {float(6 + 5 * std::sin(phase)), float(6 + 5 * std::sin(phase * 1.31 + 1.7))};
    for (int k = 0; k < lines; ++k) {
      auto &q = line[size_t(k)];
      const size_t n = q.data.size();
      float y;
      if (k == 2 || k == 5) {
        const float back = float(n - 16) + wobble[k == 2 ? 0 : 1] - 6;
        const int whole = int(back);
        const float frac = back - float(whole);
        const float a = q.data[(q.pos + n - size_t(whole)) % n], b = q.data[(q.pos + n - size_t(whole) - 1) % n];
        y = a + frac * (b - a);
      } else
        y = q.data[(q.pos + n - (n - 16)) % n];
      q.damp = damping * q.damp + (1 - damping) * y;
      v[k] = q.damp * q.gain;
    }
    // Mixing matrix (Hadamard, scaled to keep the energy).
    for (int step = 1; step < lines; step *= 2)
      for (int k = 0; k < lines; k += 2 * step)
        for (int m = k; m < k + step; ++m) {
          const float a = v[m], b = v[m + step];
          v[m] = a + b;
          v[m + step] = a - b;
        }
    const float norm = .35355339f; // 1 / sqrt(8)
    for (int k = 0; k < lines; ++k) {
      auto &q = line[size_t(k)];
      q.data[q.pos] = v[k] * norm + .5f * fed[k & 1] * (k & 2 ? -1.f : 1.f);
      q.pos = (q.pos + 1) % q.data.size();
    }
    const float tailL = line[0].damp - line[2].damp + line[4].damp - line[6].damp;
    const float tailR = line[1].damp - line[3].damp + line[5].damp - line[7].damp;
    // Level: about 12 dB under a steady source at full amount, as the earlier room was, so the
    // amounts decided by the rules keep their meaning.
    outL = 1.1f * first[0] + 1.3f * tailL;
    outR = 1.1f * first[1] + 1.3f * tailR;
  }
};
// Tempo delay with a damped feedback path.
class TempoDelay {
  std::vector<float> buffer[2];
  size_t pos = 0, length = 1;
  Biquad tone[2];
  double sr = 48000;

public:
  void prepare(double rate) {
    sr = rate;
    length = size_t(sr * 1.2) + 1;
    for (auto &b : buffer)
      b.assign(length, 0);
    pos = 0;
    for (auto &t : tone) {
      t.reset();
      t.set(Biquad::Lowpass, sr, 4000);
    }
  }
  void process(float inL, float inR, float timeMs, float feedback, float &wetL, float &wetR) {
    const size_t samples = size_t(std::clamp(timeMs, 1.f, 1150.f) * .001 * sr);
    const size_t read = (pos + length - samples) % length;
    wetL = buffer[0][read];
    wetR = buffer[1][read];
    buffer[0][pos] = inL + tone[0].tick(wetL) * feedback;
    buffer[1][pos] = inR + tone[1].tick(wetR) * feedback;
    pos = (pos + 1) % length;
  }
};
// Three-band compression with Linkwitz-Riley splits, adaptive crossovers and a separate ratio
// for the low band (dynamic low-end stabilisation).
class Multiband {
  Biquad split[2][12];
  Compressor comps[3];
  double sr = 48000;
  float lowHz = 120, highHz = 4000;
  void filters() {
    for (int c = 0; c < 2; c++)
      for (int j = 0; j < 12; j++) {
        split[c][j].set(j % 4 < 2 ? Biquad::Lowpass : Biquad::Highpass, sr, j < 4 ? lowHz : highHz);
      }
  }

public:
  void prepare(double rate) {
    sr = rate;
    for (auto &c : comps)
      c.prepare(sr);
    for (int c = 0; c < 2; c++)
      for (int j = 0; j < 12; j++)
        split[c][j].reset();
    filters();
  }
  void setCrossovers(float low, float high) {
    low = std::clamp(low, 60.f, 400.f);
    high = std::clamp(high, 1500.f, 8000.f);
    if (low == lowHz && high == highHz)
      return;
    lowHz = low;
    highHz = high;
    filters();
  }
  void times(float attack, float release) {
    for (auto &c : comps)
      c.times(attack, release);
  }
  float bandReductionDb(int band) const { return comps[std::clamp(band, 0, 2)].gr(); }
  // amount[b] multiplies the band's (ratio - 1): 1 = as decided, 0 = that band uncompressed.
  void process(float &l, float &r, float threshold, float ratio, float lowRatio,
               const std::array<float, 3> &amount) {
    float v[2][3];
    float in[2] = {l, r};
    for (int c = 0; c < 2; c++) {
      auto *f = split[c];
      float low = f[1].tick(f[0].tick(in[c]));
      v[c][0] = f[9].tick(f[8].tick(low)) + f[11].tick(f[10].tick(low));
      float h = f[3].tick(f[2].tick(in[c]));
      v[c][1] = f[5].tick(f[4].tick(h));
      v[c][2] = f[7].tick(f[6].tick(h));
    }
    for (int b = 0; b < 3; b++) {
      const float base = b == 0 ? std::max(ratio, lowRatio) : ratio;
      const float bandRatio = 1 + (base - 1) * std::clamp(amount[size_t(b)], 0.f, 2.f);
      float g = comps[b].tick(std::max(std::abs(v[0][b]), std::abs(v[1][b])), threshold - 3, bandRatio);
      v[0][b] *= g;
      v[1][b] *= g;
    }
    l = v[0][0] + v[0][1] + v[0][2];
    r = v[1][0] + v[1][1] + v[1][2];
  }
};
// Fixed processing chain (rules 6 order):
//   repair (de-click/de-clip) -> hum notches -> DC filter -> gain -> high-pass / low-pass /
//   shelves / body, mid, presence bells / air -> adaptive cuts and the calm band -> expander ->
//   level rider -> transient shaper -> compression (broadband, or three bands with per-band
//   amounts on the master / when justified) -> master glue -> saturation -> de-esser ->
//   reverb + tempo delay with ducking -> mid/side width, low mono, high-band width -> pan ->
//   output trim (tracks) -> soft clip (master, optional) / safety clip (tracks).
// Repair stages precede everything so later gain and dynamics do not magnify damage; dynamics
// precede saturation so drive stays bounded; imaging follows so width decisions see the final
// tonal balance. The master's output trim, limiter and loudness-matched comparison gain are
// applied by the processor after this chain.
class Engine {
  double sr = 48000;
  bool master = false;
  uint32_t control = 0;
  Settings target{}, current{};
  Repair repair;
  MouthDeclick mouth;
  HumFilter hum;
  Biquad eq[2][8], dc[2], sib[2][2], bassSide, highSide, sideShelf;
  Compressor compressor, glue, deesser;
  // External sidechain key (tracks): the peak of the sidechain input for this sample and whether
  // the bus carries a signal. Set by the processor before process().
  float keyPeak = 0;
  bool keyPresent = false;
  Expander expander;
  TransientShaper shaper;
  DynamicBell adaptive[4];
  LevelRider rider;
  Reverb reverb;
  TempoDelay delay;
  Multiband multiband;
  float duckEnv = 0;
  double duckAttack = 0, duckRelease = 0;
  float sibEnv = 0, fullEnv = 0, sibReduction = 0, essSet = 0;
  bool essRunning = false;
  Biquad essBell[2];
  double sibUp = 0, sibDown = 0, redUp = 0, redDown = 0;
  Saturator warm[2];
  bool clipInChain = true;
  bool roomRunning = false;
  float sectionWanted = 0, sectionNow = 0;
  // DSP revision 17: cuts taken over from Auto Master, breaths, cymbal-aware attack, bass notes.
  std::array<float, liveBands> liveAll{}, masterCut{};
  Biquad breathHigh, breathSib[2], hatHigh, hatBody, noteBell[2][2];
  float brFast = 0, brPhrase = 0, brNoise = 0, brSib = 0, brGain = 1, brHeld = 0, hatEnv = 0, bodyEnv = 0;
  double brUp = 0, brDown = 0, brPhraseFall = 0, brLower = 0, brRestore = 0, hitUp = 0, hitDown = 0;
  double sectionRate = 0;
  // Live interplay (DSP revision 11): what the other tracks do, handed in per block.
  Biquad voiceBand[2], kickBand[2];
  float liveVoice = 0, liveKick = 0, liveMusicPower = 0;
  bool livePresent = false;
  float voiceAmount = 0, kickAmount = 0, ownPower = 0, rideDb = 0, rideAverage = 0, rideSeconds = 0;
  double voiceUp = 0, voiceDown = 0, kickUp = 0, kickDown = 0, powerRate = 0, rideRate = 0, averageRate = 0;
  // Unmasking (DSP revision 12): own band levels, the levels of the tracks of higher priority and
  // one bell per band that dips while this track covers them.
  Biquad bank[liveBands], unmaskBell[2][liveBands];
  std::array<float, liveBands> bankPower{}, liveAbove{}, unmaskNow{};
  bool unmaskActive = false;
  double bankRate = 0, unmaskUp = 0, unmaskDown = 0;
  float smooth = 0, grValue = 0, expansionValue = 0, stageRamp = 0;
  float eqMix = 1, compMix = 1, spaceMix = 1, widthMix = 1, lowMonoMix = 0, humMix = 0, bandMix = 0, dcMix = 0;
  void coefficients() {
    for (size_t i = 0; i < 4; ++i)
      adaptive[i].configure(current.dynamicHz[i], current.dynamicQ[i], current.dynamicDepth[i],
                            current.dynamicThreshold[i]);
    for (int c = 0; c < 2; c++) {
      eq[c][0].set(Biquad::Highpass, sr, current.hpf);
      eq[c][1].set(Biquad::LowShelf, sr, current.lowHz, current.lowDb);
      eq[c][2].set(Biquad::Bell, sr, current.midHz, current.midDb, 1);
      eq[c][3].set(Biquad::HighShelf, sr, current.highHz, current.highDb);
      eq[c][4].set(Biquad::Lowpass, sr, std::min(current.lpf, float(sr * .45)));
      eq[c][5].set(Biquad::Bell, sr, current.bodyHz, current.bodyDb, 1);
      eq[c][6].set(Biquad::Bell, sr, current.presenceHz, current.presenceDb, 1);
      eq[c][7].set(Biquad::HighShelf, sr, current.airHz, current.airDb);
    }
    sideShelf.set(Biquad::HighShelf, sr, 6000, current.sideHighDb);
    for (int c = 0; c < 2; c++)
      for (int k = 0; k < 2; ++k) // bass notes that ring louder than the rest (0 dB = untouched)
        noteBell[c][k].set(Biquad::Bell, sr, current.noteHz[size_t(k)], current.noteDb[size_t(k)], 4);
    for (int c = 0; c < 2; c++) { // the de-esser's range follows where this source's sibilants sit
      sib[c][0].set(Biquad::Highpass, sr, current.deessHz * .714);
      sib[c][1].set(Biquad::Lowpass, sr, std::min(double(current.deessHz) * 1.286, sr * .45));
    }
    multiband.setCrossovers(current.crossLow, current.crossHigh);
    reverb.configure(current.spaceDecay, current.spacePreMs, current.spaceHighHz);
  }
  void timing() {
    compressor.times(current.attack, current.release);
    multiband.times(current.attack, current.release);
    glue.times(30, 300);
    deesser.times(.5f, 60);
  }
  void stages(const Settings &s) {
    hum.configure(s.humHz);
    repair.configure(s.declick, s.clipLevel);
    mouth.configure(s.declick);
  }

public:
  void prepare(double rate, bool isMaster) {
    sr = rate;
    master = isMaster;
    control = 0;
    current = target = Settings{};
    smooth = float(1 - std::exp(-64 / (sr * .05)));
    stageRamp = float(1 - std::exp(-1 / (sr * .02)));
    repair.prepare(sr);
    mouth.prepare(sr);
    hum.prepare(sr);
    for (auto &chan : eq)
      for (auto &f : chan)
        f.reset();
    for (auto &f : dc) {
      f.reset();
      f.set(Biquad::Highpass, sr, 5);
    }
    for (int c = 0; c < 2; c++) {
      sib[c][0].reset();
      sib[c][1].reset();
    }
    bassSide.reset();
    bassSide.set(Biquad::Highpass, sr, 120);
    highSide.reset();
    highSide.set(Biquad::Highpass, sr, 2000);
    sideShelf.reset();
    for (auto &band : adaptive)
      band.prepare(sr);
    rider.prepare(sr);
    compressor.prepare(sr);
    glue.prepare(sr);
    expander.prepare(sr);
    shaper.prepare(sr);
    deesser.prepare(sr);
    reverb.prepare(sr);
    delay.prepare(sr);
    multiband.prepare(sr);
    duckEnv = 0;
    sibEnv = fullEnv = sibReduction = essSet = 0;
    sectionWanted = sectionNow = 0;
    liveAll.fill(0);
    masterCut.fill(0);
    breathHigh.reset();
    breathHigh.set(Biquad::Highpass, sr, 1500);
    for (auto &f : breathSib)
      f.reset();
    breathSib[0].set(Biquad::Highpass, sr, 5000);
    breathSib[1].set(Biquad::Lowpass, sr, std::min(9500., sr * .45));
    hatHigh.reset();
    hatHigh.set(Biquad::Highpass, sr, 6000);
    hatBody.reset();
    hatBody.set(Biquad::Lowpass, sr, 3000);
    for (auto &pair : noteBell)
      for (auto &f : pair)
        f.reset();
    brFast = brPhrase = brNoise = brSib = brHeld = hatEnv = bodyEnv = 0;
    brGain = 1;
    brUp = 1 - std::exp(-1 / (sr * .005));
    brDown = std::exp(-1 / (sr * .04));
    brPhraseFall = std::exp(-1 / (sr * 3.));
    brLower = 1 - std::exp(-1 / (sr * .03));
    brRestore = 1 - std::exp(-1 / (sr * .06));
    hitUp = 1 - std::exp(-1 / (sr * .0003));
    hitDown = std::exp(-1 / (sr * .015));
    sectionRate = 1 - std::exp(-1 / (sr * 1.5));
    essRunning = false;
    for (auto &f : essBell) {
      f.reset();
      f.set(Biquad::Bell, sr, 7000, 0, 1.0);
    }
    sibUp = 1 - std::exp(-1 / (sr * .0005));
    sibDown = std::exp(-1 / (sr * .025));
    redUp = 1 - std::exp(-1 / (sr * .001));
    redDown = 1 - std::exp(-1 / (sr * .04));
    for (int c = 0; c < 2; ++c)
      warm[c].reset();
    duckAttack = std::exp(-1 / (sr * .005));
    duckRelease = std::exp(-1 / (sr * .15));
    for (int c = 0; c < 2; ++c) {
      voiceBand[c].reset();
      voiceBand[c].set(Biquad::Bandpass, sr, 2500, 0, .7);
      kickBand[c].reset();
      kickBand[c].set(Biquad::Lowpass, sr, 150);
    }
    for (int b = 0; b < liveBands; ++b) {
      bank[b].reset();
      bank[b].set(Biquad::Bandpass, sr, liveBandHz(b), 0, 1.6);
      for (int c = 0; c < 2; ++c) {
        unmaskBell[c][b].reset();
        unmaskBell[c][b].set(Biquad::Bell, sr, liveBandHz(b), 0, 1.4);
      }
    }
    bankPower.fill(0);
    liveAbove.fill(0);
    unmaskNow.fill(0);
    unmaskActive = false;
    bankRate = 1 - std::exp(-1 / (sr * .05));
    unmaskUp = 1 - std::exp(-64 / (sr * .04));
    unmaskDown = 1 - std::exp(-64 / (sr * .2));
    liveVoice = liveKick = liveMusicPower = 0;
    livePresent = false;
    voiceAmount = kickAmount = ownPower = rideDb = rideAverage = rideSeconds = 0;
    voiceUp = 1 - std::exp(-1 / (sr * .03));
    voiceDown = 1 - std::exp(-1 / (sr * .25));
    kickUp = 1 - std::exp(-1 / (sr * .003));
    kickDown = 1 - std::exp(-1 / (sr * .09));
    powerRate = 1 - std::exp(-1 / (sr * 3.));
    rideRate = 1 - std::exp(-1 / (sr * 1.5));
    averageRate = 1 - std::exp(-1 / (sr * 40.));
    lowMonoMix = humMix = bandMix = dcMix = 0;
    coefficients();
    timing();
    stages(current);
  }
  // Samples of delay introduced by the repair lookahead.
  int latency() const { return repair.latency() + mouth.latency() + Saturator::latencySamples; }
  // The master's soft clipper can run outside the chain, in the limiter's oversampled stage, where
  // its harmonics do not fold back (DSP revision 13). The caller then applies softClip itself.
  void clipOutside(bool outside) { clipInChain = !outside; }
  bool wantsClip() const { return master && target.softClip; }
  // New target snapshot; continuous values glide over ~50 ms, stages crossfade over 20 ms.
  // External sidechain key for this sample (tracks): peak and whether the bus carries a signal.
  void key(float peak, bool present) {
    keyPeak = peak;
    keyPresent = present;
  }
  void set(const Settings &s) {
    target = s;
    stages(s);
  }
  // Jump directly to a snapshot (preparation and offline rendering).
  void settle(const Settings &s) {
    set(s);
    current = target;
    eqMix = s.eqOn ? 1.f : 0.f;
    compMix = s.compOn ? 1.f : 0.f;
    spaceMix = s.spaceOn ? 1.f : 0.f;
    widthMix = s.widthOn ? 1.f : 0.f;
    lowMonoMix = s.lowMono ? 1.f : 0.f;
    humMix = s.humHz > 0 ? 1.f : 0.f;
    bandMix = (master || s.multibandOn) ? 1.f : 0.f;
    dcMix = s.dcFilter ? 1.f : 0.f;
    coefficients();
    timing();
  }
  void process(float &l, float &r) {
    if (control++ % 64 == 0) {
      auto move = [this](float &v, float t) { v += smooth * (t - v); };
      move(current.gainDb, target.gainDb);
      move(current.hpf, target.hpf);
      move(current.lpf, target.lpf);
      move(current.lowDb, target.lowDb);
      move(current.midDb, target.midDb);
      move(current.midHz, target.midHz);
      move(current.highDb, target.highDb);
      move(current.width, target.width);
      move(current.highWidth, target.highWidth);
      move(current.sideHighDb, target.sideHighDb);
      move(current.pan, target.pan);
      move(current.threshold, target.threshold);
      move(current.ratio, target.ratio);
      move(current.lowBandRatio, target.lowBandRatio);
      move(current.glueRatio, target.glueRatio);
      move(current.attack, target.attack);
      move(current.release, target.release);
      move(current.rider, target.rider);
      move(current.expandDb, target.expandDb);
      move(current.expandThreshold, target.expandThreshold);
      move(current.transientAttack, target.transientAttack);
      move(current.sustainDb, target.sustainDb);
      move(current.voiceDuckDb, target.voiceDuckDb);
      move(current.kickDuckDb, target.kickDuckDb);
      move(current.leadRideDb, target.leadRideDb);
      move(current.unmaskDb, target.unmaskDb);
      current.liveKind = target.liveKind;
      current.livePriority = target.livePriority;
      if (!master) {
        // Unmasking: a band dips while a track of higher priority is active in it and this track
        // stands within 9 dB of it or above (full depth from 3 dB above). Where the voice dip or
        // the kick dip already acts, only the remainder is added.
        bool any = false;
        for (int b = 0; b < liveBands; ++b) {
          float want = 0;
          const float own = bankPower[size_t(b)], other = liveAbove[size_t(b)];
          if (livePresent && current.unmaskDb > .01f && own > 1.e-7f && other > 1.e-7f) {
            want = std::min(current.unmaskDb, limits::maxUnmaskDb) * std::clamp((10 * std::log10(own / other) + 9) / 12, 0.f, 1.f);
            const double hz = liveBandHz(b);
            if (hz > 1400 && hz < 4600)
              want = std::max(0.f, want - current.voiceDuckDb * voiceAmount);
            else if (hz < 150)
              want = std::max(0.f, want - current.kickDuckDb * kickAmount);
          }
          // A cut Auto Master asks for is taken by the tracks that cause it: in full by a track
          // that carries half of the band or more, in part by a smaller contributor.
          if (masterCut[size_t(b)] > .01f && own > 1.e-7f)
            want = std::min(6.f, want + masterCut[size_t(b)] * std::min(1.f, 2 * own / (own + liveAll[size_t(b)] + 1.e-12f)));
          float &now = unmaskNow[size_t(b)];
          now += float(want > now ? unmaskUp : unmaskDown) * (want - now);
          if (now > .02f) {
            any = true;
            for (int c = 0; c < 2; ++c)
              unmaskBell[c][b].set(Biquad::Bell, sr, liveBandHz(b), -now * eqMix, 1.4);
          } else if (unmaskActive) {
            for (int c = 0; c < 2; ++c) {
              unmaskBell[c][b].set(Biquad::Bell, sr, liveBandHz(b), 0, 1.4);
              unmaskBell[c][b].reset();
            }
          }
        }
        unmaskActive = any;
      }
      move(current.saturationDb, target.saturationDb);
      move(current.spaceDecay, target.spaceDecay);
      current.spacePreMs = target.spacePreMs; // a new pre-delay is a plan change, not a glide
      move(current.spaceHighHz, target.spaceHighHz);
      move(current.delayFeedback, target.delayFeedback);
      move(current.delayMix, target.delayMix);
      move(current.duckDb, target.duckDb);
      move(current.crossLow, target.crossLow);
      move(current.crossHigh, target.crossHigh);
      move(current.presenceDb, target.presenceDb);
      move(current.bodyDb, target.bodyDb);
      move(current.bodyHz, target.bodyHz);
      move(current.airDb, target.airDb);
      move(current.lowHz, target.lowHz);
      move(current.presenceHz, target.presenceHz);
      move(current.highHz, target.highHz);
      move(current.airHz, target.airHz);
      move(current.scAmount, target.scAmount);
      move(current.scDepth, target.scDepth);
      current.sidechain = target.sidechain; // a switch: no smoothing
      move(current.outputDb, target.outputDb);
      for (size_t i = 0; i < 3; ++i)
        move(current.bandRatio[i], target.bandRatio[i]);
      current.delayMs = target.delayMs; // a delay time change is a plan change, not a glide
      for (size_t i = 0; i < 4; ++i) {
        move(current.dynamicHz[i], target.dynamicHz[i]);
        move(current.dynamicQ[i], target.dynamicQ[i]);
        move(current.dynamicDepth[i], target.dynamicDepth[i]);
        move(current.dynamicThreshold[i], target.dynamicThreshold[i]);
      }
      move(current.deess, target.deess);
      move(current.deessHz, target.deessHz);
      move(current.sectionDb, target.sectionDb);
      move(current.sectionWidth, target.sectionWidth);
      move(current.sectionSpace, target.sectionSpace);
      move(current.breathDb, target.breathDb);
      current.hitAware = target.hitAware;
      for (size_t k = 0; k < 2; ++k) {
        current.noteHz[k] = target.noteHz[k];
        move(current.noteDb[k], target.noteDb[k]);
      }
      move(current.space, target.space);
      coefficients();
      timing();
    }
    eqMix += stageRamp * ((target.eqOn ? 1.f : 0.f) - eqMix);
    compMix += stageRamp * ((target.compOn ? 1.f : 0.f) - compMix);
    spaceMix += stageRamp * ((target.spaceOn ? 1.f : 0.f) - spaceMix);
    widthMix += stageRamp * ((target.widthOn ? 1.f : 0.f) - widthMix);
    lowMonoMix += stageRamp * ((target.lowMono ? 1.f : 0.f) - lowMonoMix);
    humMix += stageRamp * ((target.humHz > 0 ? 1.f : 0.f) - humMix);
    bandMix += stageRamp * (((master || target.multibandOn) ? 1.f : 0.f) - bandMix);
    dcMix += stageRamp * ((target.dcFilter ? 1.f : 0.f) - dcMix);
    float v[2] = {finite(l), finite(r)};
    repair.process(v[0], v[1]);
    mouth.process(v[0], v[1]);
    {
      float hl = v[0], hr = v[1];
      hum.process(hl, hr);
      v[0] += humMix * (hl - v[0]);
      v[1] += humMix * (hr - v[1]);
    }
    for (int c = 0; c < 2; ++c) {
      const float filtered = dc[c].tick(v[c]);
      v[c] += dcMix * (filtered - v[c]);
    }
    if (!master && current.breathDb > .01f) {
      // Breaths (DSP revision 17). A breath is quiet against the phrase before it (14 to 45 dB
      // under), noise-like (most of it above 1.5 kHz) without being a sibilant (not carried by
      // 5 to 9.5 kHz), and lasts: only after 80 ms of all three is it lowered, by up to the set
      // depth, and restored within 60 ms when the voice returns.
      const float m = .5f * (v[0] + v[1]), pk = std::max(std::abs(v[0]), std::abs(v[1]));
      const float hi = std::abs(float(breathHigh.tick(m))), sb = std::abs(float(breathSib[1].tick(breathSib[0].tick(m))));
      auto follow = [this](float &env, float x) { env = x > env ? env + float(brUp) * (x - env) : env * float(brDown); };
      follow(brFast, pk);
      follow(brNoise, hi);
      follow(brSib, sb);
      brPhrase = std::max(brFast, brPhrase * float(brPhraseFall));
      const float below = db(std::max(brPhrase, 1.e-7f)) - db(std::max(brFast, 1.e-7f));
      const bool breath = below > 14 && below < 45 && brNoise > .4f * brFast && brSib < .5f * brFast;
      brHeld = breath ? brHeld + 1 : 0;
      const float wanted = brHeld > float(sr * .08) ? gain(-std::min(current.breathDb, limits::maxBreathDb) * compMix * std::clamp((below - 14) / 6, 0.f, 1.f)) : 1.f;
      brGain += float(wanted < brGain ? brLower : brRestore) * (wanted - brGain);
      v[0] *= brGain;
      v[1] *= brGain;
    }
    const float g = gain(current.gainDb);
    v[0] *= g;
    v[1] *= g;
    for (int c = 0; c < 2; c++) {
      float e = v[c];
      for (auto &f : eq[c])
        e = f.tick(e);
      for (auto &f : noteBell[c])
        e = float(f.tick(e));
      v[c] += eqMix * (e - v[c]);
    }
    float dl = v[0], dr = v[1];
    for (auto &band : adaptive)
      band.process(dl, dr);
    v[0] += eqMix * (dl - v[0]);
    v[1] += eqMix * (dr - v[1]);
    if (!master) {
      // Make room for a lead voice: a dip near 2.5 kHz that follows the voice's own envelope.
      const float voiceWanted = livePresent && current.voiceDuckDb > .01f ? std::clamp((db(liveVoice) + 50) / 20, 0.f, 1.f) : 0.f;
      voiceAmount += float(voiceWanted > voiceAmount ? voiceUp : voiceDown) * (voiceWanted - voiceAmount);
      const float voiceBp[2] = {float(voiceBand[0].tick(v[0])), float(voiceBand[1].tick(v[1]))};
      // Step aside for the kick: the low end dips for the length of the hit.
      const float kickWanted = livePresent && current.kickDuckDb > .01f ? std::clamp((db(liveKick) + 38) / 14, 0.f, 1.f) : 0.f;
      kickAmount += float(kickWanted > kickAmount ? kickUp : kickDown) * (kickWanted - kickAmount);
      const float kickLp[2] = {float(kickBand[0].tick(v[0])), float(kickBand[1].tick(v[1]))};
      const float vk = eqMix * (1 - gain(-current.voiceDuckDb * voiceAmount)), kk = eqMix * (1 - gain(-current.kickDuckDb * kickAmount));
      for (int c = 0; c < 2; ++c)
        v[c] -= vk * voiceBp[c] + kk * kickLp[c];
      // Own band levels (published to the other tracks) and the unmasking dips.
      const float mono = .5f * (v[0] + v[1]);
      for (int b = 0; b < liveBands; ++b) {
        const float y = float(bank[b].tick(mono));
        bankPower[size_t(b)] += float(bankRate) * (y * y - bankPower[size_t(b)]);
      }
      if (unmaskActive)
        for (int b = 0; b < liveBands; ++b)
          if (unmaskNow[size_t(b)] > .02f)
            for (int c = 0; c < 2; ++c)
              v[c] = float(unmaskBell[c][b].tick(v[c]));
    }
    const float linked = std::max(std::abs(v[0]), std::abs(v[1]));
    const float xg = expander.tick(linked, current.expandThreshold, current.expandDb * compMix);
    expansionValue = expander.gr();
    v[0] *= xg;
    v[1] *= xg;
    rider.process(v[0], v[1], current.rider * compMix);
    const float shaperPeak = std::max(std::abs(v[0]), std::abs(v[1]));
    // Attack emphasis for drum hits only (DSP revision 17): while the hit is carried by what lies
    // above 6 kHz it is a cymbal or a hi-hat, and the emphasis is withheld.
    float hitWeight = 1;
    if (current.hitAware > .5f) {
      const float m = .5f * (v[0] + v[1]);
      const float hi = std::abs(float(hatHigh.tick(m))), body = std::abs(float(hatBody.tick(m)));
      hatEnv = hi > hatEnv ? hatEnv + float(hitUp) * (hi - hatEnv) : hatEnv * float(hitDown);
      bodyEnv = body > bodyEnv ? bodyEnv + float(hitUp) * (body - bodyEnv) : bodyEnv * float(hitDown);
      hitWeight = 1 - std::clamp((hatEnv / (hatEnv + bodyEnv + 1.e-9f) - .45f) / .25f, 0.f, 1.f);
    }
    const float tg = shaper.tick(shaperPeak, current.transientAttack * compMix * hitWeight) * shaper.tickTail(shaperPeak, current.sustainDb * compMix);
    v[0] *= tg;
    v[1] *= tg;
    const float internalPeak = std::max(std::abs(v[0]), std::abs(v[1]));
    const float keyAmount = (current.sidechain > .5f && keyPresent) ? std::clamp(current.scAmount, 0.f, 1.f) : 0.f;
    const float detector = internalPeak + keyAmount * (keyPeak - internalPeak);
    float cg = compressor.tick(detector, current.threshold, current.ratio,
                               keyAmount > 0 ? std::max(0.f, current.scDepth) : 1.e9f);
    grValue = compressor.gr();
    if (bandMix > 1.e-4f) {
      float ml = v[0], mr = v[1];
      multiband.process(ml, mr, current.threshold, 1.f + compMix * (current.ratio - 1.f),
                        1.f + compMix * (current.lowBandRatio - 1.f), current.bandRatio);
      const float compression = 1 + compMix * (cg - 1);
      const float bl = v[0] * compression, br = v[1] * compression;
      v[0] = bl + bandMix * (ml - bl);
      v[1] = br + bandMix * (mr - br);
    } else {
      const float compression = 1 + compMix * (cg - 1);
      v[0] *= compression;
      v[1] *= compression;
    }
    if (master && current.glueRatio > 1.001f) {
      const float gg = glue.tick(std::max(std::abs(v[0]), std::abs(v[1])), current.threshold + 2,
                                 1.f + compMix * (current.glueRatio - 1.f));
      v[0] *= gg;
      v[1] *= gg;
    }
    for (int c = 0; c < 2; ++c)
      v[c] = warm[c].process(v[c], current.saturationDb);
    float sb[2];
    for (int c = 0; c < 2; c++)
      sb[c] = sib[c][1].tick(sib[c][0].tick(v[c]));
    // De-esser by events (DSP revision 14). A sibilant is a moment in which its range carries
    // almost the whole signal, at any level; a sung vowel never does. The reduction therefore
    // follows how far the range dominates (from 14 dB under the whole signal, full from 6 dB under)
    // and not how loud it is, so quiet and loud phrases are treated alike and vowels are left alone.
    {
      const float sp = std::max(std::abs(sb[0]), std::abs(sb[1])), fp = std::max(std::abs(v[0]), std::abs(v[1]));
      sibEnv = sp > sibEnv ? sibEnv + float(sibUp) * (sp - sibEnv) : sibEnv * float(sibDown);
      fullEnv = fp > fullEnv ? fullEnv + float(sibUp) * (fp - fullEnv) : fullEnv * float(sibDown);
      float want = 0;
      if (current.deess > .001f && sibEnv > 1.e-3f)
        want = 10 * current.deess * std::clamp((db(sibEnv / std::max(fullEnv, 1.e-6f)) + 14) / 8, 0.f, 1.f);
      sibReduction += float(want > sibReduction ? redUp : redDown) * (want - sibReduction);
      // The reduction is a bell on the sibilant range whose depth follows the detector; it is
      // refreshed every 16 samples (a third of a millisecond) and skipped while it is at rest.
      if ((control & 15) == 0 && std::abs(sibReduction - essSet) > .03f) {
        essSet = sibReduction < .03f ? 0.f : sibReduction;
        for (auto &f : essBell)
          f.set(Biquad::Bell, sr, current.deessHz, -essSet, 1.0);
      }
      if (essSet > 0 || essRunning) {
        for (int c = 0; c < 2; c++)
          v[c] = float(essBell[c].tick(v[c]));
        essRunning = essSet > 0;
        if (!essRunning)
          for (auto &f : essBell)
            f.reset();
      }
    }
    if (!master) {
      // Ambience with ducking: the wet signal steps back while the dry source is loud.
      const float dryPeak = std::max(std::abs(v[0]), std::abs(v[1]));
      duckEnv = float((dryPeak > duckEnv ? duckAttack : duckRelease) * duckEnv +
                      (1 - (dryPeak > duckEnv ? duckAttack : duckRelease)) * dryPeak);
      const float duck = gain(-current.duckDb * std::clamp((db(duckEnv) + 35) / 25, 0.f, 1.f));
      float wetL = 0, wetR = 0;
      if (current.delayMix > .0005f || current.delayFeedback > .0005f) {
        delay.process(v[0], v[1], current.delayMs, std::min(current.delayFeedback, .5f), wetL, wetR);
        wetL *= current.delayMix;
        wetR *= current.delayMix;
      }
      float roomL = 0, roomR = 0;
      if (current.space > .0005f || target.space > .0005f) {
        if (!roomRunning)
          reverb.clear();
        roomRunning = true;
        reverb.process(v[0], v[1], roomL, roomR);
      } else
        roomRunning = false;
      // Sections: a little less room while the song is full, a little more while it is sparse.
      const float room = current.space * (1 - current.sectionSpace * sectionNow);
      v[0] += spaceMix * duck * (roomL * room + wetL);
      v[1] += spaceMix * duck * (roomR * room + wetR);
    }
    sectionNow += float(sectionRate) * (sectionWanted - sectionNow);
    float mid = .5f * (v[0] + v[1]), side = .5f * (v[0] - v[1]);
    const float monoSide = bassSide.tick(side);
    float adjustedSide = side + lowMonoMix * (monoSide - side);
    adjustedSide += (current.highWidth - 1) * highSide.tick(adjustedSide);
    adjustedSide = float(sideShelf.tick(adjustedSide)); // treble of the sides only (0 dB = untouched)
    side += widthMix * (adjustedSide * current.width * (1 + current.sectionWidth * std::max(0.f, sectionNow)) - side);
    v[0] = mid + side;
    v[1] = mid - side;
    if (!master) {
      // Hold the lead voice against the music: when the music grows louder against the voice than
      // it is on average the voice is lifted by half the difference, and lowered when the music
      // falls away, inside the ride range. The average is learned while both play.
      ownPower += float(powerRate) * (.5f * (v[0] * v[0] + v[1] * v[1]) - ownPower);
      float wantedRide = 0;
      if (livePresent && current.leadRideDb > .01f && ownPower > 1.e-6f && liveMusicPower > 1.e-7f) {
        const float difference = 10 * std::log10(liveMusicPower / ownPower);
        rideSeconds += float(1 / sr);
        if (rideSeconds < 8)
          rideAverage = difference; // settle on the first seconds, then follow slowly
        else
          rideAverage += float(averageRate) * (difference - rideAverage);
        wantedRide = std::clamp(.5f * (difference - rideAverage), -current.leadRideDb, current.leadRideDb);
      }
      rideDb += float(rideRate) * (wantedRide - rideDb);
      const float rg = gain(rideDb * compMix + current.sectionDb * std::max(0.f, sectionNow));
      v[0] *= rg;
      v[1] *= rg;
    }
    v[0] *= std::min(1.f, 1.f - current.pan); // balance law: only the louder side is turned down
    v[1] *= std::min(1.f, 1.f + current.pan);
    if (master) {
      if (target.softClip && clipInChain)
        for (auto &x : v)
          x = softClip(x, .85f);
    } else {
      const float trim = gain(current.outputDb);
      for (auto &x : v)
        x = softClip(x * trim, .95f); // output protection: transparent below -0.45 dBFS
    }
    l = finite(v[0]);
    r = finite(v[1]);
  }
  // Live levels of the other tracks for the coming block (from the session's LiveBus).
  void live(float voiceEnvelope, float kickEnvelope, float musicPower, bool present) {
    liveVoice = voiceEnvelope;
    liveKick = kickEnvelope;
    liveMusicPower = musicPower;
    livePresent = present;
  }
  // Band powers of the tracks of higher priority for the coming block (DSP revision 12).
  void liveBandsAbove(const std::array<float, liveBands> &above) { liveAbove = above; }
  // All other tracks' band powers and the cuts Auto Master asks for (DSP revision 17).
  void masterAsks(const std::array<float, liveBands> &cutDb, const std::array<float, liveBands> &allOthers) {
    masterCut = cutDb;
    liveAll = allOthers;
  }
  float breathReduction() const { return -db(brGain); }
  const std::array<float, liveBands> &bandPowers() const { return bankPower; }
  float unmask(int band) const { return unmaskNow[size_t(std::clamp(band, 0, liveBands - 1))]; }
  float unmaskDeepest() const { return *std::max_element(unmaskNow.begin(), unmaskNow.end()); }
  // How full the present section of the song is (-1 .. 1), from the session's song map.
  void section(float intensity) { sectionWanted = std::clamp(intensity, -1.f, 1.f); }
  float sectionValue() const { return sectionNow; }
  float voiceDuck() const { return current.voiceDuckDb * voiceAmount; }
  float kickDuck() const { return current.kickDuckDb * kickAmount; }
  float leadRide() const { return rideDb; }
  float reduction() const { return grValue; }
  float expansion() const { return expansionValue; }
  float adaptiveReduction(int band) const { return adaptive[std::clamp(band, 0, 3)].reductionDb(); }
  float bandReduction(int band) const { return multiband.bandReductionDb(band); }
  float riderDb() const { return rider.adjustment(); }
  float glueReduction() const { return glue.gr(); }
  float deesserReduction() const { return sibReduction; }
};
} // namespace autoaudio
