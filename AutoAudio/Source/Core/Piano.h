#pragma once
// Auto Compose's own piano (product 3.0.0): the sound the plugin makes when no other instrument is
// loaded, so that a note, a chord or a whole clip can be heard the moment it is drawn.
//
// It is a small additive model, not a sampled instrument. A note is a set of partials that are a
// little sharper than whole multiples of the fundamental, as the partials of a stiff string are
// (more so towards the top of the keyboard). How loud each partial starts follows where the hammer
// strikes and how hard: a soft note is duller. Every partial dies away on its own, the high ones
// first; the first moment of a note is louder than what follows (the two stages of a piano tone);
// the middle and upper notes have a second string a fraction of a cent away, which gives the slow
// beat of a real unison. A short low thump stands for the hammer, and letting go of a key damps
// the note the way a felt damper does (the top octave and a half has no dampers and rings on).
//
// Every voice has its own pitch offset, so the notes of a chord can bend apart: the piano follows
// a pitch line exactly, including a vibrato. Nothing here allocates after prepare().
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace autoaudio::piano {
constexpr int maxVoices = 32, maxPartials = 16;
class Piano {
  struct Partial {
    float phase = 0, inc = 0, amp = 0, decay = 1;
  };
  struct Voice {
    bool sounding = false, held = false;
    int tag = -1, key = 60, count = 0;
    float gain = 0;               // from the velocity
    float attack = 0, attackStep = 1;
    float prompt = 1, promptDecay = 1; // the louder first moment, dying away fast
    float release = 1, releaseDecay = 1;
    float ratio = 1, target = 1;  // pitch against the key's own, and where it is going
    float left = .7f, right = .7f, wantLeft = .7f, wantRight = .7f;
    float thump = 0, thumpDecay = 1, thumpTone = 0, thumpCoef = .1f;
    uint32_t noise = 1;
    uint64_t age = 0;
    std::array<Partial, maxPartials> partials{};
  };
  std::array<Voice, maxVoices> voices{};
  std::array<float, 2049> sine{};
  double rate = 48000;
  float glide = .01f, panGlide = .001f;
  uint64_t counter = 1;
  static float ratioOf(float semitones) { return std::pow(2.f, semitones / 12.f); }
  Voice *find(int tag) {
    for (auto &v : voices)
      if (v.sounding && v.tag == tag)
        return &v;
    return nullptr;
  }
  static void place(Voice &v, float pan) {
    // Low notes a little to the left, high ones to the right, as from the player's seat; a note's
    // own pan line moves it further. Equal power.
    const float keyed = .5f + (float(v.key) - 64.5f) / 87.f * .5f;
    const float p = std::clamp(keyed + (pan - .5f) * 2.f, 0.f, 1.f);
    v.wantLeft = std::cos(p * 1.5707963f);
    v.wantRight = std::sin(p * 1.5707963f);
  }

public:
  Piano() {
    for (size_t i = 0; i < sine.size(); ++i)
      sine[i] = float(std::sin(6.28318530717958647692 * double(i) / 2048.));
  }
  void prepare(double sampleRate) {
    rate = std::max(8000., sampleRate);
    glide = float(1 - std::exp(-1 / (rate * .002)));
    panGlide = float(1 - std::exp(-1 / (rate * .02)));
    for (auto &v : voices)
      v = Voice{};
    counter = 1;
  }
  int active() const {
    int n = 0;
    for (auto &v : voices)
      n += v.sounding;
    return n;
  }
  // `tag` names the note for what follows (its bend, its pan, its end). A tag that still sounds is
  // let go first: its old note dies away under the new one.
  void noteOn(int tag, int key, float velocity, float semitones = 0, float pan = .5f) {
    if (auto *old = find(tag)) {
      old->held = false;
      old->tag = -1;
    }
    Voice *v = nullptr;
    for (auto &c : voices)
      if (!c.sounding) {
        v = &c;
        break;
      }
    if (!v) { // none free: a note that was let go gives way before one still held, the oldest first
      for (auto &c : voices)
        if (!v || (c.held ? 1 : 0) < (v->held ? 1 : 0) || (c.held == v->held && c.age < v->age))
          v = &c;
    }
    *v = Voice{};
    key = std::clamp(key, 0, 127);
    velocity = std::clamp(velocity, 0.f, 1.f);
    v->sounding = v->held = true;
    v->tag = tag;
    v->key = key;
    v->age = counter++;
    v->noise = uint32_t(key * 2654435761u + uint32_t(counter) * 40503u) | 1u;
    v->gain = .2f * (.04f + .96f * std::pow(velocity, 1.7f));
    v->attackStep = float(1 / (rate * (.0012 + .0018 * (1 - velocity))));
    v->ratio = v->target = ratioOf(semitones);
    place(*v, pan);
    v->left = v->wantLeft;
    v->right = v->wantRight;
    const double f0 = 440. * std::pow(2., (key - 69) / 12.);
    // Stiffness of the string: next to nothing in the bass, about 0.02 at the very top.
    const double stiff = 6.e-5 * std::exp(std::max(0, key - 40) * .086);
    // How long the fundamental rings (to a thousandth of its level): 14 s in the bass, under a second at the top.
    const double ring = 14. * std::pow(2., -(key - 36) / 17.);
    const double tau = ring / 6.9;
    // The hammer strikes about an eighth of the way along the string; soft notes and high notes have fewer strong partials.
    const double strike = 1 / (7.6 + .02 * (key - 60));
    const double slope = 1.05 + (1 - velocity) * 1.15 + std::max(0, key - 72) * .02;
    const bool unison = key >= 44; // two strings, a fraction of a cent apart
    const double apart = .55 + .35 * ((key * 37) % 11) / 11.;
    int count = 0;
    double total = 0;
    for (int k = 1; k <= 12 && count < maxPartials; ++k) {
      const double f = f0 * k * std::sqrt(1 + stiff * k * k);
      if (f > rate * .42)
        break;
      double a = std::pow(double(k), -slope) * (.3 + .7 * std::abs(std::sin(3.14159265358979 * k * strike)));
      if (k == 1 && f0 < 90)
        a *= .45 + .55 * f0 / 90; // the lowest fundamentals are weak in a piano
      const double tk = tau / (1 + .3 * (k - 1) + .02 * (k - 1) * (k - 1));
      const float decay = float(std::exp(-1 / (rate * tk)));
      const bool twin = unison && k <= 3 && count + 1 < maxPartials;
      auto &p = v->partials[size_t(count++)];
      p.phase = float((k * 0.137) - std::floor(k * 0.137));
      p.inc = float(f / rate);
      p.amp = float(twin ? a * .5 : a);
      p.decay = decay;
      if (twin) {
        auto &q = v->partials[size_t(count++)];
        q = p;
        q.inc = float(f * std::pow(2., apart / 1200.) / rate);
        q.phase = p.phase + .25f;
      }
      total += a;
    }
    v->count = count;
    const float norm = total > 0 ? float(1 / total) : 0.f;
    for (int i = 0; i < count; ++i)
      v->partials[size_t(i)].amp *= norm;
    v->promptDecay = float(std::exp(-1 / (rate * std::clamp(tau * .12, .03, .35))));
    // The dampers: quick in the middle, slower in the bass, none above the top octave and a half.
    v->releaseDecay = key >= 90 ? 1.f : float(std::exp(-1 / (rate * (.035 + .09 * std::clamp((60 - key) / 40., 0., 1.)))));
    v->thump = (.05f + .25f * velocity) * v->gain * 1.4f;
    v->thumpDecay = float(std::exp(-1 / (rate * .012)));
    v->thumpCoef = float(1 - std::exp(-6.28318530717958647692 * std::clamp(500. + 14. * (key - 21), 300., 2400.) / rate));
  }
  void noteOff(int tag) {
    if (auto *v = find(tag)) {
      v->held = false;
      v->tag = -1;
    }
  }
  void bend(int tag, float semitones) {
    if (auto *v = find(tag))
      v->target = ratioOf(std::clamp(semitones, -96.f, 96.f));
  }
  void pan(int tag, float position) {
    if (auto *v = find(tag))
      place(*v, std::clamp(position, 0.f, 1.f));
  }
  // Every note is let go (their dampers fall); `now` cuts them short instead.
  void allOff(bool now = false) {
    for (auto &v : voices) {
      v.held = false;
      v.tag = -1;
      if (now)
        v.sounding = false;
    }
  }
  // Adds `n` samples to left and right (either may be the same buffer for one channel).
  void render(float *left, float *right, int n) {
    for (auto &v : voices) {
      if (!v.sounding)
        continue;
      float loudest = 0;
      for (int s = 0; s < n; ++s) {
        v.ratio += glide * (v.target - v.ratio);
        v.left += panGlide * (v.wantLeft - v.left);
        v.right += panGlide * (v.wantRight - v.right);
        if (v.attack < 1)
          v.attack = std::min(1.f, v.attack + v.attackStep);
        if (!v.held)
          v.release *= v.releaseDecay;
        v.prompt *= v.promptDecay;
        float sum = 0;
        for (int i = 0; i < v.count; ++i) {
          auto &p = v.partials[size_t(i)];
          const float step = p.inc * v.ratio;
          p.phase += step;
          p.phase -= float(int(p.phase));
          p.amp *= p.decay;
          if (step < .45f) { // a partial bent beyond what the sample rate can carry is left out
            const float x = p.phase * 2048.f;
            const int i0 = int(x);
            sum += p.amp * (sine[size_t(i0)] + (x - float(i0)) * (sine[size_t(i0 + 1)] - sine[size_t(i0)]));
          }
        }
        v.noise = v.noise * 1664525u + 1013904223u;
        v.thumpTone += v.thumpCoef * ((float(v.noise >> 8) / 8388608.f - 1.f) * v.thump - v.thumpTone);
        v.thump *= v.thumpDecay;
        const float y = (sum * v.gain * (.62f + .38f * v.prompt) + v.thumpTone) * v.attack * v.release;
        left[s] += y * v.left;
        right[s] += y * v.right;
        loudest = std::max(loudest, std::abs(y));
      }
      float remaining = 0;
      for (int i = 0; i < v.count; ++i)
        remaining += v.partials[size_t(i)].amp;
      // A voice is done when nothing of it can be heard any more (about -96 dB).
      if (remaining * v.gain * v.release < 1.6e-5f && loudest < 1.6e-5f)
        v.sounding = false;
    }
  }
};
} // namespace autoaudio::piano
