// Old against new: the background work of one Auto Mixer instance and of a session of many.
// Built twice: against the headers of the release before (without NEW) and against the current
// ones (with NEW), e.g. cl /O2 /std:c++20 /EHsc /DNEW /ISource/Core /ISource/Session /Ivendor/ebur128 scripts/bench.cpp build/ebur128.lib
#include "Analysis.h"
#include "Session.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace autoaudio;
using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }
int main() {
  const double sr = 48000;
  const int seconds = 20;
  std::vector<float> audio(size_t(sr * seconds) * 2);
  std::mt19937 rng(7);
  std::uniform_real_distribution<float> noise(-1, 1);
  for (size_t n = 0; n < audio.size() / 2; ++n) {
    const double t = double(n) / sr;
    const float env = float(.6 + .4 * std::sin(2 * pi * 1.7 * t));
    const float x = env * float(.2 * std::sin(2 * pi * 196 * t) + .1 * std::sin(2 * pi * 587 * t + .3) + .05 * std::sin(2 * pi * 2349 * t)) + .01f * noise(rng);
    audio[2 * n] = x;
    audio[2 * n + 1] = .8f * x + .004f * noise(rng);
  }
  const size_t frames = audio.size() / 2;
  // ---- 1. analysis worker of one instance, per second of audio
  auto worker = [&](int analysers, bool cut, size_t getEvery, size_t learnEvery) {
    auto a = std::make_unique<std::array<Analysis, 3>>();
    for (auto &x : *a)
#ifdef NEW
      x.reset(sr, 2, cut);
#else
      x.reset(sr, 2), (void)cut;
#endif
    volatile float sink = 0;
    const auto t0 = Clock::now();
    size_t sinceGet = 0, sinceLearn = 0;
    for (size_t at = 0; at + 512 <= frames; at += 512) {
      for (int k = 0; k < analysers; ++k)
        (*a)[size_t(k)].add(&audio[2 * at], 512);
      sinceGet += 512;
      sinceLearn += 512;
      if (sinceGet >= getEvery) {
        sinceGet = 0;
        for (int k = 0; k < std::min(2, analysers); ++k)
          sink = sink + (*a)[size_t(k)].get().lufs;
      }
      if (sinceLearn >= learnEvery) {
        sinceLearn = 0;
        sink = sink + (*a)[size_t(analysers - 1)].get().lufs;
      }
    }
    return ms(t0) / seconds;
  };
#ifdef NEW
  std::printf("worker, settled track, window closed : %.2f ms per second of audio\n", worker(1, false, size_t(1) << 40, 4800));
  std::printf("worker, window open or pass verified : %.2f ms per second of audio\n", worker(3, false, 4800, 4800));
#else
  std::printf("worker, always                       : %.2f ms per second of audio\n", worker(3, true, 512, 12000));
#endif
  // ---- 2. related-track check of a pair that is unrelated (nearly every pair of a session)
  {
    using session::LowTap;
    std::mt19937 r2(11);
    for (int slot : {60, 61}) {
      LowTap::clear(slot);
      float lp = 0;
      for (int i = 0; i < 12000; ++i) {
        lp += .35f * (noise(r2) - lp);
        LowTap::write(slot, i, .2f * lp);
      }
    }
    volatile float sink = 0;
    const int rounds = 300;
    const auto t0 = Clock::now();
    for (int i = 0; i < rounds; ++i)
      sink = sink + LowTap::relation(60, 61).correlation;
    const double each = ms(t0) / rounds;
    const int n = 30;
#ifdef NEW
    // one correlation per pair serves polarity and alignment; unrelated pairs are looked at every 16 s
    const double perTwoSeconds = n * (n - 1) * each / 8;
#else
    // polarity against the tracks before it and alignment against all others, a correlation each
    const double perTwoSeconds = n * ((n - 1) + (n - 1) / 2.) * each;
#endif
    std::printf("one unrelated pair                   : %.3f ms\n", each);
    std::printf("30 tracks, all pairs, every 2 s      : %.1f ms of the host's interface thread (%.1f%% of it)\n", perTwoSeconds, perTwoSeconds / 20);
    LowTap::clear(60);
    LowTap::clear(61);
  }
  // ---- 3. session bookkeeping of 30 instances, 20 ticks a second each
  {
    using namespace session;
    Registry reg;
    const int n = 30;
    std::vector<Snapshot> snaps(n);
    for (int i = 0; i < n; ++i) {
      auto &s = snaps[size_t(i)];
      s.id = "instance-0000-0000-0000-" + std::to_string(1000 + i);
      s.name = "Track " + std::to_string(i);
      s.features.valid = true;
      for (int k = 0; k < 10; ++k)
        s.plan.reasons.push_back("Reduced a 5 dB low-mid buildup by -1.8 dB near 367 Hz, reason number " + std::to_string(k) + " of this plan.");
      s.plan.version = 3;
      s.transportSeconds = 10;
      s.playing = true;
      s.stable = true;
      s.heartbeatMs = 1000;
      reg.publish(s);
    }
    volatile uint64_t sink = 0;
    const int ticks = 20;
    const auto t0 = Clock::now();
    for (int tick = 0; tick < ticks; ++tick)
      for (int i = 0; i < n; ++i) {
        const int64_t now = 1000 + tick * 50;
#ifdef NEW
        reg.beat(snaps[size_t(i)].id, 10 + tick * .05, true, true, false, 0, now);
        const auto sum = reg.summary(snaps[size_t(i)].id, now);
        sink = sink + sum.configuration + uint64_t(sum.size);
#else
        Snapshot s = snaps[size_t(i)]; // built anew on every tick
        s.transportSeconds = 10 + tick * .05;
        s.heartbeatMs = now;
        reg.publish(s);
        auto group = reg.group(s.id, now);
        if (group.size() >= 2 && Registry::coordinator(group) == s.id)
          sink = sink + Registry::configuration(group);
        sink = sink + group.size();
#endif
      }
    std::printf("session bookkeeping, 30 tracks       : %.1f ms per second on the host's interface thread\n", ms(t0));
  }
  return 0;
}
