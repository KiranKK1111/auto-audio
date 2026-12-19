#pragma once
// How does an instrument bend? (product 3.2.0; from 3.1.0: does it bend its notes one by one?)
//
// A VST3 instrument cannot be asked whether it understands MPE, so it is listened to. The probe
// plays the instrument where nobody hears it (the caller renders into a buffer of its own):
//
//   1. one note, A3, on the first note channel of an MPE zone: what does its sound look like, as
//      levels a semitone apart over five octaves?
//   2. the same key on two note channels at once, the second bent up on its own channel by what
//      is sixteen semitones for an instrument that keeps to the range it was told (48): what
//      sounds now?
//
// An instrument that bends note by note sounds the first picture and the same picture sixteen
// semitones higher, together. One with a single pitch wheel sounds one of the two, twice. One that
// bends note by note but keeps its own range sounds the second picture eight, four or thirty-two
// semitones higher (a range of 24, 12 or 96): that is told apart, because the cure is another one.
// One that is silent on the note channels but plays on the first channel has no MPE switched on.
//
// From 3.2.0 the pitch wheel of the first channel is listened to as well, before any of that: the
// instrument is told a bend range of seven semitones, a note is played plain and then with the
// wheel full up. Seven semitones higher: it keeps to the range it is told, and any glide can be
// played through it. Another distance: that is its own range, and glides are scaled to it.
//
// Before it, the instrument is told of an MPE zone and of 48 semitones a channel; after it, the
// notes are ended, the wheels centred and the zone taken back. The answer is a measurement on the
// sound that is loaded: an instrument that is silent, or whose sound has no pitch (noise, drums),
// gives "unknown", and nothing is claimed for another sound of the same instrument.
//
// `Instrument` needs:  void send(uint8_t status, uint8_t a, uint8_t b)   queued for the next render
//                      void render(float *mono, int samples)             the instrument's output, summed
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace autoaudio::probe {
enum class Verdict : int { Unknown = 0, PerNote = 1, Shared = 2, FirstOnly = 3, OtherRange = 4 };
inline const char *name(Verdict v) {
  return v == Verdict::PerNote ? "yes" : v == Verdict::Shared ? "no" : v == Verdict::FirstOnly ? "first" : v == Verdict::OtherRange ? "range" : "unknown";
}
// How much of `hz` a stretch of samples holds (one bin of a Fourier transform, Hann window), as an amplitude.
inline double amount(const float *x, int count, double hz, double rate) {
  double re = 0, im = 0;
  const double pi = 3.14159265358979323846;
  // The window and the turning of the frequency by recurrence: no sine or cosine per sample.
  const double wStep = 2 * pi / double(std::max(1, count)), fStep = 2 * pi * hz / rate;
  const double wc = std::cos(wStep), ws = std::sin(wStep), fc = std::cos(fStep), fs = std::sin(fStep);
  double wr = 1, wi = 0, fr = 1, fi = 0;
  for (int i = 0; i < count; ++i) {
    const double w = .5 - .5 * wr;
    re += w * x[i] * fr;
    im += w * x[i] * fi;
    const double nwr = wr * wc - wi * ws, nfr = fr * fc - fi * fs;
    wi = wr * ws + wi * wc;
    wr = nwr;
    fi = fr * fs + fi * fc;
    fr = nfr;
  }
  return 4 * std::sqrt(re * re + im * im) / double(std::max(1, count));
}
// A sound as levels a semitone apart, from A2 (110 Hz) up five octaves.
constexpr int bins = 61;
using Picture = std::array<double, bins>;
inline Picture picture(const float *x, int count, double rate) {
  Picture p{};
  for (int k = 0; k < bins; ++k) {
    const double hz = 110. * std::pow(2., k / 12.);
    p[size_t(k)] = hz < rate * .45 ? amount(x, count, hz, rate) : 0.;
  }
  return p;
}
inline double dot(const Picture &a, const Picture &b) {
  double s = 0;
  for (int k = 0; k < bins; ++k)
    s += a[size_t(k)] * b[size_t(k)];
  return s;
}
inline Picture raised(const Picture &p, int semitones) {
  Picture q{};
  for (int k = semitones; k < bins; ++k)
    q[size_t(k)] = p[size_t(k - semitones)];
  return q;
}
struct Heard {
  double first = 0, alone = 0, both = 0; // how loud: a note on the first channel, on a note channel, two notes
  double stays = 0, moves = 0;           // of two notes: how much of the picture stays, how much stands higher (1 = one note's worth)
  double apart = 0;                      // 0..1: how well the picture and the raised picture can be told apart
  int semitones = 0;                     // by how many semitones the bent note stood higher (0: it did not stand apart)
  int range = 0;                         // OtherRange: the bend range the instrument keeps for a note channel
  int wheel = -1;                        // the pitch wheel of the first channel: 0 it keeps to the range it is told, n its own range in semitones, -1 not heard
};
template <class Instrument> Verdict perNoteBends(Instrument &instrument, double rate, Heard *heard = nullptr) {
  const int key = 57;   // A3
  const int asked = 16; // semitones, when 48 are a full bend
  const int listen = int(rate * .30), settle = int(rate * .10), rest = int(rate * .25);
  std::vector<float> buffer(size_t(listen + settle));
  const auto controller = [&](int channel, int number, int value) { instrument.send(uint8_t(0xB0 | channel), uint8_t(number), uint8_t(value)); };
  const auto bend = [&](int channel, double semitones) {
    const int v = std::clamp(int(std::lround(8192 + semitones / 48. * 8191)), 0, 16383);
    instrument.send(uint8_t(0xE0 | channel), uint8_t(v & 0x7F), uint8_t((v >> 7) & 0x7F));
  };
  const auto zone = [&](int members) {
    controller(0, 101, 0);
    controller(0, 100, 6);
    controller(0, 6, members);
  };
  const auto quiet = [&](int samples) {
    for (int done = 0; done < samples; done += int(buffer.size()))
      instrument.render(buffer.data(), std::min(int(buffer.size()), samples - done));
  };
  const auto loud = [](const Picture &p) { return std::sqrt(dot(p, p)); };
  const auto sounded = [&]() {
    instrument.render(buffer.data(), settle + listen);
    return picture(buffer.data() + settle, listen, rate);
  };
  const auto note = [&](int channel) {
    instrument.send(uint8_t(0x90 | channel), uint8_t(key), 100);
    const Picture p = sounded();
    instrument.send(uint8_t(0x80 | channel), uint8_t(key), 0);
    quiet(rest);
    return p;
  };
  Heard h;
  // 0. The pitch wheel of the first channel, with a range of seven semitones asked for.
  {
    controller(0, 101, 0);
    controller(0, 100, 0);
    controller(0, 6, 7);
    controller(0, 38, 0);
    bend(0, 0);
    const Picture plain = note(0);
    const Picture fifth = raised(plain, 7);
    const double level = dot(plain, plain);
    const bool pitched = level >= 1.e-8 && dot(fifth, fifth) > 1.e-12 && 1 - dot(plain, fifth) / std::sqrt(level * dot(fifth, fifth)) >= .35;
    if (pitched) {
      instrument.send(uint8_t(0xE0), uint8_t(0x7F), uint8_t(0x7F)); // the wheel full up
      const Picture bent = note(0);
      instrument.send(uint8_t(0xE0), uint8_t(0x00), uint8_t(0x40));
      const double heardLevel = dot(bent, bent);
      double best = heardLevel > 1.e-12 ? dot(bent, plain) / std::sqrt(heardLevel * level) : 1.; // where it was: it did not bend
      for (int s = 1; s <= 48 && heardLevel > 1.e-12; ++s) {
        const Picture q = raised(plain, s);
        const double qq = dot(q, q);
        if (qq < .05 * level)
          break; // too little of the sound is left in view that far up
        const double like = dot(bent, q) / std::sqrt(heardLevel * qq);
        if (like > best + .02 && like > .6) {
          best = like;
          h.wheel = s;
        }
      }
      if (h.wheel == 7)
        h.wheel = 0; // as told
    }
    quiet(rest);
  }
  // Put back: notes off, wheels centred, the zone taken away.
  const auto done = [&](Verdict v) {
    for (int channel : {0, 1, 2}) {
      instrument.send(uint8_t(0x80 | channel), uint8_t(key), 0);
      bend(channel, 0);
      controller(channel, 123, 0);
      controller(channel, 120, 0);
    }
    zone(0);
    quiet(rest);
    if (heard)
      *heard = h;
    return v;
  };
  zone(15);
  for (int channel : {1, 2}) {
    controller(channel, 101, 0);
    controller(channel, 100, 0);
    controller(channel, 6, 48);
    controller(channel, 38, 0);
    bend(channel, 0);
  }
  // 1. One note on a note channel.
  Picture one = note(1);
  if (loud(one) < 1.e-4) {
    // Nothing on a note channel. Does it play on the first channel at all?
    h.first = loud(note(0));
    if (h.first < 1.e-4)
      return done(Verdict::Unknown);
    // It does. An instrument that was still starting may only just have found its voice: the
    // note channel is asked once more before it is said to be deaf there.
    one = note(1);
    if (loud(one) < 1.e-4)
      return done(Verdict::FirstOnly);
  }
  h.alone = loud(one);
  // A sound without a pitch looks the same wherever it is raised to: nothing can be told from it.
  const Picture up = raised(one, asked);
  h.apart = 1 - dot(one, up) / std::sqrt(std::max(1.e-30, dot(one, one) * dot(up, up)));
  // (Noise scores about 0.2 here, a tone with overtones 0.5 and more.)
  if (dot(up, up) < 1.e-12 || h.apart < .35)
    return done(Verdict::Unknown);
  // 2. Two notes on two channels, one of them bent up on its own channel.
  bend(2, asked);
  instrument.send(uint8_t(0x91), uint8_t(key), 100);
  instrument.send(uint8_t(0x92), uint8_t(key), 100);
  const Picture two = sounded();
  h.both = loud(two);
  // What sounds, as so much of the picture where it was and so much of it `s` semitones higher
  // (least squares). Tried for the range it was told and for the other usual ranges.
  double best = 1.e30;
  for (int s : {asked, asked / 2, asked / 4, asked * 2}) {
    const Picture q = raised(one, s);
    const double pp = dot(one, one), qq = dot(q, q), pq = dot(one, q), det = pp * qq - pq * pq;
    if (qq < 1.e-12 || det < 1.e-6 * pp * qq)
      continue;
    const double ps = dot(one, two), qs = dot(q, two);
    const double a = (ps * qq - qs * pq) / det, b = (qs * pp - ps * pq) / det;
    double left = 0;
    for (int k = 0; k < bins; ++k) {
      const double miss = two[size_t(k)] - a * one[size_t(k)] - b * q[size_t(k)];
      left += miss * miss;
    }
    left /= std::max(1.e-30, dot(two, two));
    if (s == asked) {
      h.stays = a;
      h.moves = b;
    }
    if (a > .35 && b > .35 && left < .5 && left < best) {
      best = left;
      h.semitones = s;
      h.stays = a;
      h.moves = b;
    }
  }
  if (h.semitones == asked)
    return done(Verdict::PerNote);
  if (h.semitones > 0) {
    h.range = 48 * h.semitones / asked;
    return done(Verdict::OtherRange);
  }
  return done(Verdict::Shared);
}
} // namespace autoaudio::probe
