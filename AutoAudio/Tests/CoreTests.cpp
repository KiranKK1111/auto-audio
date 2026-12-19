// Portable core tests (no JUCE). Covers metering calibration, DSP safety, decision rules 6 (automatic
// rules, roles, styles, delivery profiles, reference matching, the control layer, manual fields and locks),
// automatic loudness goals, verification gates and the session registry protocol 1.
#include "../Source/Core/Analysis.h"
#include "../Source/Core/Bend.h"
#include "../Source/Core/Brain.h"
#include "../Source/Core/Dsp.h"
#include "../Source/Core/MpeProbe.h"
#include "../Source/Core/Piano.h"
#include "../Source/Core/Rack.h"
#include "../Source/Session/Session.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
using namespace autoaudio;
int checks = 0;
void require(bool v, const char *message) {
  checks++;
  if (!v)
    throw std::runtime_error(message);
}
Features tone(double sr, int channels, float amplitude = 0.1f, double seconds = 4) {
  Analysis a;
  a.reset(sr, channels);
  std::vector<float> b(size_t(sr * seconds) * size_t(channels));
  for (size_t i = 0; i < b.size() / size_t(channels); i++)
    for (int c = 0; c < channels; c++)
      b[i * size_t(channels) + size_t(c)] = amplitude * float(std::sin(2 * pi * 1000 * i / sr));
  a.add(b.data(), b.size() / size_t(channels));
  return a.get();
}
// Synthetic feature snapshots for rule tests (measured fields only).
Features synthetic(float lufs, float peak, float crest, std::array<float, bands> spectrum,
                   float sideRatio = 0, float correlation = 1) {
  Features f;
  f.valid = true;
  f.seconds = f.activeSeconds = 20;
  f.lufs = lufs;
  f.peak = f.truePeak = peak;
  f.rms = peak - crest;
  f.crest = crest;
  f.spectrum = spectrum;
  f.sideRatio = sideRatio;
  f.correlation = correlation;
  f.lowCorrelation = correlation;
  f.activity = .8f;
  f.flatness = .15f;
  f.noiseFloor = -80;
  double sum = 0, weighted = 0;
  for (int b = 0; b < bands; ++b) {
    double p = std::pow(10., spectrum[b] / 10);
    sum += p;
    weighted += p * bandHz(b);
  }
  f.centroid = float(weighted / std::max(1.e-15, sum));
  return f;
}
std::array<float, bands> flat(float level) {
  std::array<float, bands> s;
  s.fill(level);
  return s;
}
int main() {
  try {
    for (double sr : {44100., 48000., 96000.}) {
      auto mono = tone(sr, 1);
      auto stereo = tone(sr, 2);
      std::cout << sr << " mono=" << mono.lufs << " stereo=" << stereo.lufs << "\n";
      require(std::abs(mono.lufs + 23.0f) < .2f, "1 kHz mono loudness calibration");
      require(std::abs(stereo.lufs - mono.lufs - 3.0103f) < .11f, "Stereo energy weighting");
      require(std::abs(mono.peak + 20) < .02, "Peak meter");
      require(mono.valid, "Active analysis accepted");
      require(std::abs(mono.correlation - 1) < .0001, "Correlation");
      require(std::abs(mono.lowCorrelation - 1) < .01, "Low-band correlation of a mono source");
      require(mono.transientDensity < .5f, "Steady tone has no transients");
      Engine e;
      e.prepare(sr, false);
      Settings s;
      e.settle(s);
      double energy = 0;
      for (int i = 0; i < int(sr); i++) {
        float l = .1f * float(std::sin(2 * pi * 1000 * i / sr)), r = l;
        e.process(l, r);
        require(std::isfinite(l) && std::isfinite(r), "finite DSP");
        if (i > sr / 2)
          energy += l * l;
      }
      require(std::abs(10 * std::log10(energy / (sr / 2)) + 23.01) < .2, "Neutral mixer response");
      require(e.latency() == int(std::round(sr * limits::repairLookaheadSeconds)) + (std::max(16, int(std::round(sr * limits::mouthLookaheadSeconds))) + std::max(8, int(std::round(sr * .001)))) + Saturator::latencySamples, "Reported latency equals the repair and mouth-click lookaheads");
      PeakLimiter limit;
      limit.prepare(sr, 72);
      float ceiling = gain(-1);
      std::mt19937 rng(42);
      std::uniform_real_distribution<float> random(-3, 3);
      for (int i = 0; i < 20000; i++) {
        float l = random(rng), r = random(rng);
        limit.process(l, r, ceiling);
        require(std::max(std::abs(l), std::abs(r)) <= ceiling + 1.e-5f, "Limiter sample ceiling");
      }
      require(limit.peakReductionDb() > 6 && limit.meanReductionDb() > 0 &&
                  limit.meanReductionDb() <= limit.peakReductionDb(),
              "Limiter reports gain-reduction statistics");
    }
    // Silence never produces a decision.
    Analysis silence;
    silence.reset(48000, 2);
    std::vector<float> zeros(48000 * 2);
    silence.add(zeros.data(), 48000);
    auto sf = silence.get();
    require(!sf.valid && sf.lufs < -90, "Silence never produces a decision");
    require(!decideTrack(sf).committed && decideTrack(sf).settings.gainDb == 0, "No silence gain boost");
    require(!decideMaster(sf).committed && decideMaster(sf).settings.gainDb == 0, "No silence master drive");
    // Deterministic, bounded track and master rules.
    auto f = tone(48000, 2);
    for (float tempo : {0.f, 90.f, 128.f}) {
      auto a = decideTrack(f, tempo), b = decideTrack(f, tempo);
      require(a.settings.gainDb == b.settings.gainDb && a.reasons == b.reasons, "Deterministic track rules");
      require(a.settings.gainDb <= limits::maxGainDb && a.settings.gainDb >= limits::minGainDb, "Bounded gain");
      require(a.settings.midDb >= -6 && a.settings.midDb <= 6 && a.settings.highDb >= -6 && a.settings.highDb <= 6, "Bounded EQ");
      require(a.rules == rulesVersion && std::abs(a.confidence - .2f) < .01f && a.coverageSeconds > 3.9f,
              "Plan carries rules version and coverage confidence (4 of 20 s)");
      auto m = decideMaster(f, tempo), m2 = decideMaster(f, tempo);
      require(m.settings.gainDb == m2.settings.gainDb && m.reasons == m2.reasons, "Deterministic master rules");
      require(m.settings.ratio <= 1.8f && m.settings.ceiling == limits::masterCeilingDbTP, "Gentle master ratio, fixed ceiling");
    }
    require(decideTrack(f, 120).settings.release == 125, "Host tempo selects a sixteenth-note release");
    // Low-dominant material keeps its fundamental without any label.
    Features low = synthetic(-30, -8, 12, flat(-100));
    low.spectrum[2] = -10;
    auto autoLow = decideTrack(low);
    require(traits(low).lowDominant && autoLow.settings.hpf == 20, "Low-end traits preserve the fundamental");
    low.crest = 22;
    require(decideTrack(low).settings.attack == 30, "Strong transients receive a slower attack");
    // Hot inputs are bounded by headroom.
    Features hot = synthetic(-20, 2, 12, flat(-30)); // loudness wants -2 dB, true peak forces -8 dB
    require(decideTrack(hot).settings.gainDb <= -8 && decideTrack(hot).limited, "Headroom bounds hot inputs");
    // Dense full-mix detection: a wide broadband source is only given headroom.
    Features dense = synthetic(-16, -1, 10, flat(-30), .2f, .6f);
    dense.flatness = .3f;
    require(traits(dense).mixLike, "Wide, dense, broadband material is recognised as a mix");
    auto mixPlan = decideTrack(dense);
    require(mixPlan.settings.gainDb <= 0 && mixPlan.settings.hpf == 20 && mixPlan.settings.deess == 0,
            "A full mix on a track gets headroom only, never instrument levelling");
    require(!traits(f).mixLike, "A single tone is not a mix");
    // Voice-like inference from measurements.
    std::array<float, bands> voice = flat(-80);
    for (int b = 0; b < bands; ++b)
      voice[b] = bandHz(b) > 150 && bandHz(b) < 4000 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
    Features vocal = synthetic(-24, -6, 13, voice, .01f, .98f);
    vocal.activity = .7f;
    vocal.transientDensity = 1.5f;
    vocal.flatness = .1f;
    require(traits(vocal).vocalLike >= .6f, "Centred mid-register phrased material scores voice-like");
    vocal.spectrum[20] = -25; // heavy 5-9 kHz energy
    vocal.spectrum[21] = -25;
    require(decideTrack(vocal).settings.deess > 0, "Measured sibilance excess enables de-essing");
    // Noise floor close to the programme enables bounded expansion.
    Features noisy = synthetic(-24, -8, 12, flat(-40));
    noisy.noiseFloor = -45;
    noisy.rms = -20;
    auto nz = decideTrack(noisy);
    require(nz.settings.expandDb > 0 && nz.settings.expandDb <= 6, "Low SNR enables bounded expansion");
    noisy.noiseFloor = -90;
    require(decideTrack(noisy).settings.expandDb == 0, "Clean sources are not expanded");
    // Unstable low-frequency stereo keeps the lows mono.
    Features unstable = synthetic(-20, -6, 12, flat(-30), .1f, .5f);
    unstable.lowCorrelation = .1f;
    require(decideTrack(unstable).settings.lowMono, "Low-band instability keeps the low end mono");
    // Automatic loudness goal differentiates dynamic and dense material without any target input.
    Features dynamicMix = synthetic(-20, -3, 18, flat(-30), .1f, .8f);
    dynamicMix.levelSpread = 18;
    Features denseMix = synthetic(-12, -1, 7, flat(-25), .15f, .7f);
    denseMix.levelSpread = 4;
    denseMix.tempoStrength = .7f;
    auto gd = loudnessGoal(dynamicMix), gl = loudnessGoal(denseMix);
    require(gd.lufs < -15 && gl.lufs > gd.lufs + 3, "Dynamic material gets a quieter goal than dense material");
    require(gd.lufs >= -18 && gl.lufs <= -9, "Loudness goal stays inside -18..-9 LUFS");
    require(gd.limiterBudgetDb > gl.limiterBudgetDb, "Transient-rich material tolerates less limiting");
    Features quiet = synthetic(-30, -14, 14, flat(-40));
    require(loudnessGoal(quiet).lufs > -19, "A clean quiet mix is brought up to its goal");
    quiet.noiseFloor = -52;
    require(loudnessGoal(quiet).lufs <= -22 + .001f, "Loudness increase is limited to 8 dB when the noise floor is close");
    auto mp = decideMaster(dynamicMix);
    require(mp.committed == false && mp.settings.target == gd.lufs && mp.settings.gainDb <= 8, "Master plan carries the derived goal");
    Features finished = synthetic(-8, -.5f, 6, flat(-25), .15f, .7f);
    require(decideMaster(finished).settings.gainDb == 0 && decideMaster(finished).settings.ratio == 1,
            "Already loud, dense material only receives limiter safety");
    // Resonance detection and protection on real signals.
    auto analysis = std::make_unique<Analysis>();
    analysis->reset(48000, 1);
    std::vector<float> sound(4 * 48000);
    std::mt19937 generator(19);
    std::normal_distribution<float> noise(0, .03f);
    for (size_t i = 0; i < sound.size(); ++i)
      sound[i] = noise(generator) + .03f * float(std::sin(2 * pi * 2000 * i / 48000));
    analysis->add(sound.data(), sound.size());
    auto resonance = analysis->get();
    require(std::abs(resonance.resonanceHz[0] - 2000) < 30 && resonance.resonanceDb[0] >= 8 &&
                decideTrack(resonance).settings.dynamicDepth[0] > 0,
            "Persistent broadband resonance selects corrective DSP");
    analysis->reset(48000, 1);
    for (size_t i = 0; i < sound.size(); ++i) {
      sound[i] = noise(generator);
      for (int harmonic = 1; harmonic <= 3; ++harmonic)
        sound[i] += .025f / harmonic * float(std::sin(2 * pi * 375 * harmonic * i / 48000));
    }
    analysis->add(sound.data(), sound.size());
    auto harmonicProfile = analysis->get();
    require(harmonicProfile.flatness >= .08f && harmonicProfile.resonanceDb[0] == 0,
            "Protect an overtone series inside broadband sound");
    // Rhythm, transients and noise floor from real signals.
    analysis->reset(48000, 1);
    sound.resize(12 * 48000);
    for (size_t i = 0; i < sound.size(); ++i)
      sound[i] = i % 24000 < 6000 ? .1f * float(std::sin(2 * pi * 1000 * i / 48000)) : .0005f * noise(generator);
    analysis->add(sound.data(), sound.size());
    auto pulses = analysis->get();
    require(std::abs(pulses.tempo - 120) < 3, "Periodic onsets recover 120 BPM");
    require(pulses.transientDensity > 6 && pulses.transientDensity < 10,
            "Onset count gives transient density (24 bursts in 3 active seconds)");
    require(traits(pulses).percussive, "Sparse bursts read as percussive");
    require(pulses.noiseFloor < -60 && pulses.noiseFloor > -100, "Noise floor measured from quiet windows");
    // Dynamic EQ precision.
    for (double hz : {200., 2000.}) {
      DynamicBell band;
      band.prepare(48000);
      band.configure(2000, 3, 3, -12);
      double before = 0, after = 0;
      for (int i = 0; i < 96000; ++i) {
        float original = .1f * float(std::sin(2 * pi * hz * i / 48000)), left = original, right = left;
        band.process(left, right);
        if (i >= 48000) {
          before += original * original;
          after += left * left;
        }
      }
      auto change = 10 * std::log10(after / before);
      require(hz == 2000 ? change < -2.7 && change > -3.2 : std::abs(change) < .1,
              "Dynamic EQ cuts the target while preserving distant frequencies");
    }
    // Level rider bounds.
    LevelRider rider;
    rider.prepare(48000);
    float most = 0;
    for (int i = 0; i < 240000; ++i) {
      float l = i < 144000 ? .1f : .03f, r = l;
      rider.process(l, r, .5f);
      require(std::abs(rider.adjustment()) <= 6.001f, "Bound level riding to six decibels at half strength");
      if (i > 150000)
        most = std::max(most, rider.adjustment());
    }
    require(most > 1, "Sustained level drop triggers real upward riding");
    // Expander: quiet passages reduced by at most the configured depth, loud passages untouched.
    Expander expander;
    expander.prepare(48000);
    float loudGain = 1, quietGain = 1;
    for (int i = 0; i < 96000; ++i)
      loudGain = expander.tick(.3f, -40, 6);
    for (int i = 0; i < 96000; ++i)
      quietGain = expander.tick(.001f, -40, 6);
    require(std::abs(loudGain - 1) < 1.e-4f && quietGain < gain(-5.9f) && quietGain >= gain(-6.01f),
            "Expander is bounded and transparent above the detector level");
    // Pan law: centred content stays, far channel attenuates.
    {
      Engine e;
      e.prepare(48000, false);
      Settings s;
      s.pan = .3f;
      e.settle(s);
      double el = 0, er = 0;
      for (int i = 0; i < 48000; ++i) {
        float l = .1f * float(std::sin(2 * pi * 1000 * i / 48000)), r = l;
        e.process(l, r);
        if (i >= 24000) {
          el += l * l;
          er += r * r;
        }
      }
      require(std::abs(10 * std::log10(el / er) + 3.1) < .15 && std::abs(10 * std::log10(er / 24000) + 23.01) < .2,
              "Balance-law pan attenuates one side only");
    }
    // Session balance: lead inference, masking relief, placement and headroom are bounded.
    {
      std::vector<SessionTrack> tracks;
      SessionTrack lead{"b", "Voice", vocal, decideTrack(vocal)};
      Features broadF = synthetic(-18, -4, 12, flat(-35), .01f, 1);
      SessionTrack broad{"a", "Keys", broadF, decideTrack(broadF)};
      Features bassF = synthetic(-20, -6, 10, flat(-100));
      bassF.spectrum[1] = bassF.spectrum[2] = -12;
      SessionTrack bass{"c", "Bass", bassF, decideTrack(bassF)};
      tracks = {broad, lead, bass};
      auto plans = balanceSession(tracks);
      require(plans.size() == 3 && plans[1].fromSession, "Session returns one plan per track");
      float leadPost = vocal.lufs + plans[1].settings.gainDb, keysPost = broadF.lufs + plans[0].settings.gainDb;
      require(leadPost >= keysPost - .01f, "Inferred lead is lifted toward the front");
      require(plans[0].settings.dynamicDepth[0] > 0 || plans[0].settings.dynamicDepth[1] > 0 || plans[0].settings.dynamicDepth[2] > 0,
              "Accompaniment receives masking relief against the lead");
      require(plans[1].settings.pan == 0 && plans[2].settings.pan == 0, "Lead and low-dominant tracks stay centred");
      require(std::abs(plans[0].settings.pan) <= .3f, "Placement is bounded");
      auto again = balanceSession(tracks);
      for (size_t i = 0; i < 3; ++i)
        require(again[i].settings.gainDb == plans[i].settings.gainDb && again[i].reasons == plans[i].reasons,
                "Session balance is deterministic");
    }
    // Verification gates attenuate or revert regressions.
    {
      Plan plan = decideTrack(f);
      plan.settings.ratio = 3;
      plan.settings.hpf = 80;
      plan.settings.width = 1.2f;
      Features before = synthetic(-20, -6, 16, flat(-30), .05f, .9f);
      before.levelSpread = 12;
      Features after = before;
      after.crest = 8;              // 8 dB transient loss vs allowance 2 + 3 + .. -> halve
      after.correlation = .6f;      // correlation collapse -> width reset
      for (int b = 0; b < 5; ++b) // all bands below 120 Hz down 8 dB -> low loss gate
        after.spectrum[b] -= 8;
      after.levelSpread = 4;        // dynamics collapse
      auto v = verify(plan, before, after, false);
      require(v.measured && v.adjusted, "Regressions are detected");
      require(v.plan.settings.ratio < 3 && v.plan.settings.width == 1 && v.plan.settings.hpf < 80 && v.plan.settings.rider == 0,
              "Gates attenuate compression and revert width and high-pass");
      auto clean = verify(plan, before, before, false);
      require(clean.measured && !clean.adjusted && clean.plan.verified, "No false positives when nothing regressed");
      auto limited = verify(decideMaster(dynamicMix), before, before, true, 9, 3);
      require(limited.adjusted && limited.plan.settings.gainDb < decideMaster(dynamicMix).settings.gainDb,
              "Excess limiter gain reduction lowers master drive");
      auto pending = verify(plan, sf, sf, false);
      require(!pending.measured, "Verification waits for enough processed audio");
    }
    // Session registry: alignment, election, configuration hash and commands.
    {
      using namespace autoaudio::session;
      Registry reg;
      auto snap = [&](std::string id, double transport, bool playing, int64_t heartbeat) {
        Snapshot s;
        s.id = id;
        s.transportSeconds = transport;
        s.playing = playing;
        s.heartbeatMs = heartbeat;
        s.plan.version = 1;
        return s;
      };
      reg.publish(snap("x2", 10.0, true, 1000));
      reg.publish(snap("x1", 10.4, true, 1000));
      reg.publish(snap("other-project", 95.0, true, 1000));
      reg.publish(snap("stopped", 10.2, false, 1000));
      reg.publish(snap("stale", 10.1, true, -5000));
      reg.publish(snap("unknown", -1, true, 1000));
      auto g = reg.group("x2", 1000);
      require(g.size() == 2 && g[0].id == "x1" && g[1].id == "x2", "Only transport-aligned, alive, playing peers form a group");
      require(Registry::coordinator(g) == "x1", "Deterministic coordinator election");
      auto hash = Registry::configuration(g);
      auto moved = snap("x1", 10.4, true, 1000);
      moved.plan.version = 2;
      reg.publish(moved);
      require(Registry::configuration(reg.group("x2", 1000)) != hash, "Configuration changes with plan versions");
      // Extrapolated transport keeps peers aligned across heartbeat timing differences.
      reg.publish(snap("x2", 12.0, true, 3000));
      require(reg.group("x1", 3000).size() == 2, "Transport is extrapolated by heartbeat age");
      Command c;
      c.batch = reg.newBatch();
      c.basePlanVersion = 2;
      c.settings.gainDb = -1.5f;
      c.reasons = {"test"};
      reg.post("x1", c);
      reg.post("missing", c);
      auto got = reg.take("x1");
      require(got && got->settings.gainDb == -1.5f && got->basePlanVersion == 2 && !reg.take("x1"), "Commands are delivered once");
      require(!reg.take("missing"), "Commands to unknown instances are dropped");
      reg.remove("x1");
      require(reg.group("x2", 3000).size() == 1, "Removed instances leave the group");
    }
    // ---------------------------------------------------------------- DSP revision 5 measurements
    {
      std::mt19937 g5(5);
      std::normal_distribution<float> n5(0, .02f);
      // Mains hum with harmonics inside noise is recognised; a lone tone or a gated bass note is not.
      Analysis a;
      a.reset(48000, 1);
      std::vector<float> s(6 * 48000);
      for (size_t i = 0; i < s.size(); ++i) {
        const double t = double(i) / 48000;
        s[i] = n5(g5) + .03f * float(std::sin(2 * pi * 60 * t)) + .015f * float(std::sin(2 * pi * 120 * t)) +
               .01f * float(std::sin(2 * pi * 180 * t)) + .008f * float(std::sin(2 * pi * 240 * t));
      }
      a.add(s.data(), s.size());
      auto hum = a.get();
      require(hum.humHz == 60 && hum.humDb >= 10, "60 Hz hum with harmonics is detected");
      require(decideTrack(hum).settings.humHz == 60, "Detected hum enables the notch bank");
      a.reset(48000, 1);
      for (size_t i = 0; i < s.size(); ++i)
        s[i] = n5(g5) + .03f * float(std::sin(2 * pi * 60 * double(i) / 48000));
      a.add(s.data(), s.size());
      require(a.get().humHz == 0, "A lone 60 Hz tone without harmonics is not hum");
      a.reset(48000, 1);
      for (size_t i = 0; i < s.size(); ++i) {
        const double t = double(i) / 48000;
        const float note = (i / 24000) % 2 ? 1.f : 0.f; // gated every half second
        s[i] = n5(g5) + note * (.1f * float(std::sin(2 * pi * 60 * t)) + .05f * float(std::sin(2 * pi * 120 * t)) +
                                .03f * float(std::sin(2 * pi * 180 * t)));
      }
      a.add(s.data(), s.size());
      require(a.get().humHz == 0, "A gated bass note is not steady enough to be hum");
      // Clicks and flat tops.
      a.reset(48000, 1);
      for (size_t i = 0; i < 4 * 48000; ++i)
        s[i] = .1f * float(std::sin(2 * pi * 1000 * double(i) / 48000)) + (i % 24000 == 1000 ? .6f : 0.f);
      a.add(s.data(), 4 * 48000);
      auto clicks = a.get();
      require(clicks.clickRate > 1.5f && clicks.clickRate < 2.5f, "Impulsive discontinuities are counted per second");
      require(decideTrack(clicks).settings.declick, "Measured clicks enable repair");
      // Noise bursts (hi-hats, snares) are programme material, not clicks.
      a.reset(48000, 1);
      std::uniform_real_distribution<float> uniform(-1, 1);
      for (size_t i = 0; i < 4 * 48000; ++i)
        s[i] = i % 12000 < 1920 ? .2f * uniform(g5) * float(std::exp(-double(i % 12000) / 400)) : 0.f;
      a.add(s.data(), 4 * 48000);
      require(a.get().clickRate < .5f && !decideTrack(a.get()).settings.declick, "Noise bursts are not mistaken for clicks");
      Repair noisyRepair;
      noisyRepair.prepare(48000);
      noisyRepair.configure(true, 0);
      double changed = 0, total = 0;
      std::vector<float> delayed(4 * 48000, 0.f);
      for (size_t i = 0; i < 4 * 48000; ++i) {
        float l = s[i], r = s[i];
        noisyRepair.process(l, r);
        delayed[i] = l;
      }
      for (size_t i = 4800; i < 4 * 48000; ++i) {
        changed += std::abs(delayed[i] - s[i - 96]);
        total += std::abs(s[i - 96]);
      }
      require(changed < total * .01, "De-click leaves noise bursts essentially untouched");
      a.reset(48000, 1);
      for (size_t i = 0; i < 4 * 48000; ++i)
        s[i] = std::clamp(1.5f * float(std::sin(2 * pi * 1000 * double(i) / 48000)), -.9f, .9f);
      a.add(s.data(), 4 * 48000);
      auto clipped = a.get();
      require(clipped.clipRuns > 1000 && std::abs(clipped.clipLevel - .9f) < .01f, "Flat tops below full scale are detected");
      auto declipPlan = decideTrack(clipped);
      require(declipPlan.settings.clipLevel > .85f && declipPlan.settings.clipLevel < .9f, "Flat tops enable de-clipping below the measured level");
      // Decay after onsets and loudness range.
      a.reset(48000, 1);
      s.resize(12 * 48000);
      for (size_t i = 0; i < 12 * 48000; ++i)
        s[i] = (i % 24000 < 960 ? .3f : .0005f) * float(std::sin(2 * pi * 1000 * double(i) / 48000));
      a.add(s.data(), 12 * 48000);
      require(a.get().decayDb > 12, "Short bursts measure a fast decay (dry)");
      require(pulses.decayDb < 3, "Sustained bursts measure a slow decay");
      a.reset(48000, 2);
      s.resize(12 * 48000 * 2);
      for (size_t i = 0; i < 12 * 48000; ++i)
        s[2 * i] = s[2 * i + 1] = (i < 6 * 48000 ? .1f : .01f) * float(std::sin(2 * pi * 1000 * double(i) / 48000));
      a.add(s.data(), 12 * 48000);
      require(a.get().lra > 10 && a.get().lra < 30, "Two 20 dB apart halves give a wide loudness range");
      require(tone(48000, 2).lra < 1, "A steady tone has no loudness range");
      // Plosive-like low bursts on a mid-register tone.
      a.reset(48000, 1);
      s.resize(6 * 48000);
      for (size_t i = 0; i < s.size(); ++i) {
        const double t = double(i) / 48000;
        s[i] = .05f * float(std::sin(2 * pi * 1000 * t)) + (i % 24000 < 1920 ? .4f * float(std::sin(2 * pi * 60 * t)) : 0.f);
      }
      a.add(s.data(), s.size());
      auto pops = a.get();
      require(pops.plosiveRate > 1 && pops.plosiveRate < 3, "Low-band-only bursts are counted as plosives");
    }
    // ---------------------------------------------------------------- DSP revision 5 blocks
    {
      Repair repair;
      repair.prepare(48000);
      const int look = repair.latency();
      require(look == 96, "Repair lookahead is 2 ms");
      repair.configure(true, 0);
      std::vector<float> in(48000), out(48000);
      for (size_t i = 0; i < in.size(); ++i)
        in[i] = .3f * float(std::sin(2 * pi * 1000 * double(i) / 48000)) + (i % 12000 == 6000 ? .7f : 0.f);
      for (size_t i = 0; i < in.size(); ++i) {
        float l = in[i], r = in[i];
        repair.process(l, r);
        out[i] = l;
      }
      float maxDiffIn = 0, maxDiffOut = 0;
      for (size_t i = 4800; i < in.size(); ++i) {
        maxDiffIn = std::max(maxDiffIn, std::abs(in[i] - 2 * in[i - 1] + in[i - 2]));
        maxDiffOut = std::max(maxDiffOut, std::abs(out[i] - 2 * out[i - 1] + out[i - 2]));
      }
      require(maxDiffIn > 1 && maxDiffOut < .05f, "De-click removes impulsive discontinuities");
      for (size_t i = 2000; i < 5000; ++i)
        require(std::abs(out[i] - in[i - size_t(look)]) < 1.e-5f, "Clean audio passes the repair stage with exactly the lookahead delay");
      repair.prepare(48000);
      repair.configure(false, .795f);
      float peakOut = 0;
      for (size_t i = 0; i < in.size(); ++i) {
        float x = std::clamp(1.2f * float(std::sin(2 * pi * 1000 * double(i) / 48000)), -.8f, .8f), r = x;
        repair.process(x, r);
        if (i > 4800)
          peakOut = std::max(peakOut, std::abs(x));
      }
      require(peakOut > .85f && peakOut <= 2.f, "De-clip reconstructs peaks above the flat top, bounded");
      HumFilter humFilter;
      humFilter.prepare(48000);
      humFilter.configure(60);
      double e60 = 0, e1k = 0, e60in = 0, e1kin = 0;
      for (int i = 0; i < 96000; ++i) {
        float h = .1f * float(std::sin(2 * pi * 60 * i / 48000.)), hr = h;
        humFilter.process(h, hr);
        if (i >= 48000) {
          e60 += h * h;
          e60in += .01 * .5;
        }
      }
      HumFilter humFilter2;
      humFilter2.prepare(48000);
      humFilter2.configure(60);
      for (int i = 0; i < 96000; ++i) {
        float k = .1f * float(std::sin(2 * pi * 1000 * i / 48000.)), kr = k;
        humFilter2.process(k, kr);
        if (i >= 48000) {
          e1k += k * k;
          e1kin += .01 * .5;
        }
      }
      require(10 * std::log10(e60 / e60in) < -30 && std::abs(10 * std::log10(e1k / e1kin)) < .2,
              "Hum notches remove 60 Hz and leave 1 kHz untouched");
      TransientShaper shaper;
      shaper.prepare(48000);
      float maxGain = 0, lastGain = 0;
      for (int i = 0; i < 48000; ++i) {
        const float x = i < 4800 ? 0.f : .5f;
        lastGain = shaper.tick(x, 4);
        if (i >= 4800)
          maxGain = std::max(maxGain, lastGain);
      }
      require(maxGain > 1.3f && lastGain < 1.02f, "Transient shaper boosts the onset and settles afterwards");
      require(std::abs(saturate(.01f, 3) - .01f) < 1.e-4f && std::abs(saturate(.8f, 3)) < .8f && saturate(.8f, 3) > .5f,
              "Saturation is unity for small signals and bounded for large ones");
      require(softClip(.5f, .95f) == .5f && softClip(2.f, .95f) <= 1.f && softClip(-2.f, .95f) >= -1.f &&
                  softClip(1.f, .95f) < 1.f && softClip(1.f, .95f) > .95f,
              "Soft clip is transparent below its threshold and bounded above");
      Reverb reverb;
      reverb.prepare(48000);
      reverb.configure(1);
      double early = 0, late = 0;
      for (int i = 0; i < 4 * 48000; ++i) {
        float y = 0, other = 0;
        reverb.process(i == 0 ? 1.f : 0.f, i == 0 ? 1.f : 0.f, y, other);
        require(std::isfinite(y) && std::abs(y) < 4, "Reverb stays finite and bounded");
        if (i < 24000)
          early += y * y;
        else if (i >= 3 * 48000)
          late += y * y;
      }
      require(early > 0 && late < early * .01, "Reverb tail decays");
      TempoDelay delay;
      delay.prepare(48000);
      int firstNonZero = -1;
      for (int i = 0; i < 10000; ++i) {
        float wl = 0, wr = 0;
        delay.process(i == 0 ? 1.f : 0.f, i == 0 ? 1.f : 0.f, 100, .2f, wl, wr);
        if (firstNonZero < 0 && std::abs(wl) > .5f)
          firstNonZero = i;
      }
      require(std::abs(firstNonZero - 4800) <= 1, "Tempo delay repeats after the requested time");
      for (double hz : {40., 150., 500., 3000., 10000.}) {
        Multiband mb;
        mb.prepare(48000);
        mb.setCrossovers(200, 3000);
        mb.times(20, 150);
        double e = 0;
        for (int i = 0; i < 48000; i++) {
          float l2 = .1f * float(std::sin(2 * pi * hz * i / 48000)), r2 = l2;
          mb.process(l2, r2, 0, 1, 1, {1.f, 1.f, 1.f});
          if (i >= 24000)
            e += l2 * l2;
        }
        require(std::abs(10 * std::log10(e / 24000) + 23.0103) < .05, "Adaptive crossovers keep recombination flat");
      }
      Engine chain;
      chain.prepare(48000, false);
      require(chain.latency() == look + (std::max(16, int(std::round(48000 * limits::mouthLookaheadSeconds))) + 48) + Saturator::latencySamples, "Engine reports the repair and mouth-click lookaheads as latency");
    }
    // ---------------------------------------------------------------- rules 5
    {
      Features vocalPops = vocal;
      vocalPops.plosiveRate = 1.2f;
      auto vp = decideTrack(vocalPops);
      bool plosiveBand = false;
      for (size_t i = 0; i < 3; ++i)
        plosiveBand = plosiveBand || (vp.settings.dynamicHz[i] == 90 && vp.settings.dynamicDepth[i] > 0);
      require(plosiveBand, "Plosive rate adds a burst-triggered cut near 90 Hz");
      Features drums = synthetic(-20, -4, 18, flat(-30));
      drums.transientDensity = 4;
      drums.decayDb = 4;
      require(std::abs(decideTrack(drums).settings.transientAttack - 2.f) < .01f, "Slow-decaying percussive onsets receive attack gain");
      drums.decayDb = 15;
      require(decideTrack(drums).settings.transientAttack == 0, "Crisp percussive onsets are left alone");
      Features bass = synthetic(-20, -6, 10, flat(-100));
      bass.spectrum[1] = bass.spectrum[2] = -12;
      bass.levelSpread = 14;
      auto bp = decideTrack(bass);
      require(bp.settings.multibandOn && std::abs(bp.settings.lowBandRatio - 1.6f) < .01f, "Uneven low notes enable low-band stabilisation on a track");
      Features dark = synthetic(-20, -6, 12, flat(-30));
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) > 3500)
          dark.spectrum[b] = -70;
      dark.rms = -20;
      dark.noiseFloor = -80;
      auto dp = decideTrack(dark);
      require(dp.settings.saturationDb > 0 && dp.settings.saturationDb <= limits::maxSaturationDb, "Dark, clean sources receive bounded saturation");
      Features dryVoice = vocal;
      dryVoice.decayDb = 20;
      dryVoice.activity = .4f;
      auto rv = decideTrack(dryVoice, 120);
      require(rv.settings.space > 0 && rv.settings.space <= limits::maxSpace && rv.settings.duckDb == 8, "Dry, centred, sparse material receives a ducked room");
      require(std::abs(rv.settings.delayMs - 250) < .5f && rv.settings.delayMix > 0, "Sparse voice-like phrases at 120 BPM get an eighth-note delay");
      dryVoice.sideRatio = .3f;
      dryVoice.correlation = .5f;
      require(decideTrack(dryVoice, 120).settings.space == 0, "Wide material receives no added ambience");
      require(decideTrack(bass).settings.space == 0 && decideTrack(f).settings.saturationDb == 0, "Low-dominant material gets no room; a pure tone gets no saturation");
      Features wideRange = dynamicMix;
      wideRange.lra = 15;
      require(decideMaster(wideRange).settings.ratio <= 1.2f, "A wide loudness range caps master compression");
      Features valleys = denseMix;
      for (int b = 0; b < bands; ++b)
        if (std::abs(bandHz(b) - 150) < 20 || std::abs(bandHz(b) - 3500) < 500)
          valleys.spectrum[b] -= 12;
      valleys.crest = 12;
      auto mv = decideMaster(valleys);
      require(mv.settings.crossLow > 120 && mv.settings.crossLow < 200 && mv.settings.crossHigh > 2500 && mv.settings.crossHigh < 5000,
              "Master crossovers follow the spectral valleys");
      require(decideMaster(denseMix).settings.softClip && !decideMaster(dynamicMix).settings.softClip, "Soft clipping only for dense material");
      Features narrowMix = denseMix;
      narrowMix.sideRatio = .02f;
      narrowMix.correlation = .95f;
      narrowMix.flatness = .3f;
      require(traits(narrowMix).mixLike && decideMaster(narrowMix).settings.highWidth > 1, "Narrow, mono-compatible mixes are opened above 2 kHz");
      Features sections = dynamicMix;
      sections.crest = 11;
      sections.levelSpread = 14;
      sections.lra = 6;
      require(decideMaster(sections).settings.glueRatio > 1, "Section level variation with a moderate loudness range adds glue");
      // Verification gates for the new stages.
      Plan plan = decideTrack(vocal);
      plan.settings.saturationDb = 2;
      plan.settings.space = .1f;
      plan.settings.delayMix = .1f;
      plan.settings.highWidth = 1.1f;
      plan.settings.transientAttack = 3;
      plan.settings.declick = true;
      Features before = synthetic(-20, -6, 12, flat(-30), .05f, .9f), after = before;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) > 3500)
          after.spectrum[b] += 3; // brighter
      after.correlation = .78f;
      after.crest = 19;
      after.clickRate = 2;
      auto v = verify(plan, before, after, false);
      require(v.adjusted && v.plan.settings.saturationDb == 1 && v.plan.settings.space == .05f && v.plan.settings.delayMix == .05f &&
                  v.plan.settings.highWidth == 1 && v.plan.settings.transientAttack == 1.5f && !v.plan.settings.declick,
              "Gates attenuate saturation, ambience, widening, shaping and disable misfiring repair");
      Features hot = after;
      hot.truePeak = -.8f;
      auto risk = verify(decideMaster(denseMix), before, hot, true, 1, 3);
      bool warned = false;
      for (auto &n : risk.notes)
        warned = warned || n.find("Encoded-peak risk") != std::string::npos;
      require(warned, "Master verification reports encoded-peak risk");
    }
    Engine bad;
    bad.prepare(48000, false);
    float l = std::numeric_limits<float>::quiet_NaN(), r = std::numeric_limits<float>::infinity();
    bad.process(l, r);
    require(std::isfinite(l) && std::isfinite(r), "Non-finite input recovery");
    for (double hz : {40., 120., 500., 4000., 10000.}) {
      Multiband mb;
      mb.prepare(48000);
      mb.times(20, 150);
      double e = 0;
      for (int i = 0; i < 48000; i++) {
        float l2 = .1f * float(std::sin(2 * pi * hz * i / 48000)), r2 = l2;
        mb.process(l2, r2, 0, 1, 1, {1.f, 1.f, 1.f});
        if (i >= 24000)
          e += l2 * l2;
      }
      require(std::abs(10 * std::log10(e / 24000) + 23.0103) < .05, "Multiband recombination flatness");
    }
    // ---------------------------------------------------------------- rules 6: control layer
    {
      // The field table: unique ids, every group listed, set/get round trip within range.
      const auto &table = fields();
      for (size_t i = 0; i < table.size(); ++i) {
        for (size_t j = i + 1; j < table.size(); ++j)
          require(std::string(table[i].id) != table[j].id, "Field ids are unique");
        bool known = false;
        for (auto *g : groups())
          known = known || std::string(g) == table[i].group;
        require(known, "Every field belongs to a listed module group");
        Settings s;
        table[i].set(s, table[i].hi + 100);
        require(table[i].get(s) <= table[i].hi + 1.e-4f && table[i].get(s) >= table[i].lo - 1.e-4f, "Field setters clamp to the documented range");
        require(fieldIndex(table[i].id) == int(i), "Field lookup by id");
      }
      require(fieldIndex("nonsense") < 0, "Unknown field id is rejected");
      // Neutral controls leave both products' plans untouched, byte for byte.
      Features dynamicMix = synthetic(-18, -2, 14, flat(-30), .1f, .9f);
      dynamicMix.levelSpread = 14;
      dynamicMix.lra = 9;
      Features vocal = synthetic(-20, -8, 11, flat(-40), 0, 1);
      for (int b = 0; b < bands; ++b)
        vocal.spectrum[size_t(b)] = bandHz(b) > 250 && bandHz(b) < 3000 ? -30.f : (bandHz(b) >= 5000 && bandHz(b) < 9500 ? -33.f : -60.f);
      vocal.centroid = 900;
      vocal.flatness = .02f;
      vocal.activity = .5f;
      Plan mp = decideMaster(dynamicMix), tp = decideTrack(vocal);
      Controls neutral;
      const Settings neutralMaster = applyControls(mp.settings, neutral, dynamicMix, true);
      const Settings neutralTrack = applyControls(tp.settings, neutral, vocal, false);
      require(std::memcmp(&neutralMaster, &mp.settings, sizeof(Settings)) == 0,
              "Neutral controls reproduce the master plan exactly");
      require(std::memcmp(&neutralTrack, &tp.settings, sizeof(Settings)) == 0,
              "Neutral controls reproduce the track plan exactly");
      // Intensity scales every corrective amount and is bounded.
      Controls off;
      off.intensity = 0;
      auto zero = applyControls(tp.settings, off, vocal, false);
      require(zero.ratio == 1 && zero.deess == 0 && zero.bodyDb == 0 && zero.highDb == 0 && zero.hpf == 20,
              "Intensity 0 removes the corrective amounts");
      require(zero.gainDb == tp.settings.gainDb, "Intensity leaves the level decision alone");
      Controls twice;
      twice.intensity = 2;
      auto doubled = applyControls(mp.settings, twice, dynamicMix, true);
      require(doubled.ratio >= mp.settings.ratio && doubled.ratio <= 6 && std::abs(doubled.lowDb) <= 6, "Intensity 2 doubles within the field ranges");
      // Mixer macros.
      Controls mix;
      mix.focus = 1;
      mix.punch = 1;
      mix.warmth = 1;
      mix.width = -1;
      mix.air = .5f;
      mix.reverb = 1;
      mix.delay = 1;
      mix.inputDb = 2;
      mix.outputDb = -3;
      auto m = applyControls(tp.settings, mix, vocal, false);
      require(std::abs(m.presenceDb - (tp.settings.presenceDb + 3)) < 1.e-4f, "Focus adds 3 dB of presence");
      require(std::abs(m.transientAttack - (tp.settings.transientAttack + 4)) < 1.e-4f && m.attack > tp.settings.attack, "Punch adds attack emphasis and slows the attack");
      require(std::abs(m.lowDb - (tp.settings.lowDb + 3)) < 1.e-4f && m.saturationDb >= 2, "Warmth adds a low shelf and harmonics");
      require(std::abs(m.width - tp.settings.width * .5f) < 1.e-4f, "Width -1 halves the image");
      require(std::abs(m.airDb - (tp.settings.airDb + 2)) < 1.e-4f, "Air 0.5 adds 2 dB at 12 kHz");
      require(m.space > tp.settings.space && m.space <= limits::maxManualSpace && m.delayMix > 0 && m.delayMs > 0, "Room and delay controls add bounded ambience");
      require(std::abs(m.gainDb - (tp.settings.gainDb + 2)) < 1.e-4f && m.outputDb == -3, "Input and output trims");
      // Master macros.
      Controls mast;
      mast.loud = 6;
      mast.calm = 1;
      mast.dynamics = 1;
      mast.lowComp = 0;
      mast.monoBass = int(Tri::Off);
      mast.limiter = false;
      mast.truePeak = false;
      mast.thick = 1;
      mast.mid = -2;
      mast.midHz = 1500;
      mast.outputDb = 5;
      auto g = applyControls(mp.settings, mast, dynamicMix, true);
      require(std::abs(g.gainDb - (mp.settings.gainDb + 6)) < 1.e-4f, "Loud adds limiter drive");
      require(g.dynamicDepth[3] >= 6 - 1.e-4f, "Calm reaches 6 dB of harshness control");
      require(g.ratio > mp.settings.ratio && g.threshold < 0, "Dynamics +1 firms the compression");
      require(g.bandRatio[0] == 0 && g.bandRatio[1] == 1, "Per-band amounts map to the multiband stage");
      require(!g.lowMono && !g.limiterOn && !g.truePeak, "Mono bass, limiter and true-peak switches");
      require(std::abs(g.saturationDb - (mp.settings.saturationDb + 3)) < 1.e-4f, "Thick adds 3 dB of harmonics");
      require(g.midDb == mp.settings.midDb - 2 && g.midHz == 1500, "Mid tone control uses its own bell");
      require(g.outputDb == 0, "Master output trim never exceeds 0 dB");
      // Styles alter constrained targets.
      Context warm, dynamic, loud, transparent, wide;
      warm.style = Style::Warm;
      dynamic.style = Style::Dynamic;
      loud.style = Style::Loud;
      transparent.style = Style::Transparent;
      wide.style = Style::Wide;
      require(decideMaster(dynamicMix, warm).settings.lowDb > mp.settings.lowDb && decideMaster(dynamicMix, warm).settings.saturationDb > mp.settings.saturationDb, "Warm adds low shelf and harmonics");
      require(decideMaster(dynamicMix, dynamic).settings.ratio <= 1.15f && decideMaster(dynamicMix, dynamic).settings.glueRatio == 1, "Dynamic caps compression and removes glue");
      require(std::abs(loudnessGoal(dynamicMix, loud).lufs - (loudnessGoal(dynamicMix).lufs + 2)) < .01f && decideMaster(dynamicMix, loud).settings.softClip, "Loud raises the goal 2 LU and enables soft clipping");
      require(decideMaster(dynamicMix, transparent).settings.saturationDb == 0 && decideMaster(dynamicMix, transparent).settings.ratio <= 1.2f, "Transparent removes harmonics and limits compression");
      require(decideMaster(dynamicMix, wide).settings.highWidth > mp.settings.highWidth, "Wide opens the image when correlation allows");
      // Delivery profiles replace the derived goal within the quality limits.
      Context classical, custom, club;
      classical.profile = Profile::Classical;
      custom.profile = Profile::Custom;
      custom.customLufs = -10;
      custom.customCeiling = -.5f;
      club.profile = Profile::Club;
      auto cl = decideMaster(dynamicMix, classical);
      require(cl.settings.target == -23 && cl.settings.ceiling == -3 && cl.settings.ratio == 1 && cl.settings.saturationDb == 0, "Classical profile: -23 LUFS, -3 dBTP, no compression");
      auto cu = decideMaster(dynamicMix, custom);
      require(cu.settings.target == -10 && cu.settings.ceiling == -.5f, "Custom targets are honoured");
      Features quiet = synthetic(-30, -14, 14, flat(-40), .1f, .9f);
      quiet.noiseFloor = -52;
      require(decideMaster(quiet, club).settings.target == -22, "Club profile is still bounded by the 8 dB increase limit");
      // Roles replace the inferred hypothesis, not the measurements.
      Features toneF = tone(48000, 2);
      require(!traits(toneF).lowDominant && traitsWithRole(toneF, Role::Bass).lowDominant, "Role Bass declares a low foundation");
      Context bassRole;
      bassRole.role = Role::Bass;
      require(decideTrack(toneF).settings.hpf > 20 && decideTrack(toneF, bassRole).settings.hpf == 20, "A declared bass keeps its low end");
      require(decideTrack(toneF, bassRole).reasons.front().find("Role set to Bass") != std::string::npos, "Role choices are explained");
      // Reference matching is bounded and conservative.
      Context refCtx;
      refCtx.reference.valid = true;
      refCtx.reference.name = "Ref";
      refCtx.reference.lufs = -9;
      refCtx.reference.spectrum = dynamicMix.spectrum;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) >= 6000)
          refCtx.reference.spectrum[size_t(b)] += 10;
      auto rp = decideMaster(dynamicMix, refCtx);
      require(rp.settings.highDb > mp.settings.highDb && rp.settings.highDb - mp.settings.highDb <= limits::maxReferenceMatchDb + 1.e-4f, "A brighter reference raises the treble by a bounded amount");
      require(rp.settings.target <= -9 + 1.e-3f && rp.settings.target <= dynamicMix.lufs + 20 + 1.e-3f && rp.settings.target > dynamicMix.lufs, "Reference loudness follows within the increase limit");
      bool explained = false;
      for (auto &r : rp.reasons)
        explained = explained || r.find("Matched the tonal balance of Ref") != std::string::npos;
      require(explained, "Reference matching is explained");
      // Manual fields and module locks.
      Manual man;
      const int gainIndex = fieldIndex("gainDb");
      fields()[size_t(gainIndex)].set(man.values, 3);
      man.hold(gainIndex, true);
      require(applyManual(mp.settings, man).gainDb == 3 && applyManual(mp.settings, man).ratio == mp.settings.ratio, "A held field overrides only itself");
      lockGroup(man, mp.settings, "eq", true);
      require(groupLocked(man, "eq") && !groupLocked(man, "compressor"), "Locking a module holds all of its fields");
      Settings changed = mp.settings;
      changed.highDb = 5;
      require(applyManual(changed, man).highDb == mp.settings.highDb, "A locked module ignores new automatic values");
      lockGroup(man, mp.settings, "eq", false);
      require(!groupLocked(man, "eq") && applyManual(changed, man).highDb == 5, "Unlocking releases the module");
      // Harshness detection feeds the calm band.
      Features harsh = synthetic(-16, -2, 10, flat(-30), .1f, .9f);
      for (int b = 0; b < bands; ++b)
        if (std::abs(bandHz(b) - 3500) < 400)
          harsh.spectrum[size_t(b)] = -18;
      const Harshness h = harshness(harsh);
      require(h.excessDb >= 6 && h.hz > 2500 && h.hz < 5000, "Harshness is located");
      require(decideMaster(harsh).settings.dynamicDepth[3] > 0 && decideMaster(harsh).settings.dynamicHz[3] == h.hz, "The calm band acts automatically on clear harshness");
      // DSP revision 6 stages: DC filter, presence / body / air bands, per-band multiband amounts.
      {
        Engine e;
        e.prepare(48000, false);
        Settings s;
        s.dcFilter = true;
        e.settle(s);
        float l = 0, r = 0;
        for (int i = 0; i < 96000; ++i) {
          l = r = .5f;
          e.process(l, r);
        }
        require(std::abs(l) < .02f, "DC filter removes a constant offset");
        auto level = [&](float hz, const Settings &cfg) {
          Engine en;
          en.prepare(48000, false);
          en.settle(cfg);
          double energy = 0;
          for (int i = 0; i < 48000; ++i) {
            float a = .1f * float(std::sin(2 * pi * hz * i / 48000)), b2 = a;
            en.process(a, b2);
            if (i >= 24000)
              energy += a * a;
          }
          return 10 * std::log10(energy / 24000);
        };
        Settings pres;
        pres.presenceDb = 6;
        require(std::abs(level(3000, pres) - level(3000, Settings{}) - 6) < .5 && std::abs(level(300, pres) - level(300, Settings{})) < .3, "Presence bell at 3 kHz");
        Settings air;
        air.airDb = 4;
        require(level(16000, air) - level(16000, Settings{}) > 2.5 && std::abs(level(1000, air) - level(1000, Settings{})) < .3, "Air shelf at 12 kHz");
        Settings body;
        body.bodyDb = -4;
        body.bodyHz = 250;
        require(level(250, body) - level(250, Settings{}) < -3.5 && std::abs(level(4000, body) - level(4000, Settings{})) < .3, "Body bell at its frequency");
        require(std::abs(eqResponseDb(Settings{}, 1000, 48000)) < .05 && eqResponseDb(pres, 3000, 48000) > 5.5, "Static EQ response for the planned curve");
        Multiband mb;
        mb.prepare(48000);
        mb.times(5, 50);
        double full = 0, exempt = 0;
        for (int i = 0; i < 48000; ++i) {
          float a = .9f * float(std::sin(2 * pi * 60 * i / 48000)), b2 = a, c = a, d = a;
          mb.process(a, b2, -30, 4, 4, {1.f, 1.f, 1.f});
          if (i >= 24000)
            full += a * a;
          (void)c;
          (void)d;
        }
        Multiband mb2;
        mb2.prepare(48000);
        mb2.times(5, 50);
        for (int i = 0; i < 48000; ++i) {
          float a = .9f * float(std::sin(2 * pi * 60 * i / 48000)), b2 = a;
          mb2.process(a, b2, -30, 4, 4, {0.f, 1.f, 1.f});
          if (i >= 24000)
            exempt += a * a;
        }
        require(10 * std::log10(exempt / full) > 6, "A per-band amount of 0 exempts that band from compression");
      }
    }
    {
      // Rules 10 / DSP 10: rescue of a careless first mix.
      std::array<float, bands> voice = flat(-80);
      for (int b = 0; b < bands; ++b)
        voice[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features v = synthetic(-24, -6, 13, voice, .01f, .98f);
      v.activity = .7f;
      v.transientDensity = 1.5f;
      v.flatness = .1f;
      require(traits(v).vocalLike >= .6f, "The rescue fixture is voice-like");
      const Plan base = decideTrack(v);
      require(base.settings.pan == 0 && base.settings.sustainDb == 0 && base.settings.presenceDb == 0, "A balanced, dry, clear voice gets no rescue stage");
      // Left / right balance.
      Features lop = v;
      lop.balanceDb = 6;
      lop.sideRatio = .11f; // what a 6 dB tilt of one source measures
      lop.correlation = 1;
      require(traits(lop).centred && traits(lop).vocalLike >= .6f, "A lopsided single source is still a centred voice");
      const Plan lp = decideTrack(lop);
      require(std::abs(lp.settings.pan - (1 - gain(-6))) < 1.e-3f && lp.settings.gainDb > base.settings.gainDb, "A 6 dB louder left channel is turned down 6 dB and the level restored");
      lop.balanceDb = -6;
      require(decideTrack(lop).settings.pan < -.49f, "A louder right channel is corrected the other way");
      Features oneSide = v;
      oneSide.balanceDb = 60;
      oneSide.sideRatio = 1;
      oneSide.correlation = 0;
      require(decideTrack(oneSide).settings.width == 0, "A recording on one channel only is placed in the centre");
      Features wideTilt = synthetic(-22, -6, 12, flat(-30), .5f, .3f);
      wideTilt.balanceDb = 5;
      wideTilt.activity = .5f; // an instrument, not a full mix
      const Plan wt = decideTrack(wideTilt);
      require(wt.settings.pan > 0 && wt.settings.pan < 1 - gain(-3), "True stereo material has a tilt levelled by half at most");
      Features leaning = synthetic(-18, -3, 12, flat(-30), .2f, .7f);
      leaning.balanceDb = -2.5f;
      require(decideMaster(leaning).settings.pan < -.2f && decideMaster(synthetic(-18, -3, 12, flat(-30), .2f, .7f)).settings.pan == 0, "A leaning mix is centred on the master; a balanced one is untouched");
      {
        Engine e;
        e.prepare(48000, false);
        Settings st;
        st.pan = 1 - gain(-6);
        e.set(st);
        double l2 = 0, r2 = 0;
        for (int i = 0; i < 96000; ++i) {
          float l = .2f * float(std::sin(2 * pi * 440 * i / 48000)), r = .5f * l;
          e.process(l, r);
          if (i >= 48000) {
            l2 += double(l) * l;
            r2 += double(r) * r;
          }
        }
        require(std::abs(10 * std::log10(l2 / r2)) < .3, "The balance correction levels the channels in the engine");
      }
      // Muffled voice.
      Features dull = v;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) >= 2000)
          dull.spectrum[size_t(b)] -= 9;
      const Plan dp = decideTrack(dull);
      require(dp.settings.presenceDb > 1 && dp.settings.presenceDb <= 6 && dp.settings.highDb > 0, "A muffled voice gets bounded presence and treble back");
      Features brighter = dull;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) >= 3500)
          brighter.spectrum[size_t(b)] += 2.5f;
      require(!verify(dp, dull, brighter, false).adjusted, "Verification accepts the brightening a treble correction intends");
      // Recorded room / echo: measurement, rule and stage.
      auto burstTail = [](double rt60) {
        Analysis a;
        a.reset(48000, 1);
        std::vector<float> s(20 * 48000);
        double env = 0;
        const double fall = rt60 > 0 ? std::pow(10., -3. / (rt60 * 48000)) : 0;
        for (size_t i = 0; i < s.size(); ++i) {
          const bool on = i % 48000 < 19200;
          env = on ? 1 : env * fall;
          s[i] = float(.3 * env * std::sin(2 * pi * 440 * double(i) / 48000));
        }
        a.add(s.data(), s.size());
        return a.get().tailMs;
      };
      const float dryTail = burstTail(0), wetTail = burstTail(1.2);
      require(dryTail > 0 && dryTail <= 50, "A dry source measures a short tail");
      require(wetTail > 220 && wetTail < 420, "A 1.2 s room measures about 300 ms for 15 dB of decay");
      Features wet = v;
      wet.tailMs = 330;
      wet.decayDb = 20;
      wet.activity = .4f;
      const Plan wp = decideTrack(wet, 120);
      require(wp.settings.sustainDb <= -6 && wp.settings.sustainDb >= -limits::maxSustainCutDb && wp.settings.space == 0 && wp.settings.delayMix == 0,
              "A washy voice has its tails reduced and receives no added room or delay");
      {
        auto tailEnergy = [](float sustain) {
          Engine e;
          e.prepare(48000, false);
          Settings st;
          st.sustainDb = sustain;
          e.set(st);
          double held = 0, tail = 0;
          double env = 0;
          const double fall = std::pow(10., -3. / (1.2 * 48000));
          for (int i = 0; i < 4 * 48000; ++i) {
            const bool on = i % 48000 < 19200;
            env = on ? 1 : env * fall;
            float l = float(.3 * env * std::sin(2 * pi * 440 * double(i) / 48000)), r = l;
            e.process(l, r);
            if (i >= 48000 && on && i % 48000 > 9600)
              held += double(l) * l;
            if (i >= 48000 && i % 48000 > 19200 + 7200) // from 150 ms after the note
              tail += double(l) * l;
          }
          return std::pair<double, double>(held, tail);
        };
        const auto off = tailEnergy(0), on = tailEnergy(-8);
        require(std::abs(10 * std::log10(on.first / off.first)) < .5, "Tail reduction leaves the held note alone");
        require(10 * std::log10(on.second / off.second) < -3, "Tail reduction turns the ringing after the note down");
      }
      // Levels: a very quiet track and a very quiet mix are brought all the way up.
      Features faint = synthetic(-46, -30, 14, voice, .01f, .98f);
      faint.activity = .7f;
      faint.transientDensity = 1.5f;
      require(decideTrack(faint).settings.gainDb > 20 && decideTrack(faint).settings.gainDb <= limits::maxGainDb, "A track recorded 26 dB too quiet is brought up by more than 20 dB");
      Features loudTrack = synthetic(-4, 0, 6, flat(-20));
      require(decideTrack(loudTrack).settings.gainDb < -12, "A track recorded far too hot is brought down by more than 12 dB");
      // Closed loop on the master goal.
      Features mixF = synthetic(-22, -6, 14, flat(-30), .2f, .7f);
      Plan mplan = decideMaster(mixF);
      Features out = mixF;
      out.lufs = mplan.settings.target - 2;
      out.truePeak = -3;
      const auto up = verify(mplan, mixF, out, true, .5f, 4);
      require(up.adjusted && std::abs(up.plan.settings.gainDb - (mplan.settings.gainDb + 2)) < 1.e-3f, "A measured shortfall against the goal is made up while the limiter has room");
      const auto full = verify(mplan, mixF, out, true, 4, 4);
      require(std::abs(full.plan.settings.gainDb - mplan.settings.gainDb) < 1.e-3f, "No drive is added once the limiter budget is used");
      out.lufs = mplan.settings.target + 1.5f;
      require(verify(mplan, mixF, out, true, .5f, 4).plan.settings.gainDb < mplan.settings.gainDb - 1, "An overshoot of the goal is taken back");
      // The lead is never a bass or a drum kit.
      Features kit = synthetic(-20, -4, 17, flat(-30), .1f, .8f);
      kit.transientDensity = 3.5f;
      require(leadScore(kit) == 0, "Dense onsets are never inferred as the lead voice");
    }
    {
      // DSP revision 11: live interplay stages (the levels of the other tracks are handed in).
      auto run = [](Settings st, float voice, float kick, float music, bool present, double hz, float amp) {
        Engine e;
        e.prepare(48000, false);
        e.set(st);
        double sum = 0;
        for (int i = 0; i < 6 * 48000; ++i) {
          if (i % 64 == 0)
            e.live(voice, kick, music, present);
          float l = amp * float(std::sin(2 * pi * hz * i / 48000)), r = l;
          e.process(l, r);
          if (i >= 5 * 48000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 48000);
      };
      Settings pad;
      pad.voiceDuckDb = 2.5f;
      const double quiet = run(pad, 0, 0, 0, true, 2500, .1f), sung = run(pad, .1f, 0, 0, true, 2500, .1f);
      require(sung - quiet < -2 && sung - quiet > -3, "A playing lead voice dips the 2.5 kHz range of an accompanying track by the set depth");
      require(std::abs(run(pad, .1f, 0, 0, true, 200, .1f) - run(pad, 0, 0, 0, true, 200, .1f)) < .4, "The dip leaves the low mids alone");
      require(std::abs(run(pad, .1f, 0, 0, false, 2500, .1f) - quiet) < .05, "Without a co-playing track nothing moves");
      Settings bass;
      bass.kickDuckDb = 3;
      const double free = run(bass, 0, 0, 0, true, 60, .2f), hit = run(bass, 0, .2f, 0, true, 60, .2f);
      require(hit - free < -2 && hit - free > -3.5, "A drum hit steps the bass's low end aside by the set depth");
      require(std::abs(run(bass, 0, .2f, 0, true, 2000, .2f) - run(bass, 0, 0, 0, true, 2000, .2f)) < .2, "The kick dip leaves the upper range alone");
      // The voice follows the music: settle on one balance, then the music grows by 8 dB.
      Engine e;
      e.prepare(48000, false);
      Settings lead;
      lead.leadRideDb = 3;
      e.set(lead);
      double before = 0, after = 0;
      for (int i = 0; i < 30 * 48000; ++i) {
        const bool loud = i >= 12 * 48000;
        if (i % 64 == 0)
          e.live(0, 0, loud ? .0063f : .001f, true);
        float l = .1f * float(std::sin(2 * pi * 440 * i / 48000)), r = l;
        e.process(l, r);
        if (i >= 10 * 48000 && i < 12 * 48000)
          before += double(l) * l;
        if (i >= 20 * 48000 && i < 22 * 48000)
          after += double(l) * l;
      }
      const double lift = 10 * std::log10(after / before);
      require(lift > 1.5 && lift <= 3.2, "The lead voice is lifted, inside its range, when the music grows against it");
      // Rules: every track declares what it is and its deepest live effect.
      std::array<float, bands> voice = flat(-80);
      for (int b = 0; b < bands; ++b)
        voice[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features v = synthetic(-24, -6, 13, voice, .01f, .98f);
      v.activity = .7f;
      v.transientDensity = 1.5f;
      v.flatness = .1f;
      const Settings vs = decideTrack(v).settings;
      require(vs.liveKind == 1 && vs.leadRideDb == 3 && vs.voiceDuckDb == 0 && vs.kickDuckDb == 0, "A lead voice rides against the music and is never ducked");
      Features general = synthetic(-22, -6, 12, flat(-30), .2f, .6f);
      general.activity = .5f;
      const Settings gs = decideTrack(general).settings;
      require(gs.liveKind == 0 && gs.voiceDuckDb == 2.5f && gs.leadRideDb == 0, "An accompanying track makes room for the voice");
    }
    {
      // Mouth-click remover: a 1.5 ms tick on top of a sung note goes, a 30 ms consonant stays, the note is untouched.
      MouthDeclick m;
      m.prepare(48000);
      m.configure(true);
      const int look = m.latency(), total = 4 * 48000;
      std::vector<float> note(static_cast<size_t>(total), 0.f), extra(static_cast<size_t>(total), 0.f);
      for (int i = 0; i < total; ++i)
        note[size_t(i)] = .2f * float(std::sin(2 * pi * 330 * i / 48000));
      auto burst = [&](int at, int length) {
        for (int i = 0; i < length; ++i)
          extra[size_t(at + i)] = .08f * float(std::sin(2 * pi * 6000 * i / 48000)) * float(.5 - .5 * std::cos(2 * pi * i / double(length - 1)));
      };
      const int tickAt[3] = {48000, 72000, 96000}, consonantAt = 144000;
      for (int t : tickAt)
        burst(t, 72);
      burst(consonantAt, 1440);
      double tickIn = 0, tickOut = 0, longIn = 0, longOut = 0, clean = 0, cleanRef = 0;
      for (int i = 0; i < total; ++i) {
        float l = note[size_t(i)] + extra[size_t(i)], r = l;
        m.process(l, r);
        const int src = i - look;
        if (src < 0)
          continue;
        const double rest = l - note[size_t(src)], in = extra[size_t(src)];
        bool inTick = false;
        for (int t : tickAt)
          inTick = inTick || (src >= t - 48 && src < t + 120);
        if (inTick) {
          tickIn += in * in;
          tickOut += rest * rest;
        } else if (src >= consonantAt && src < consonantAt + 1440) {
          longIn += in * in;
          longOut += rest * rest;
        } else if (src > 4800) {
          clean += rest * rest;
          cleanRef += double(note[size_t(src)]) * note[size_t(src)];
        }
      }
      require(10 * std::log10(tickOut / tickIn) < -9, "Ticks of 1.5 ms on a sung note are turned down by more than 9 dB");
      require(std::abs(10 * std::log10(longOut / longIn)) < 1, "A 30 ms consonant passes the click remover");
      require(10 * std::log10(std::max(1.e-20, clean) / cleanRef) < -50, "The note around the ticks is untouched");
      require(m.count() >= 6 && m.count() <= 8, "The three ticks per channel were removed and next to nothing else");
      const uint64_t removedSoFar = m.count();
      m.configure(false);
      float l = .3f, r = .3f;
      for (int i = 0; i < 2000; ++i) {
        l = r = (i == 1000 ? .5f : 0.f);
        m.process(l, r);
      }
      require(m.count() == removedSoFar, "Switched off, the click remover only delays");
    }
    {
      // Rules 12: what a track is, from its name.
      require(partFromName("Lead Vox") == Part::LeadVocal && partFromName("VOCAL_02") == Part::LeadVocal && partFromName("Lead") == Part::LeadVocal,
              "Lead voices are recognised by name");
      require(partFromName("BGV L") == Part::BackingVocal && partFromName("Backing Vocals") == Part::BackingVocal && partFromName("Vox Double") == Part::BackingVocal &&
              partFromName("Harmony 3") == Part::BackingVocal, "Backing voices are recognised by name");
      require(partFromName("Kick In") == Part::Kick && partFromName("Bass Drum") == Part::Kick && partFromName("SN top") == Part::Snare &&
              partFromName("OH L") == Part::Cymbals && partFromName("Drums") == Part::Drums && partFromName("Tabla") == Part::Percussion,
              "Drum and percussion tracks are recognised by name");
      require(partFromName("Bass DI") == Part::Bass && partFromName("808") == Part::Bass && partFromName("Lead Guitar") == Part::Guitar &&
              partFromName("Ac Gtr 2") == Part::Guitar && partFromName("Main Piano") == Part::Keys && partFromName("Strings") == Part::Strings &&
              partFromName("FX Riser") == Part::Effects, "Instruments are recognised by name");
      require(partFromName("Instrumental") == Part::FullMix && partFromName("Backing Track") == Part::FullMix && partFromName("This track") == Part::Unknown &&
              partFromName("Audio 7") == Part::Unknown && partFromName("") == Part::Unknown && partFromName("Other") == Part::Unknown,
              "Neutral names decide nothing");
      // A name is only believed when the audio allows it.
      std::array<float, bands> lowSpec = flat(-100), brightSpec = flat(-100), voiceSpec = flat(-80);
      lowSpec[1] = lowSpec[2] = lowSpec[3] = -12;
      for (int b = 0; b < bands; ++b) {
        brightSpec[size_t(b)] = bandHz(b) > 2000 ? -20.f : -70.f;
        voiceSpec[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      }
      Features lowF = synthetic(-20, -6, 10, lowSpec), brightF = synthetic(-20, -6, 10, brightSpec);
      require(nameFits(Part::Bass, lowF) && !nameFits(Part::Bass, brightF), "A track named Bass must carry low end to be treated as a bass");
      Context named;
      named.trackName = "Bass";
      require(decideTrack(lowF, named).settings.liveKind == 2 && decideTrack(brightF, named).settings.liveKind != 2,
              "The name sets the role only when the measurements agree");
      Features keysF = synthetic(-18, -4, 12, flat(-35), .01f, 1);
      Context asVoice;
      asVoice.trackName = "Lead Vocal";
      const Plan namedVoice = decideTrack(keysF, asVoice);
      require(namedVoice.settings.liveKind == 1 && namedVoice.settings.livePriority == 4 && namedVoice.settings.unmaskDb == 0,
              "A track named as the lead voice is treated as the lead and never dips for others");
      const Settings padS = decideTrack(keysF).settings;
      require(padS.livePriority == 1 && padS.unmaskDb == 3, "An accompanying track yields up to 3 dB per band");
      require(decideTrack(lowF).settings.livePriority == 2 && decideTrack(lowF).settings.unmaskDb == 2.5f, "A bass yields to drums and voice only");
      // The level model: every part has a place relative to the lead.
      Features voiceF = synthetic(-24, -6, 13, voiceSpec, .01f, .98f);
      voiceF.activity = .7f;
      voiceF.transientDensity = 1.5f;
      voiceF.flatness = .1f;
      Features kitF = synthetic(-18, -3, 16, flat(-32), .1f, .8f);
      kitF.transientDensity = 4;
      std::vector<SessionTrack> song = {{"a", "Lead Vox", voiceF, decideTrack(voiceF, asVoice)},
                                        {"b", "Piano", keysF, decideTrack(keysF)},
                                        {"c", "Bass", lowF, decideTrack(lowF, named)},
                                        {"d", "Drums", kitF, decideTrack(kitF)},
                                        {"e", "BGV", voiceF, decideTrack(voiceF)}};
      const auto placed = balanceSession(song);
      auto level = [&](size_t i) { return song[i].features.lufs + placed[i].settings.gainDb; };
      const float anchor = level(0);
      require(std::abs((level(1) - anchor) + 8) <= 2.01f, "Keys are placed about 8 dB under the lead voice");
      require(std::abs((level(2) - anchor) + 4.5f) <= 2.01f, "The bass is placed about 4.5 dB under the lead voice");
      require(std::abs((level(3) - anchor) + 3) <= 2.01f, "The drums are placed about 3 dB under the lead voice");
      require(std::abs((level(4) - anchor) + 7) <= 2.01f, "A second voice is a backing voice, about 7 dB under the lead");
      require(!placed[1].reasons.empty() && placed[1].reasons[0].find("keys") != std::string::npos, "Each move is explained by the part");
      for (size_t i = 0; i < song.size(); ++i)
        require(song[i].features.truePeak + placed[i].settings.gainDb <= -limits::trackHeadroomDb + .01f || placed[i].settings.gainDb <= song[i].plan.settings.gainDb,
                "No track is lifted past its peak headroom");
      // Without a lead the relations still hold between the instruments.
      std::vector<SessionTrack> band = {song[1], song[2], song[3]};
      const auto rel = balanceSession(band);
      auto lv = [&](size_t i) { return band[i].features.lufs + rel[i].settings.gainDb; };
      require(lv(2) > lv(0) + 1 && lv(1) > lv(0) && std::abs(lv(2) - lv(1)) < 5.6f, "Without a voice drums and bass still sit above the keys and near each other");
      // A track already in its place is left alone.
      std::vector<SessionTrack> fine = {song[0], song[2]};
      fine[1].plan.settings.gainDb = (anchor - 4.5f) - lowF.lufs;
      const float untouched = fine[1].plan.settings.gainDb;
      const auto kept = balanceSession(fine);
      require(std::abs(kept[1].settings.gainDb - untouched) < 3.01f && kept[1].settings.gainDb <= untouched + .01f, "A part inside its range is only moved for bus headroom");
    }
    {
      // DSP revision 12: the live link carries ten band levels and a priority.
      using session::LiveBus;
      const int a = LiveBus::claim(901), b = LiveBus::claim(902), c = LiveBus::claim(903);
      require(a >= 0 && b >= 0 && c >= 0 && a != b, "Live slots are claimed");
      std::array<float, liveBands> pa{}, pb{};
      pa[5] = .01f;
      pb[2] = .02f;
      LiveBus::publish(a, 0, 0, .01f, 1, 10., true, 1000);
      LiveBus::publishBands(a, pa.data(), 4);
      LiveBus::publish(b, 0, 0, .02f, 3, 10., true, 1000);
      LiveBus::publishBands(b, pb.data(), 3);
      LiveBus::publish(c, 0, 0, .001f, 0, 10., true, 1000);
      const auto seenByPad = LiveBus::view(c, 10., true, 1000, 1);
      require(seenByPad.above[5] == .01f && seenByPad.above[2] == .02f && seenByPad.peers == 2, "An accompanying track sees the bands of voice and drums");
      const auto seenByDrums = LiveBus::view(b, 10., true, 1000, 3);
      require(seenByDrums.above[5] == .01f && seenByDrums.above[2] == 0, "Drums see only the voice above them");
      const auto seenByVoice = LiveBus::view(a, 10., true, 1000, 4);
      require(seenByVoice.above[5] == 0 && seenByVoice.above[2] == 0, "Nothing stands above the lead voice");
      require(LiveBus::view(c, 30., true, 1000, 1).above[5] == 0, "Tracks at another position of the song are not co-playing");
      LiveBus::release(a);
      LiveBus::release(b);
      LiveBus::release(c);
      require(LiveBus::view(c, 10., true, 1000, 1).above[5] == 0, "Released slots publish nothing");
      // The unmasking stage itself.
      auto run = [](float depth, int band, float otherPower, bool present, double hz, bool master = false) {
        Engine e;
        e.prepare(48000, master);
        Settings st;
        st.unmaskDb = depth;
        e.set(st);
        std::array<float, liveBands> above{};
        above[size_t(band)] = otherPower;
        double sum = 0;
        for (int i = 0; i < 4 * 48000; ++i) {
          if (i % 64 == 0) {
            e.live(0, 0, 0, present);
            e.liveBandsAbove(above);
          }
          float l = .1f * float(std::sin(2 * pi * hz * i / 48000)), r = l;
          e.process(l, r);
          if (i >= 3 * 48000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 48000);
      };
      const double hz5 = liveBandHz(5);
      const double alone = run(3, 5, 0, true, hz5), covered = run(3, 5, .001f, true, hz5);
      require(covered - alone < -2.5 && covered - alone > -3.3, "A band dips by the set depth while this track covers a more important one");
      require(std::abs(run(3, 5, .001f, true, liveBandHz(8)) - run(3, 5, 0, true, liveBandHz(8))) < .25, "Other bands are left alone");
      require(std::abs(run(3, 5, .001f, false, hz5) - alone) < .02, "Without co-playing tracks nothing moves");
      require(std::abs(run(3, 5, 5.f, true, hz5) - alone) < .3, "A track far below the important one does not dip: it is not covering it");
      require(std::abs(run(0, 5, .001f, true, hz5) - alone) < .02, "The lead voice (depth 0) never dips");
      require(run(9, 5, .001f, true, hz5) - alone > -4.4, "The dip never exceeds its limit");
      require(std::abs(run(3, 5, .001f, true, hz5, true) - run(3, 5, 0, true, hz5, true)) < .02, "The master has no unmasking stage");
      // Band levels are published from the track's own audio.
      Engine e;
      e.prepare(48000, false);
      for (int i = 0; i < 48000; ++i) {
        float l = .1f * float(std::sin(2 * pi * hz5 * i / 48000)), r = l;
        e.process(l, r);
      }
      const auto &own = e.bandPowers();
      require(std::abs(10 * std::log10(own[5]) + 23.0) < 1 && own[5] > 30 * own[8] && own[5] > 30 * own[2], "A track publishes its level in the band it plays in");
    }
    {
      // DSP revision 13: the limiter lowers its gain along a ramp, never in a step.
      PeakLimiter shaped;
      shaped.prepare(192000, 288);
      const float ceilingNow = gain(-1);
      float lastGain = 1, steepest = 0, deepest = 1;
      for (int i = 0; i < 20000; ++i) {
        float l = i == 5000 ? 2.f : .25f, r = l;
        const bool peak = i == 5000 + 288;
        shaped.process(l, r, ceilingNow);
        if (peak)
          require(std::abs(l) <= ceilingNow + 1.e-5f && std::abs(l) > ceilingNow * .9f, "The peak leaves exactly at the ceiling");
        else if (i >= 1000) { // after the delay line has filled
          const float g = l / .25f;
          steepest = std::max(steepest, std::abs(g - lastGain));
          deepest = std::min(deepest, g);
          lastGain = g;
        }
      }
      require(deepest < .5f && steepest < .004f, "The limiter gain moves along a ramp (no step larger than 0.4 % per sample)");
      // Saturation at twice the rate: what would fold back is removed.
      auto foldBack = [](double hz, bool oversampled) {
        const int n = 48000, skip = 4800;
        Saturator sat;
        std::vector<double> y;
        y.resize(size_t(n));
        for (int i = 0; i < n + skip; ++i) {
          const float x = .8f * float(std::sin(2 * pi * hz * i / 48000));
          const float v = oversampled ? sat.process(x, 6) : saturate(x, 6);
          if (i >= skip)
            y[size_t(i - skip)] = v;
        }
        double alias = 0;
        for (int k = 500; k < 20000; k += 500) {
          if (std::fmod(double(k), hz) < 1.e-6)
            continue; // a true harmonic
          double re = 0, im = 0;
          for (int i = 0; i < n; ++i) {
            re += y[size_t(i)] * std::cos(2 * pi * k * i / 48000.);
            im += y[size_t(i)] * std::sin(2 * pi * k * i / 48000.);
          }
          alias += (re * re + im * im) / (double(n) * n / 4);
        }
        return 10 * std::log10(alias + 1.e-30);
      };
      require(foldBack(9000, false) > -45 && foldBack(9000, true) < foldBack(9000, false) - 25, "Saturation at twice the rate folds back at least 25 dB less (9 kHz)");
      require(foldBack(5000, true) < foldBack(5000, false) - 20, "Saturation at twice the rate folds back at least 20 dB less (5 kHz)");
      Saturator idle;
      for (int i = 0; i < 4800; ++i) {
        const float x = .5f * float(std::sin(2 * pi * 1000 * i / 48000));
        const float y = idle.process(x, 0);
        const float expected = i >= Saturator::latencySamples ? .5f * float(std::sin(2 * pi * 1000 * (i - Saturator::latencySamples) / 48000)) : 0.f;
        require(y == expected, "Without drive the stage is an exact delay of 23 samples");
      }
      Saturator level;
      double in = 0, out = 0;
      for (int i = 0; i < 48000; ++i) {
        const float x = .05f * float(std::sin(2 * pi * 15000 * i / 48000));
        const float y = level.process(x, 3);
        if (i >= 24000) {
          in += double(x) * x;
          out += double(y) * y;
        }
      }
      require(std::abs(10 * std::log10(out / in)) < .1, "A quiet 15 kHz tone keeps its level through the stage (flat pass band)");
      // The room.
      auto room = [](float decay, float preMs, double fromS, double toS, double *correlation = nullptr, int *firstSound = nullptr) {
        Reverb rv;
        rv.prepare(48000);
        rv.configure(decay, preMs, 9000);
        std::mt19937 rng(7);
        std::uniform_real_distribution<float> noise(-1, 1);
        double sum = 0, ll = 0, rr = 0, lr = 0;
        int first = -1;
        for (int i = 0; i < int(toS * 48000); ++i) {
          const float x = i < 4800 ? noise(rng) : 0.f;
          float l = 0, r = 0;
          rv.process(x, x, l, r);
          if (first < 0 && (std::abs(l) > 1.e-7f || std::abs(r) > 1.e-7f))
            first = i;
          if (i >= int(fromS * 48000)) {
            sum += double(l) * l + double(r) * r;
            ll += double(l) * l;
            rr += double(r) * r;
            lr += double(l) * r;
          }
        }
        if (correlation)
          *correlation = lr / std::sqrt(ll * rr + 1.e-30);
        if (firstSound)
          *firstSound = first;
        return 10 * std::log10(sum + 1.e-30);
      };
      double corr = 1;
      int first = 0;
      const double shortEarly = room(.1f, 12, .1, .6, &corr, &first), shortLate = room(.1f, 12, 1.1, 1.6);
      const double longEarly = room(.9f, 12, .1, .6), longLate = room(.9f, 12, 1.1, 1.6);
      require(shortEarly - shortLate > 55 && shortEarly - shortLate < 110, "A short room (0.7 s) has fallen by far more than 55 dB after a second");
      require(longEarly - longLate > 15 && longEarly - longLate < 40, "A long room (2.4 s) falls by about 25 dB per second");
      require(std::abs(corr) < .5, "The room answers differently left and right");
      require(first >= int(.012 * 48000) - 2 && first < int(.012 * 48000) + 480, "The room starts after its pre-delay");
      int late = 0;
      room(.5f, 60, .1, .3, nullptr, &late);
      require(late >= int(.060 * 48000) - 2, "A voice's room waits 60 ms");
      // Rules 13: a voice gets the longest pre-delay and tracks in one session share the decay.
      std::array<float, bands> voiceSpec = flat(-80);
      for (int b = 0; b < bands; ++b)
        voiceSpec[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features a = synthetic(-24, -6, 13, voiceSpec, .01f, .98f), b = synthetic(-18, -4, 12, flat(-35), .01f, 1);
      a.activity = .7f;
      a.transientDensity = 1.5f;
      a.flatness = .1f;
      a.tempo = b.tempo = 100;
      a.tempoStrength = b.tempoStrength = .6f;
      Plan pa = decideTrack(a), pb = decideTrack(b);
      pa.settings.space = pb.settings.space = .1f;
      pa.settings.spaceDecay = .2f;
      pb.settings.spaceDecay = .9f;
      const auto shared = balanceSession({{"a", "Lead Vox", a, pa}, {"b", "Piano", b, pb}});
      require(shared[0].settings.spaceDecay == shared[1].settings.spaceDecay && std::abs(.5f + 2.1f * shared[0].settings.spaceDecay - 1.5f) < .02f,
              "Tracks of one session share a room of two and a half beats");
    }
    {
      // Rules 13: the kind of music moves the limits of the tone corrections.
      Features beat = synthetic(-12, -1, 10, flat(-30), .1f, .8f);
      for (float low = -40; low < 0; low += .25f) { // raise the low end until it carries about -5 dB of the energy
        for (int b = 0; b < bands; ++b)
          beat.spectrum[size_t(b)] = bandHz(b) < 120 ? low : -30.f - 1.5f * float(std::log2(bandHz(b) / 120.));
        if (lowRatioDb(beat) > -5.2f)
          break;
      }
      beat.transientDensity = 3;
      beat.tempoStrength = .7f;
      beat.activity = .95f;
      const float share = lowRatioDb(beat);
      require(musicKind(beat) == Kind::Electronic, "A strong low end under a steady beat is heard as beat-driven music");
      require(share > -6 && share < -4, "The test mix carries a low end between the general and the beat-driven limit");
      Features plain = beat;
      plain.tempoStrength = .1f;
      require(musicKind(plain) != Kind::Electronic && decideMaster(plain).settings.lowDb < 0 && decideMaster(beat).settings.lowDb == 0,
              "The same low end is cut in general music and kept in beat-driven music");
      Features hall = synthetic(-24, -3, 18, flat(-40), .15f, .7f);
      hall.lra = 18;
      hall.transientDensity = .5f;
      require(musicKind(hall) == Kind::Orchestral && toneLimits(Kind::Orchestral).lowThin < toneLimits(Kind::General).lowThin,
              "Wide dynamics with few onsets are heard as orchestral music, which may carry less bass");
      // Air goes partly to the sides when the image is wide and safe.
      Features dark = synthetic(-18, -3, 13, flat(-30), .12f, .8f);
      for (int b = 0; b < bands; ++b)
        dark.spectrum[size_t(b)] = -20.f - 11.f * float(std::log2(bandHz(b) / 30.));
      const Plan wide = decideMaster(dark);
      Features narrow = dark;
      narrow.sideRatio = .005f;
      narrow.correlation = .99f;
      const Plan mono = decideMaster(narrow);
      require(tiltDbPerOctave(dark) < -7 && wide.settings.highDb > 0 && wide.settings.sideHighDb > 0 && wide.settings.sideHighDb <= 2 &&
                  mono.settings.sideHighDb == 0 && mono.settings.highDb > wide.settings.highDb,
              "A dark, wide mix gets part of its treble lift on the sides only; a narrow one gets all of it in the centre");
      // The stage: the shelf acts on the side signal alone.
      auto sideLevel = [](float shelfDb, bool sideOnly) {
        Engine e;
        e.prepare(48000, true);
        Settings st;
        st.sideHighDb = shelfDb;
        st.limiterOn = false;
        e.settle(st);
        double sum = 0;
        for (int i = 0; i < 48000; ++i) {
          const float x = .05f * float(std::sin(2 * pi * 12000 * i / 48000));
          float l = x, r = sideOnly ? -x : x;
          e.process(l, r);
          if (i >= 24000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 24000);
      };
      require(std::abs((sideLevel(2, true) - sideLevel(0, true)) - 2) < .3, "The side shelf lifts the treble of the sides by its amount");
      require(std::abs(sideLevel(2, false) - sideLevel(0, false)) < .01, "The centre is untouched by the side shelf");
    }
    {
      // DSP revision 14: the de-esser acts on sibilant events at any level and leaves vowels alone.
      auto esses = [](float amount, float level, bool sibilant, double *vowelChange = nullptr) {
        Engine e;
        e.prepare(48000, false);
        Settings st;
        st.deess = amount;
        e.settle(st);
        std::mt19937 rng(11);
        std::uniform_real_distribution<float> noise(-1, 1);
        Biquad hp, lp;
        hp.set(Biquad::Highpass, 48000, 5500);
        lp.set(Biquad::Lowpass, 48000, 8500);
        double sum = 0;
        for (int i = 0; i < 48000; ++i) {
          const float vowel = level * (float(std::sin(2 * pi * 220 * i / 48000)) + .5f * float(std::sin(2 * pi * 660 * i / 48000)));
          const float ess = level * 2 * float(lp.tick(hp.tick(noise(rng))));
          float l = sibilant ? ess : vowel, r = l;
          e.process(l, r);
          if (i >= 24000)
            sum += double(l) * l;
        }
        (void)vowelChange;
        return 10 * std::log10(sum / 24000);
      };
      const double loudCut = esses(.5f, .2f, true) - esses(0, .2f, true), quietCut = esses(.5f, .01f, true) - esses(0, .01f, true);
      require(loudCut < -2.5 && loudCut > -6, "A sibilant is reduced by about the set depth (5 dB at the centre of the range at half amount)");
      require(std::abs(loudCut - quietCut) < .6, "A sibilant 26 dB quieter is reduced just as much: the de-esser does not depend on level");
      require(std::abs(esses(.5f, .2f, false) - esses(0, .2f, false)) < .05, "A sung vowel passes the de-esser untouched");
      // Analysis finds where the sibilants sit.
      auto sibilantAt = [](double centre) {
        Analysis a;
        a.reset(48000, 2);
        std::mt19937 rng(5);
        std::uniform_real_distribution<float> noise(-1, 1);
        Biquad hp, lp;
        hp.set(Biquad::Highpass, 48000, centre * .8);
        lp.set(Biquad::Lowpass, 48000, centre * 1.25);
        std::vector<float> b;
        b.resize(size_t(48000) * 8 * 2);
        for (int i = 0; i < 48000 * 8; ++i) {
          const bool ess = (i / 4800) % 5 == 4; // a tenth of a second of "s" in every half second
          const float x = ess ? .3f * float(lp.tick(hp.tick(noise(rng)))) : .2f * float(std::sin(2 * pi * 220 * i / 48000));
          b[size_t(i) * 2] = b[size_t(i) * 2 + 1] = x;
        }
        a.add(b.data(), b.size() / 2);
        return a.get().sibilantHz;
      };
      const float low = sibilantAt(5500), high = sibilantAt(8500);
      require(low > 5000 && low < 7000 && high > 8000 && high < 10000 && high > low + 1500, "The analysis finds where a source's sibilants sit (centre of energy of the sibilant frames)");
      require(tone(48000, 2).sibilantHz == 0, "A source without sibilants reports none");
      // Backing voices are spread around the lead.
      std::array<float, bands> voiceSpec = flat(-80);
      for (int b = 0; b < bands; ++b)
        voiceSpec[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features v = synthetic(-24, -6, 13, voiceSpec, .01f, .98f);
      v.activity = .7f;
      v.transientDensity = 1.5f;
      v.flatness = .1f;
      const auto choir = balanceSession({{"a", "Lead Vox", v, decideTrack(v)}, {"b", "BGV 1", v, decideTrack(v)}, {"c", "BGV 2", v, decideTrack(v)}});
      require(choir[0].settings.pan == 0 && choir[1].settings.pan < -.3f && choir[2].settings.pan > .3f, "Two backing voices are placed left and right of the lead");
    }
    {
      // DSP revision 15: the song map and the sections.
      using session::SongMap;
      SongMap::clear(40);
      SongMap::clear(41);
      require(SongMap::intensity(10) == 0, "An unknown song has no sections");
      for (int c = 0; c < 10; ++c)
        SongMap::write(40, c, .001f);
      require(SongMap::intensity(10) == 0, "Twenty seconds of the song are not enough to judge sections");
      for (int c = 0; c < 60; ++c) { // verse (cells 0-19), chorus (20-39, a second track joins), break (40-59)
        SongMap::write(40, c, c < 40 ? .001f : .0001f);
        SongMap::write(41, c, c >= 20 && c < 40 ? .003f : 0.f);
      }
      const float verse = SongMap::intensity(20), chorus = SongMap::intensity(60), quiet = SongMap::intensity(100);
      require(std::abs(verse) < .05f && chorus > .9f && quiet < -.9f, "Verse, chorus and break are told apart by the energy of all tracks together");
      require(SongMap::intensity(500) == 0 && SongMap::intensity(-1) == 0, "A part of the song that has not played yet is neutral");
      SongMap::clear(40);
      SongMap::clear(41);
      auto level = [](float section, float sectionDb, float width, bool sideOnly) {
        Engine e;
        e.prepare(48000, false);
        Settings st;
        st.sectionDb = sectionDb;
        st.sectionWidth = width;
        e.settle(st);
        e.section(section);
        double sum = 0;
        for (int i = 0; i < 10 * 48000; ++i) {
          const float x = .05f * float(std::sin(2 * pi * 500 * i / 48000));
          float l = x, r = sideOnly ? -x : x;
          e.process(l, r);
          if (i >= 9 * 48000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 48000);
      };
      const double neutral = level(0, .8f, 0, false);
      require(std::abs(level(1, .8f, 0, false) - neutral - .8) < .05, "A full section lifts an accompanying track by its set amount");
      require(std::abs(level(-1, .8f, 0, false) - neutral) < .01, "A sparse section does not lower it");
      require(std::abs(level(1, 0, .1f, true) - level(0, 0, .1f, true) - 20 * std::log10(1.1)) < .05, "A full section widens a stereo track by its set share");
      // Rules: who follows the sections.
      Features keysF = synthetic(-18, -4, 12, flat(-35), .01f, 1);
      const Settings k = decideTrack(keysF).settings;
      Features lowF = synthetic(-20, -6, 10, flat(-100));
      lowF.spectrum[1] = lowF.spectrum[2] = lowF.spectrum[3] = -12;
      require(k.sectionDb == .8f && k.sectionWidth == 0 && decideTrack(lowF).settings.sectionDb == 0, "Accompanying tracks follow the sections; the bass does not");
    }
    {
      // DSP revision 17: related tracks are found by their correlation; its sign and its lag are read.
      using session::LowTap;
      auto fill = [](int slot, double hz, float sign, double shift, int64_t from, int count, unsigned seed) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<float> noise(-1, 1);
        LowTap::clear(slot);
        for (int64_t i = from; i < from + count; ++i) {
          const double tt = (double(i) - shift) / 5600.;
          const float v = hz > 0 ? sign * .1f * float(std::sin(2 * pi * hz * tt) + .5 * std::sin(2 * pi * hz * 2.5 * tt + 1.) + .3 * std::sin(2 * pi * hz * 5.2 * tt))
                                 : .1f * noise(rng);
          LowTap::write(slot, i, v);
        }
      };
      fill(50, 80, 1, 0, 1000, 12000, 1);
      fill(51, 80, -1, 0, 1000, 12000, 1);
      const auto inverted = LowTap::relation(51, 50);
      require(inverted.valid && inverted.correlation < -.95f && inverted.lag == 0, "Two tracks of one source in opposite polarity are found (not mistaken for half a period of delay)");
      fill(51, 80, 1, 11.4, 1000, 12000, 1);
      const auto late = LowTap::relation(50, 51);
      require(late.valid && late.correlation > .95f && std::abs(late.lagFine - 11.4f) < .15f, "A late copy is found with its delay to a fraction of a value (2 ms within 0.03 ms)");
      const auto early = LowTap::relation(51, 50);
      require(early.valid && std::abs(early.lagFine + 11.4f) < .15f, "Seen from the late track the other one is early by the same amount");
      fill(51, 0, 1, 0, 1000, 12000, 9);
      require(std::abs(LowTap::relation(51, 50).correlation) < .3f, "Unrelated tracks do not correlate");
      fill(51, 80, -1, 0, 200000, 12000, 1);
      require(!LowTap::relation(51, 50).valid, "Tracks at different places of the song are not compared");
      LowTap::clear(51);
      require(!LowTap::relation(51, 50).valid && !LowTap::relation(50, 50).valid, "A silent or missing track gives no relation");
      LowTap::clear(50);
    }
    {
      // DSP revision 17 / rules 16: Auto Master hands half of its tonal cuts to the tracks.
      using session::MasterLink;
      MasterLink::reset();
      Settings m;
      m.lowDb = -3;
      m.bodyDb = -2;
      m.bodyHz = 300;
      m.highDb = 1.5f;
      const auto ask = masterRequest(m);
      require(ask[0] == 1.5f && ask[1] == 1.5f && ask[2] == 1.5f && ask[3] == 1 && ask[4] == 1 && ask[6] == 0 && ask[9] == 0,
              "Half of each cut is asked of the tracks in the bands it covers; a lift is not passed on");
      const Settings kept = delegated(m);
      require(kept.lowDb == -1.5f && kept.bodyDb == -1 && kept.highDb == 1.5f, "Auto Master keeps the other half, and all of a lift");
      require(!MasterLink::tracksPresent(100000) && MasterLink::asked(10, true, 100000)[0] == 0, "Without a master nothing is asked");
      require(MasterLink::tracksPresent(100500), "A playing track is seen by the master");
      MasterLink::request(ask, 10, 101000);
      require(MasterLink::asked(10.5, true, 101100)[0] == 1.5f && MasterLink::asked(10.5, true, 101100)[3] == 1, "The tracks read what the master asks");
      require(MasterLink::asked(300, true, 101100)[0] == 0 && MasterLink::asked(10.5, true, 105000)[0] == 0 && MasterLink::asked(10.5, false, 101100)[0] == 0,
              "Not from another place in the song, not from a master that has gone, not while stopped");
      MasterLink::reset();
      // The track that causes the excess takes the cut; a small contributor takes little.
      auto taken = [](float askedDb, float othersPower) {
        Engine e;
        e.prepare(48000, false);
        e.set(Settings{});
        std::array<float, liveBands> cut{}, others{};
        cut[5] = askedDb;
        others[5] = othersPower;
        double sum = 0;
        for (int i = 0; i < 4 * 48000; ++i) {
          if (i % 64 == 0)
            e.masterAsks(cut, others);
          float l = .1f * float(std::sin(2 * pi * liveBandHz(5) * i / 48000)), r = l;
          e.process(l, r);
          if (i >= 3 * 48000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 48000);
      };
      const double none = taken(0, 0);
      require(std::abs(taken(1.5f, 0) - none + 1.5) < .2, "A track that carries the band alone takes the whole cut asked of the tracks");
      require(std::abs(taken(1.5f, .005f) - none + 1.5) < .2, "A track that carries half the band takes it in full as well");
      require(taken(1.5f, .2f) - none > -.2, "A track that contributes a fortieth of the band takes almost nothing");
    }
    {
      // DSP revision 17: breaths.
      auto breathTest = [](float depth, int kind) { // 0 breath, 1 soft sibilant, 2 quiet sung note
        Engine e;
        e.prepare(48000, false);
        Settings st;
        st.breathDb = depth;
        e.settle(st);
        std::mt19937 rng(21);
        std::uniform_real_distribution<float> noise(-1, 1);
        Biquad hp, lp;
        hp.set(Biquad::Highpass, 48000, kind == 1 ? 5500 : 600);
        lp.set(Biquad::Lowpass, 48000, kind == 1 ? 8500 : 4000);
        double sum = 0;
        for (int i = 0; i < 2 * 48000; ++i) {
          float x;
          if (i < 48000)
            x = .2f * float(std::sin(2 * pi * 220 * i / 48000)); // the phrase
          else if (i < 48000 + 2400)
            x = 0;
          else if (kind == 2)
            x = .01f * float(std::sin(2 * pi * 220 * i / 48000));
          else
            x = .012f * float(lp.tick(hp.tick(noise(rng))));
          float l = x, r = x;
          e.process(l, r);
          const int from = kind == 1 ? 48000 + 2400 : 48000 + 12000, to = kind == 1 ? 48000 + 2400 + 5760 : 48000 + 28800;
          if (i >= from && i < to) // the sibilant lasts 120 ms; of the breath the part after its first 200 ms
            sum += double(l) * l;
        }
        return 10 * std::log10(sum + 1.e-20);
      };
      const double breathCut = breathTest(6, 0) - breathTest(0, 0);
      require(breathCut < -4.5 && breathCut > -6.3, "A breath after a phrase is lowered by about the set depth");
      require(std::abs(breathTest(6, 1) - breathTest(0, 1)) < .5, "A soft sibilant of 120 ms keeps its level");
      require(std::abs(breathTest(6, 2) - breathTest(0, 2)) < .1, "A quiet sung note keeps its level");
      // Attack emphasis on hits, not on cymbals.
      auto hit = [](bool aware, bool cymbal) {
        auto render = [&](float attack) {
          Engine e;
          e.prepare(48000, false);
          Settings st;
          st.transientAttack = attack;
          st.hitAware = aware ? 1.f : 0.f;
          e.settle(st);
          std::mt19937 rng(4);
          std::uniform_real_distribution<float> noise(-1, 1);
          Biquad hp;
          hp.set(Biquad::Highpass, 48000, 8000);
          double sum = 0;
          for (int i = 0; i < 48000; ++i) {
            const int n = i % 12000; // four hits a second
            const float envelope = std::exp(-float(n) / 1500.f);
            const float x = cymbal ? .2f * envelope * float(hp.tick(noise(rng))) : .3f * envelope * float(std::sin(2 * pi * 70 * n / 48000) + .5 * std::sin(2 * pi * 900 * n / 48000));
            float l = x, r = x;
            e.process(l, r);
            if (n < 480)
              sum += double(l) * l;
          }
          return 10 * std::log10(sum);
        };
        return render(4) - render(0);
      };
      require(hit(true, false) > 1 && std::abs(hit(true, false) - hit(false, false)) < .5, "A drum hit keeps its attack emphasis");
      require(hit(false, true) > 1 && hit(true, true) < .3, "A cymbal hit is emphasised without the stage and left alone with it");
      // Bass notes that ring.
      auto line = [](float hotGain, int repeatsOfFirst) {
        Analysis a;
        a.reset(48000, 2);
        const double notes[4] = {55, 70.3, 82.0, 105.5};
        std::vector<float> b;
        b.resize(size_t(48000) * 40 * 2);
        for (int i = 0; i < 48000 * 40; ++i) {
          const int step = (i / 24000) % (3 + repeatsOfFirst);
          const int which = step < repeatsOfFirst ? 0 : step - repeatsOfFirst + 1;
          const float x = (which == 2 ? hotGain : 1.f) * .1f * float(std::sin(2 * pi * notes[which] * i / 48000) + .3 * std::sin(4 * pi * notes[which] * i / 48000));
          b[size_t(i) * 2] = b[size_t(i) * 2 + 1] = x;
        }
        a.add(b.data(), b.size() / 2);
        return a.get();
      };
      const Features ringing = line(2, 1), even = line(1, 4);
      require(std::abs(ringing.hotHz[0] - 82) < 8 && std::abs(ringing.hotDb[0] - 6) < 1.5f, "A bass note that sounds 6 dB louder than the others is found");
      require(even.hotDb[0] == 0, "A note that is only played more often is not taken for a ringing one");
      Features bassF = synthetic(-20, -6, 10, flat(-100));
      bassF.spectrum[1] = bassF.spectrum[2] = bassF.spectrum[3] = -12;
      bassF.hotHz[0] = 82;
      bassF.hotDb[0] = 6;
      const Settings bs = decideTrack(bassF).settings;
      require(bs.noteHz[0] == 82 && std::abs(bs.noteDb[0] + 3.6f) < .01f && bs.noteDb[1] == 0, "The ringing note is cut by six tenths of its excess");
      auto noteLevelAt = [&](double hz) {
        Engine e;
        e.prepare(48000, false);
        Settings st;
        st.noteHz[0] = 82;
        st.noteDb[0] = -3.6f;
        e.settle(st);
        double sum = 0;
        for (int i = 0; i < 48000; ++i) {
          float l = .1f * float(std::sin(2 * pi * hz * i / 48000)), r = l;
          e.process(l, r);
          if (i >= 24000)
            sum += double(l) * l;
        }
        return 10 * std::log10(sum / 24000) + 23.01;
      };
      require(std::abs(noteLevelAt(82) + 3.6) < .2 && std::abs(noteLevelAt(55)) < .6 && std::abs(noteLevelAt(110)) < .7, "The cut is narrow: the neighbouring notes keep their level");
      // Rules: who gets what.
      std::array<float, bands> voiceSpec = flat(-80);
      for (int b = 0; b < bands; ++b)
        voiceSpec[size_t(b)] = bandHz(b) > 150 && bandHz(b) < 6500 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features v = synthetic(-24, -6, 13, voiceSpec, .01f, .98f);
      v.activity = .7f;
      v.transientDensity = 1.5f;
      v.flatness = .1f;
      require(decideTrack(v).settings.breathDb == 6 && bs.breathDb == 0, "Voices get breath control; a bass does not");
    }
    {
      // DSP revision 17 / rules 16: the peak an encoder would produce, and what is done about it.
      auto peaks = [](bool square) {
        Analysis a;
        a.reset(48000, 2);
        std::vector<float> b;
        b.resize(size_t(48000) * 4 * 2);
        for (int i = 0; i < 48000 * 4; ++i) {
          const double phase = std::fmod(3000. * i / 48000, 1.);
          const float x = square ? (phase < .5 ? .5f : -.5f) : .5f * float(std::sin(2 * pi * 1000 * i / 48000));
          b[size_t(i) * 2] = b[size_t(i) * 2 + 1] = x;
        }
        a.add(b.data(), b.size() / 2);
        return a.get();
      };
      const Features smooth = peaks(false), flatTopped = peaks(true);
      require(std::abs(smooth.codecPeak - smooth.truePeak) < .05f, "A signal without a top octave gains nothing from the encoder's cut");
      require(flatTopped.codecPeak > flatTopped.truePeak + .5f && flatTopped.codecPeak < flatTopped.truePeak + 4, "A flat-topped signal overshoots once its top octave is cut");
      Features mixF = synthetic(-20, -6, 14, flat(-30), .1f, .8f);
      Plan mp = decideMaster(mixF);
      Features out = mixF;
      out.lufs = mp.settings.target;
      out.truePeak = mp.settings.ceiling - .1f;
      out.codecPeak = mp.settings.ceiling + .7f;
      const auto checked = verify(mp, mixF, out, true, .5f, 4);
      require(std::abs(checked.plan.settings.peakReserve - .7f) < .01f, "The output is lowered by what an encoded file would exceed the ceiling by");
      out.codecPeak = mp.settings.ceiling + 5;
      require(verify(mp, mixF, out, true, .5f, 4).plan.settings.peakReserve <= 1.5f, "Never by more than 1.5 dB");
      out.codecPeak = out.truePeak;
      require(verify(mp, mixF, out, true, .5f, 4).plan.settings.peakReserve == 0, "Nothing is lowered when the encoded peak is safe");
      // Dither is a decision of the user for the file they export.
      Controls c;
      c.dither = 1;
      require(applyControls(mp.settings, c, mixF, true).ditherBits == 16 && applyControls(mp.settings, c, mixF, false).ditherBits == 0, "Dither belongs to the master only");
      c.dither = 0;
      require(applyControls(mp.settings, c, mixF, true).ditherBits == 0, "Dither is off unless chosen");
    }
    {
      // Vocal or instrument mixing (rules 17): the choice on the landing page outranks what the
      // track sounds like and what it is called.
      std::array<float, bands> voice = flat(-80);
      for (int b = 0; b < bands; ++b)
        voice[b] = bandHz(b) > 150 && bandHz(b) < 4000 ? -30 - float(std::abs(std::log2(bandHz(b) / 700.)) * 6) : -75;
      Features lead = synthetic(-24, -6, 13, voice, .01f, .98f);
      lead.activity = .7f;
      lead.transientDensity = 1.5f;
      lead.flatness = .1f;
      lead.levelSpread = 12;
      lead.spectrum[20] = -25;
      lead.spectrum[21] = -25;
      lead.plosiveRate = 1;
      require(traits(lead).vocalLike >= .6f, "The test track measures like a voice");
      Context unset, vocal, instrument;
      vocal.kind = MixKind::Vocal;
      instrument.kind = MixKind::Instrument;
      const Plan asBefore = decideTrack(lead), inferred = decideTrack(lead, unset), sung = decideTrack(lead, vocal), played = decideTrack(lead, instrument);
      require(std::memcmp(&asBefore.settings, &inferred.settings, sizeof(Settings)) == 0 && asBefore.reasons == inferred.reasons,
              "Without a choice the decision is the one of earlier versions");
      require(sung.settings.deess > 0 && sung.settings.rider > 0 && sung.settings.declick && sung.settings.breathDb > 0 && sung.settings.liveKind == 1,
              "Vocal mixing gives a voice its treatments");
      require(played.settings.deess == 0 && played.settings.breathDb == 0 && !played.settings.declick && played.settings.liveKind != 1 && played.settings.leadRideDb == 0,
              "Instrument mixing applies no voice treatment to a track that measures like a voice");
      require(played.settings.rider <= .5f && played.settings.dynamicDepth[0] == 0, "No phrase riding of a voice and no plosive control under instrument mixing");
      require(traitsFor(lead, Role::Auto, MixKind::Instrument).vocalLike < .5f && traitsFor(lead, Role::Vocal, MixKind::Instrument).vocalLike < .5f,
              "Instrument mixing also outranks a role of Vocal left over from before");
      require(describe(lead, MixKind::Vocal).rfind("Voice", 0) == 0 && describe(lead, MixKind::Instrument).find("Voice") == std::string::npos && describe(lead).rfind("Voice-like lead", 0) == 0,
              "The description follows the choice");
      // A track that does not measure like a voice (a bright, wide pad) is still a voice when the user says so.
      Features pad = synthetic(-24, -8, 8, flat(-40), .3f, .5f);
      require(traits(pad).vocalLike < .6f && traitsFor(pad, Role::Auto, MixKind::Vocal).vocalLike >= .6f && decideTrack(pad, vocal).settings.liveKind == 1,
              "Vocal mixing declares a voice whatever is measured");
      Context named = instrument;
      named.trackName = "Lead Vocal";
      require(decideTrack(lead, named).settings.deess == 0 && partFor(lead, "Lead Vocal", Role::Auto, MixKind::Instrument) != Part::LeadVocal &&
                  partFor(lead, "Lead Vocal", Role::Auto) == Part::LeadVocal,
              "A name that says voice does not undo instrument mixing");
      // In the session an instrument is never taken as the lead voice; a declared voice is.
      Features other = synthetic(-22, -8, 10, flat(-40), .02f, .95f);
      std::vector<SessionTrack> tracks = {{"a", "Synth", lead, decideTrack(lead, instrument), Role::Auto, MixKind::Instrument},
                                          {"b", "Take 3", other, decideTrack(other, vocal), Role::Auto, MixKind::Vocal}};
      const auto balanced = balanceSession(tracks);
      bool leadIsVoice = false, instrumentIsLead = false;
      for (auto &r : balanced[1].reasons)
        leadIsVoice = leadIsVoice || r.find("Taken as the lead voice") != std::string::npos;
      for (auto &r : balanced[0].reasons)
        instrumentIsLead = instrumentIsLead || r.find("Taken as the lead voice") != std::string::npos;
      require(leadIsVoice && !instrumentIsLead && leadScore(lead, MixKind::Instrument) == 0 && leadScore(other, MixKind::Vocal) > .55f,
              "The session takes the vocal track as the lead, not the instrument that sounds like one");
      // De-ess control: neutral leaves the plan alone; it removes, or adds beyond the automatic amount.
      Controls c;
      require(applyControls(sung.settings, c, lead, false).deess == sung.settings.deess, "A neutral De-ess control changes nothing");
      c.deess = -1;
      require(applyControls(sung.settings, c, lead, false).deess == 0, "De-ess fully down removes the de-essing");
      c.deess = 1;
      require(applyControls(sung.settings, c, lead, false).deess > sung.settings.deess && applyControls(played.settings, c, lead, false).deess == .25f &&
                  applyControls(sung.settings, c, lead, false).deess <= 1,
              "De-ess up adds to the automatic amount, also where none was needed, within its range");
      require(applyControls(sung.settings, c, lead, true).deess == sung.settings.deess, "The De-ess control belongs to the tracks");
    }
    {
      // Auto Compose: lines, Bezier segments, the LFO and the player (Bend.h).
      using namespace bend;
      require(shaped(0, .5f, true) == 0 && shaped(1, -.5f, true) == 1 && shaped(.5, 0, false) == .5 && std::abs(shaped(.5, 0, true) - .5) < 1.e-9,
              "A segment starts and ends where its points are");
      require(shaped(.5, .8f, false) < .25 && shaped(.5, -.8f, false) > .75 && shaped(.25, 0, true) < .25, "Bow arrives late or early; smooth eases in");
      std::vector<Point> scoop = {{0, -2}, {.5, 0}};
      require(valueAt(scoop, 0) == -2 && std::abs(valueAt(scoop, .25) + 1) < 1.e-6f && valueAt(scoop, .5) == 0 && valueAt(scoop, 3) == 0, "A scoop rises into the note and stays");
      std::vector<Point> rise = {{1, 2}};
      require(valueAt(rise, 0) == 0 && std::abs(valueAt(rise, .5) - 1) < 1.e-6f && valueAt(rise, 9) == 2 && valueAt({}, 1) == 0, "A line starts on the note unless a point sits at its start");
      require(valueAt(rise, 0, false) == 2, "A pressure line starts at its first point");
      Vibrato vib;
      vib.depth = 50;
      vib.rate = 4;
      vib.sync = true;
      vib.delay = .5f;
      vib.fade = 0;
      require(vibratoAt(vib, .25, 120) == 0 && std::abs(vibratoAt(vib, .5 + 1. / 16, 120) - .5f) < 1.e-4f && std::abs(vibratoAt(vib, .5 + 3. / 16, 120) + .5f) < 1.e-4f,
              "Vibrato waits for its delay and swings by its depth in cents");
      vib.sync = false;
      vib.rate = 5;
      require(std::abs(vibratoAt(vib, .5 + .1, 120) - .5f) < 1.e-4f, "In cycles per second the tempo sets how many beats a cycle takes");
      vib.fade = 1;
      require(std::abs(vibratoAt(vib, .5 + .1, 120)) < .06f, "It grows over its fade");
      vib.shape = 1;
      vib.fade = 0;
      float most = 0;
      for (double t = 0; t < 4; t += .001)
        most = std::max(most, std::abs(vibratoAt(vib, t, 97)));
      require(most > .49f && most <= .5f, "A triangle stays inside its depth too");
      require(bend14(0, 2) == 8192 && bend14(2, 2) == 16383 && bend14(-2, 2) == 0 && bend14(5, 2) == 16383 && bend14(1, 2) > 12000 && bend14(24, 48) > 12000,
              "Pitch bend is scaled by the range and never leaves it");
      struct Event {
        int sample;
        uint8_t status, a, b;
      };
      struct Sink {
        std::vector<Event> events;
        std::array<float, 16> heard{};
        std::array<bool, 16> on{};
        int base = 0;
        void midi(int sample, uint8_t status, uint8_t a, uint8_t b) { events.push_back({base + sample, status, a, b}); }
        void voice(int slot, bool isOn, int, float) { on[size_t(slot)] = isOn; }
        void pitch(int slot, float semis) { heard[size_t(slot)] = semis; }
      };
      const double perSample = 2. / 48000; // 120 beats a minute at 48 kHz
      auto run = [&](Player &player, const Clip &clip, Sink &sink, double fromBeat, double toBeat, bool playing = true) {
        const int total = int(std::llround((toBeat - fromBeat) / perSample));
        for (int at = 0; at < total; at += 512) {
          sink.base = int(std::llround(fromBeat / perSample)) + at;
          player.render(clip, fromBeat + at * perSample, perSample, std::min(512, total - at), 120, playing, sink);
        }
      };
      auto of = [](const Sink &s, int kind) {
        std::vector<Event> out;
        for (auto &e : s.events)
          if ((e.status & 0xF0) == kind)
            out.push_back(e);
        return out;
      };
      {
        // One channel: one note that bends up two semitones over half a beat.
        Clip clip;
        clip.loop = false;
        Note n;
        n.start = 1;
        n.length = 1;
        n.pitch = 62;
        n.velocity = .5f;
        n.bend = {{.5, 2}};
        clip.notes.push_back(n);
        clip.sort();
        Player player;
        Sink sink;
        run(player, clip, sink, 0, 3);
        const auto ons = of(sink, 0x90), offs = of(sink, 0x80), bends = of(sink, 0xE0), ccs = of(sink, 0xB0);
        require(ons.size() == 1 && ons[0].a == 62 && ons[0].b == 64 && std::abs(ons[0].sample - 24000) <= 1 && (ons[0].status & 15) == 0, "The note starts on its beat with its velocity");
        require(offs.size() == 1 && std::abs(offs[0].sample - 48000) <= 32 && offs[0].a == 62, "It ends on its beat");
        require(ccs.size() == 4 && ccs[0].a == 101 && ccs[1].a == 100 && ccs[1].b == 0 && ccs[2].a == 6 && ccs[2].b == 2 && ccs[0].sample == 0,
                "The instrument is told the bend range before anything plays");
        bool rising = true;
        int top = 0, last = 8192;
        for (auto &e : bends) {
          const int value = e.a | (e.b << 7);
          rising = rising && value >= last && e.sample > ons[0].sample;
          last = value;
          top = std::max(top, value);
        }
        require(bends.size() > 50 && rising && top == 16383, "The bend rises step by step to the full range, after the note has started");
        int atQuarter = 8192;
        for (auto &e : bends)
          if (e.sample <= 24000 + 6000)
            atQuarter = e.a | (e.b << 7);
        require(std::abs(atQuarter - 12288) < 120, "Halfway along the line the bend is halfway");
        require(player.sounding() == 0, "Nothing is left sounding");
        Sink after;
        run(player, clip, after, 3, 3.01, false);
        const auto centre = of(after, 0xE0);
        require(centre.size() == 1 && (centre[0].a | (centre[0].b << 7)) == 8192, "Stopping centres the bend that was left up");
      }
      {
        // A note that starts bent: the bend goes out before the note.
        Clip clip;
        clip.loop = false;
        clip.sendRange = false;
        Note n;
        n.start = .5;
        n.pitch = 60;
        n.bend = {{0, -2}, {.25, 0}};
        n.pressure = {{0, .25f}, {.5, 1}};
        clip.notes.push_back(n);
        Player player;
        Sink sink;
        run(player, clip, sink, 0, 2);
        size_t bendAt = 0, noteAt = 0, pressAt = 0;
        for (size_t i = 0; i < sink.events.size(); ++i) {
          if ((sink.events[i].status & 0xF0) == 0xE0 && !bendAt)
            bendAt = i + 1;
          if ((sink.events[i].status & 0xF0) == 0xD0 && !pressAt)
            pressAt = i + 1;
          if ((sink.events[i].status & 0xF0) == 0x90)
            noteAt = i + 1;
        }
        require(of(sink, 0xB0).empty() && bendAt && noteAt && bendAt < noteAt && (sink.events[bendAt - 1].a | (sink.events[bendAt - 1].b << 7)) == 0,
                "A note that scoops starts two semitones down: the bend precedes the note");
        const auto pressure = of(sink, 0xD0);
        require(pressAt < noteAt && pressure.front().a == 32 && pressure.back().a == 127 && pressure.size() > 20, "Pressure follows its own line");
      }
      {
        // Bezier segments: a handle at either end makes a curve that starts and ends on its points.
        Point a{0, 0}, b{1, 2};
        a.hasOut = true;
        a.outT = .5f;
        b.hasIn = true;
        b.inT = -.5f;
        require(std::abs(segmentAt(a, b, 0)) < 1.e-5f && std::abs(segmentAt(a, b, 1) - 2) < 1.e-5f && std::abs(segmentAt(a, b, .5) - 1) < 1.e-4f && segmentAt(a, b, .25) < .5f && segmentAt(a, b, .75) > 1.5f,
                "A mirrored Bezier segment eases in and out between its points");
        float before = -1;
        bool rising = true;
        for (double t = 0; t <= 1; t += .01) {
          const float v = segmentAt(a, b, t);
          rising = rising && v >= before - 1.e-6f;
          before = v;
        }
        Point c{0, 0}, d{1, 0};
        c.hasOut = true;
        c.outT = 1.f / 3;
        c.outV = 4.f / 3;
        d.hasIn = true;
        d.inT = -1.f / 3;
        d.inV = 4.f / 3;
        require(rising && std::abs(segmentAt(c, d, .5) - 1) < 1.e-4f, "A curve never runs back in time; handles lifted by 4/3 raise the middle of a level stretch by one");
        a.outT = 9;
        b.inT = -9;
        require(std::abs(segmentAt(a, b, .5) - 1) < 1.e-4f, "Handles longer than their stretch are held inside it");
        std::vector<Point> line = {a, b};
        line[0].outT = .5f;
        line[1].inT = -.5f;
        require(std::abs(valueAt(line, .5) - 1) < 1.e-4f && valueAt(line, 2) == 2, "A line of points with handles is read like any line");
        // The LFO: saw and square, where it ends, and a depth that follows its points.
        Vibrato lfo;
        lfo.depth = 100;
        lfo.rate = 1;
        lfo.sync = true;
        lfo.fade = 0;
        lfo.shape = 2;
        require(std::abs(vibratoAt(lfo, .25, 120) - .5f) < 1.e-5f && std::abs(vibratoAt(lfo, .75, 120) + .5f) < 1.e-5f, "A saw rises through the line and drops back");
        lfo.shape = 3;
        require(vibratoAt(lfo, .25, 120) == 1 && vibratoAt(lfo, .75, 120) == -1, "A square stands above the line, then below");
        lfo.shape = 0;
        lfo.end = 2;
        require(vibratoAt(lfo, 1.25, 120) > .99f && vibratoAt(lfo, 2.25, 120) == 0, "An LFO stops where its run ends");
        lfo.end = 0;
        lfo.env = {{0, 0}, {1, 1}};
        require(std::abs(vibratoAt(lfo, .25, 120) - .25f) < 1.e-5f && std::abs(vibratoAt(lfo, 1.25, 120) - 1) < 1.e-5f, "Its depth follows its depth points");
      }
      {
        // Slide (CC 74) and pan (CC 10) follow their lines; a note without a line of its own puts
        // the channel back to rest before it starts.
        Clip clip;
        clip.loop = false;
        clip.sendRange = false;
        Note first, second;
        first.start = 0;
        first.pitch = 60;
        first.pressure = {{0, .5f}};
        first.slide = {{0, 0}, {1, 1}};
        first.pan = {{0, 1}};
        second.start = 2;
        second.pitch = 62;
        clip.notes = {first, second};
        Player player;
        Sink sink;
        run(player, clip, sink, 0, 4);
        std::vector<Event> slide, pan;
        size_t lastSlide = 0, secondNote = 0;
        for (size_t i = 0; i < sink.events.size(); ++i) {
          const auto &e = sink.events[i];
          if ((e.status & 0xF0) == 0xB0 && e.a == 74) {
            slide.push_back(e);
            lastSlide = i;
          }
          if ((e.status & 0xF0) == 0xB0 && e.a == 10)
            pan.push_back(e);
          if ((e.status & 0xF0) == 0x90 && e.a == 62)
            secondNote = i;
        }
        int highest = 0;
        for (auto &e : slide)
          highest = std::max(highest, int(e.b));
        const auto pressure = of(sink, 0xD0);
        require(slide.size() > 20 && slide.front().b == 0 && highest >= 120 && slide.back().b == 64 && lastSlide < secondNote, "Slide follows its line, and is back in the middle before the next note");
        require(pan.size() == 2 && pan.front().b == 127 && pan.back().b == 64, "Pan is sent once for a level line and centred for the next note");
        require(pressure.size() == 2 && pressure.front().a == 64 && pressure.back().a == 0, "Pressure left by one note is taken off for the next");
        Sink after;
        run(player, clip, after, 4, 4.1, false);
        require(of(after, 0xB0).empty() && of(after, 0xD0).empty(), "Stopping sends nothing for channels already at rest");
      }
      {
        // One channel per note: two notes of a chord bend apart.
        Clip clip;
        clip.loop = false;
        clip.mode = Mode::Mpe;
        clip.range = 48;
        Note low, high;
        low.start = high.start = 0;
        low.length = high.length = 2;
        low.pitch = 60;
        high.pitch = 64;
        low.bend = {{1, -1}};
        high.bend = {{1, 2}};
        clip.notes = {low, high};
        Player player;
        Sink sink;
        run(player, clip, sink, 0, 1.5);
        const auto ons = of(sink, 0x90), ccs = of(sink, 0xB0);
        require(ons.size() == 2 && (ons[0].status & 15) != (ons[1].status & 15) && (ons[0].status & 15) >= 1 && (ons[1].status & 15) >= 1,
                "Each note of the chord gets a member channel of its own, never the master channel");
        require(ccs.size() == 3 + 15 * 4 && (ccs[0].status & 15) == 0 && ccs[1].a == 100 && ccs[1].b == 6 && ccs[2].a == 6 && ccs[2].b == 15 && ccs[5].b == 48,
                "The zone and the bend range of its fifteen channels are announced");
        int lowBend = 8192, highBend = 8192;
        for (auto &e : of(sink, 0xE0))
          ((e.status & 15) == (ons[0].status & 15) ? lowBend : highBend) = e.a | (e.b << 7);
        require(lowBend < 8192 - 150 && highBend > 8192 + 300 && std::abs(sink.heard[size_t((ons[0].status & 15) - 1)] + 1) < .02f &&
                    std::abs(sink.heard[size_t((ons[1].status & 15) - 1)] - 2) < .02f,
                "One falls a semitone while the other rises two, each on its channel");
        // Sixteen notes at once: fifteen channels, the first note gives way.
        Clip many;
        many.loop = false;
        many.mode = Mode::Mpe;
        for (int i = 0; i < 16; ++i) {
          Note n;
          n.start = .01 * i;
          n.length = 4;
          n.pitch = 40 + i;
          many.notes.push_back(n);
        }
        Player crowd;
        Sink heard;
        run(crowd, many, heard, 0, 1);
        const auto ended = of(heard, 0x80);
        require(of(heard, 0x90).size() == 16 && ended.size() == 1 && ended[0].a == 40 && crowd.sounding() == 15, "A sixteenth note takes the channel of the one that started first");
      }
      {
        // A looping clip: a note that runs past the end is cut there and starts again next round.
        Clip clip;
        clip.length = 4;
        clip.sendRange = false;
        Note n;
        n.start = 3.5;
        n.length = 1;
        n.pitch = 67;
        clip.notes.push_back(n);
        Player player;
        Sink sink;
        run(player, clip, sink, 0, 8.25);
        const auto ons = of(sink, 0x90), offs = of(sink, 0x80);
        require(ons.size() == 2 && offs.size() == 2 && std::abs(ons[0].sample - 84000) <= 1 && std::abs(offs[0].sample - 96000) <= 32 && std::abs(ons[1].sample - 180000) <= 1 &&
                    std::abs(offs[1].sample - 192000) <= 32,
                "The clip repeats every four beats and no note hangs over the seam");
        // The host jumps: everything that sounds ends first.
        Sink jump;
        run(player, clip, jump, 3.6, 3.7);
        require(of(jump, 0x90).empty(), "A note is not started in its middle");
        Sink again;
        run(player, clip, again, 3.4, 3.6);
        Sink far;
        run(player, clip, far, 20, 20.1);
        require(of(again, 0x90).size() == 1 && !far.events.empty() && (far.events[0].status & 0xF0) == 0x80 && player.sounding() == 0, "A jump of the transport ends the notes that sound");
        // An edited clip takes over while notes sound: they end on time and are not bent by lines that are not theirs.
        Sink edit;
        run(player, clip, edit, 7.4, 7.6);
        require(player.sounding() == 1, "A note sounds");
        Clip edited = clip;
        edited.notes[0].bend = {{.05, 2}};
        player.orphan();
        run(player, edited, edit, 7.6, 8.1);
        require(of(edit, 0xE0).empty() && of(edit, 0x80).size() == 1 && player.sounding() == 0, "A note that sounds while the clip is replaced ends on time and keeps its pitch");
      }
    }
    {
      // One track, a group of tracks, or the whole song (rules 18). On a bus the sum of several
      // tracks is mixed: headroom, the tone of the sum, what builds up where the tracks overlap,
      // one gentle compressor over all of it. Nothing of a single voice or instrument is applied.
      const auto has = [](const Plan &plan, const char *words) {
        for (auto &r : plan.reasons)
          if (r.find(words) != std::string::npos)
            return true;
        return false;
      };
      // A band playing together: bass and kick below 150 Hz, a full low-mid, a falling top.
      std::array<float, bands> band = flat(-80);
      for (int b = 0; b < bands; ++b)
        band[b] = bandHz(b) < 150 ? -18 : bandHz(b) < 500 ? -22 : -26 - float(std::log2(bandHz(b) / 500.) * 3.5);
      Features sum = synthetic(-16, -1, 12, band, .08f, .7f);
      sum.transientDensity = 3;
      sum.activity = .95f;
      sum.lowCorrelation = .9f;
      Context track, song, group, voices;
      song.scope = MixScope::Song;
      group.scope = MixScope::Group;
      group.kind = MixKind::Instrument;
      voices.scope = MixScope::Group;
      voices.kind = MixKind::Vocal;
      const Plan whole = decideTrack(sum, song), part = decideTrack(sum, group), one = decideTrack(sum, track);
      require(has(whole, "Mixing the whole song") && has(whole, "the loudness to Auto Master") && !has(one, "Mixing the whole song") && !has(one, "Mixing a group"),
              "Only an instance on the song bus mixes the whole song");
      require(std::abs(whole.settings.gainDb - (-limits::trackHeadroomDb + 1)) < .01f && whole.limited && has(whole, "headroom for Auto Master"),
              "The song is left with six decibels of headroom for the master");
      require(std::abs(part.settings.gainDb + 2) < .01f && has(part, "Mixing a group of instruments") && has(part, "headroom on the bus"), "A group bus keeps three");
      require(whole.settings.ratio >= 1.15f && whole.settings.ratio <= 1.7f && whole.settings.attack == 30 && has(whole, "Held together"), "One gentle compressor holds the sum together");
      require(whole.settings.lowMono && whole.settings.target == Settings{}.target && whole.settings.ceiling == Settings{}.ceiling, "The low end of the song is kept mono; loudness and ceiling are not this plugin's");
      require(whole.settings.rider == 0 && whole.settings.deess == 0 && whole.settings.liveKind == 0 && whole.settings.leadRideDb == 0 && whole.settings.unmaskDb == 0 && whole.settings.voiceDuckDb == 0 &&
                  whole.settings.kickDuckDb == 0 && !whole.settings.declick && whole.settings.space == 0,
              "Nothing that belongs to one track, or to the interplay of the tracks, is applied on a bus");
      const size_t slot = size_t(std::max_element(whole.settings.dynamicDepth.begin(), whole.settings.dynamicDepth.begin() + 3) - whole.settings.dynamicDepth.begin());
      require(whole.settings.dynamicDepth[slot] >= 1.5f && whole.settings.dynamicDepth[slot] <= 3 && whole.settings.dynamicHz[slot] == 90 && has(whole, "only while they hit together"),
              "Drums and bass in one sum: the low end gives way only while they pile up");
      Features calm = sum;
      calm.transientDensity = .2f;
      require(!has(decideTrack(calm, song), "only while they hit together"), "Without onsets nothing piles up");
      // What builds up where the tracks overlap.
      Features thick = sum;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) >= 200 && bandHz(b) <= 500)
          thick.spectrum[b] += 9;
      const Plan eased = decideTrack(thick, song);
      require(lowMidExcessDb(thick) > 5 && eased.settings.bodyDb < -.5f && eased.settings.bodyDb >= -limits::maxTrackCutDb && has(eased, "Where the tracks overlap"),
              "A low-mid build-up between the tracks is eased, by no more than a track cut");
      // The tone of the sum against the limits the master uses, a third of the way.
      Features heavy = sum;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) < 180)
          heavy.spectrum[b] += 10;
      const Plan lighter = decideTrack(heavy, song);
      require(lighter.settings.lowDb < 0 && lighter.settings.lowDb >= -limits::maxTrackCutDb && has(lighter, "heavy in the low end"), "A sum that is heavy in the low end is eased there");
      Features dull = sum;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) > 300)
          dull.spectrum[b] -= float(std::log2(bandHz(b) / 300.) * 6);
      const Plan brighter = decideTrack(dull, song);
      require(brighter.settings.highDb > 0 && brighter.settings.highDb <= limits::maxTrackCutDb && has(brighter, "Together the tracks are dark"), "A dark sum is opened a little");
      Features thin = sum;
      for (int b = 0; b < bands; ++b)
        if (bandHz(b) < 180)
          thin.spectrum[b] -= 30;
      require(decideTrack(thin, song).settings.lowDb > 0 && decideTrack(thin, group).settings.lowDb == 0, "A thin song gets low end; a group that has none (guitars, keys) is left as it is");
      // A sum whose sides cancel.
      Features against = sum;
      against.correlation = -.3f;
      require(decideTrack(against, song).settings.width == .9f, "A sum whose sides work against each other is narrowed");
      // A group of voices: no bass to mono, a filter under the lowest voice, de-essing when the group hisses.
      std::array<float, bands> choir = flat(-80);
      for (int b = 0; b < bands; ++b)
        choir[b] = bandHz(b) > 160 && bandHz(b) < 5000 ? -28 - float(std::abs(std::log2(bandHz(b) / 800.)) * 5) : bandHz(b) >= 5000 && bandHz(b) < 10000 ? -24 : -78;
      Features sung = synthetic(-20, -8, 14, choir, .2f, .6f);
      sung.transientDensity = 1;
      const Plan together = decideTrack(sung, voices);
      require(has(together, "Mixing a group of voices") && together.settings.gainDb == 0 && !together.settings.lowMono && together.settings.hpf > 30 && together.settings.hpf <= 90,
              "A group of voices keeps its level and is filtered under its lowest voice");
      require(sibilanceRatio(sung) > .12f && together.settings.deess > 0 && together.settings.deess <= .5f && has(together, "de-essing"), "Voices that hiss together are de-essed together");
      require(together.settings.ratio <= 2 && together.settings.attack == 15 && together.settings.rider == 0 && !together.settings.declick && together.settings.liveKind == 0 && together.settings.breathDb == 0,
              "The group is held together; phrase riding, click repair and breath control stay with the single voices");
      require(!has(together, "only while they hit together") && decideTrack(sung, group).settings.deess == 0, "A group of instruments is not de-essed, a group of voices has no kick");
      // The whole song is neither a voice nor one instrument, whatever was chosen before.
      Context sungSong = voices;
      sungSong.scope = MixScope::Song;
      require(has(decideTrack(sung, sungSong), "Mixing the whole song") && decideTrack(sung, sungSong).settings.deess == 0, "The whole song is no group of voices");
      // One track decides as it always did.
      const Plan before = decideTrack(sum, Context{});
      require(one.settings.gainDb == before.settings.gainDb && one.reasons == before.reasons && one.rules == rulesVersion && rulesVersion == 18, "One track is decided as before (rules 18 add the bus)");
      require(!decideTrack(Features{}, song).reasons.empty() && decideTrack(Features{}, song).settings.gainDb == 0, "Without audio a bus waits, like a track");
    }
    {
      // Auto Compose's own piano (Piano.h): it sounds at the pitch of its key, dies away, is duller
      // when played softly, is damped when the key is let go, and follows a bend note by note.
      using namespace piano;
      const double sr = 48000;
      // How much of `hz` a stretch of samples holds (one bin of a Fourier transform).
      const auto amount = [&](const std::vector<float> &x, size_t from, size_t count, double hz) {
        double re = 0, im = 0;
        for (size_t i = 0; i < count; ++i) {
          const double w = .5 - .5 * std::cos(2 * pi * double(i) / double(count));
          re += w * x[from + i] * std::cos(2 * pi * hz * double(i) / sr);
          im += w * x[from + i] * std::sin(2 * pi * hz * double(i) / sr);
        }
        return 4 * std::sqrt(re * re + im * im) / double(count);
      };
      const auto play = [&](Piano &p, double seconds) {
        std::vector<float> l(size_t(sr * seconds), 0.f), r(l.size(), 0.f);
        for (size_t at = 0; at < l.size(); at += 256)
          p.render(l.data() + at, r.data() + at, int(std::min<size_t>(256, l.size() - at)));
        for (size_t i = 0; i < l.size(); ++i)
          l[i] = .5f * (l[i] + r[i]);
        return l;
      };
      const auto peak = [](const std::vector<float> &x, size_t from, size_t count) {
        float m = 0;
        for (size_t i = from; i < from + count; ++i)
          m = std::max(m, std::abs(x[i]));
        return m;
      };
      Piano p;
      p.prepare(sr);
      require(p.active() == 0 && peak(play(p, .05), 0, 2400) == 0, "The piano is silent until a key is played");
      p.noteOn(1, 69, .8f);
      auto a4 = play(p, 3);
      require(peak(a4, 0, 9600) > .02f && peak(a4, 0, a4.size()) < .6f, "A note sounds at a level that leaves room for a chord");
      require(amount(a4, 2400, 9600, 440) > 8 * amount(a4, 2400, 9600, 415) && amount(a4, 2400, 9600, 440) > 8 * amount(a4, 2400, 9600, 466), "A4 sounds at 440 Hz");
      require(amount(a4, 2400, 9600, 440) > 2 * amount(a4, 120000, 9600, 440) && amount(a4, 120000, 9600, 440) > 0, "A held note dies away but is still there after two and a half seconds");
      const double second = 880 * std::sqrt(1 + 4 * 6.e-5 * std::exp(29 * .086));
      require(amount(a4, 2400, 9600, second) / amount(a4, 2400, 9600, 440) > 1.3 * amount(a4, 120000, 9600, second) / amount(a4, 120000, 9600, 440), "The upper partials die away first");
      p.noteOff(1);
      auto let = play(p, 1.5);
      require(peak(let, 24000, 4800) < .002f && peak(let, size_t(sr), 4800) < 1.e-4f, "Letting go of the key damps the note");
      require(p.active() == 0, "A note that has died away frees its voice");
      // Soft and hard.
      const auto brightness = [&](float velocity) {
        Piano q;
        q.prepare(sr);
        q.noteOn(1, 57, velocity);
        auto x = play(q, .4);
        return std::pair<double, double>{amount(x, 2400, 9600, 220), amount(x, 2400, 9600, 880 * std::sqrt(1 + 16 * 6.e-5 * std::exp(17 * .086)))};
      };
      const auto soft = brightness(.2f), hard = brightness(1.f);
      require(hard.first > 3 * soft.first && hard.second / hard.first > 2 * soft.second / soft.first, "A hard note is louder and brighter than a soft one");
      // A bend moves one note and leaves its neighbour alone.
      p.noteOn(1, 69, .8f);
      p.noteOn(2, 60, .8f);
      p.bend(1, 12);
      auto bent = play(p, .5);
      require(amount(bent, 9600, 9600, 880) > 6 * amount(bent, 9600, 9600, 440) && amount(bent, 9600, 9600, 261.63) > 6 * amount(bent, 9600, 9600, 523.25) * .2,
              "A bend of an octave moves that note to 880 Hz while the other stays on its key");
      p.noteOn(1, 72, .8f); // the same name again: the old note is let go under the new one
      require(p.active() == 3, "A name that is played again lets its first note go");
      p.allOff(true);
      require(p.active() == 0, "All notes can be cut");
      // More keys than voices.
      for (int i = 0; i < 44; ++i)
        p.noteOn(100 + i, 40 + i, .9f);
      auto many = play(p, .2);
      require(p.active() == maxVoices && std::isfinite(peak(many, 0, many.size())) && peak(many, 0, many.size()) < 4, "A fist of keys takes the voices there are and stays finite");
      p.allOff();
      play(p, 2);
      // The top of the keyboard has no dampers; a bend beyond what the sample rate carries is harmless.
      Piano top;
      top.prepare(sr);
      top.noteOn(1, 96, .9f);
      top.noteOff(1);
      auto rings = play(top, .3);
      require(peak(rings, 9600, 2400) > .001f, "The top octave rings on when its key is let go");
      top.noteOn(2, 100, .9f, 48);
      auto far = play(top, .1);
      require(std::isfinite(peak(far, 0, far.size())) && peak(far, 0, far.size()) < 1, "A note bent beyond hearing stays finite");
    }
    {
      // The instrument rack (Rack.h): the clip, heard one channel per note, becomes what one
      // instrument can take: MPE as it is, one pitch wheel for all, or one copy of the instrument per note.
      using namespace rack;
      struct Out {
        struct E {
          int copy, sample, status, a, b;
        };
        std::vector<E> events;
        void emit(int copy, int sample, uint8_t status, uint8_t a, uint8_t b) { events.push_back({copy, sample, status, a, b}); }
        std::vector<E> of(int kind) const {
          std::vector<E> out;
          for (auto &e : events)
            if ((e.status & 0xF0) == kind)
              out.push_back(e);
          return out;
        }
        int bendOf(const E &e) const { return e.a | (e.b << 7); }
      };
      const auto bendUp = [](float semitones) { return bend14(semitones, heardRange); };
      // A bend passes through two roundings (48 semitones in 14 bits, then the instrument's range): within a cent.
      const auto close = [](int value, int wanted) { return std::abs(value - wanted) <= 16; };
      const auto send = [](Feed &f, Out &o, int sample, int status, int a, int b) { f.midi(o, sample, uint8_t(status), uint8_t(a), uint8_t(b)); };
      const auto sendBend = [&](Feed &f, Out &o, int sample, int channel, float semitones) {
        const int v = bendUp(semitones);
        send(f, o, sample, 0xE0 | channel, v & 0x7F, (v >> 7) & 0x7F);
      };
      require(std::abs(semitonesOf(bend14(7, heardRange)) - 7) < .01f && semitonesOf(8192) == 0 && bend14(2, 2) == 16383 && bend14(-2, 2) == 0 && bend14(1, 2) == 12288, "Bends are carried as semitones and written for the range of the instrument");
      {
        // MPE: the stream as it is, after the instrument was told of the zone and its range.
        Feed f;
        Out o, quiet;
        Spec spec;
        spec.bend = Bend::Mpe;
        spec.bit = 2;
        f.set(quiet, spec);
        sendBend(f, o, 10, 3, 5);
        send(f, o, 10, 0x93, 60, 100);
        require(o.events.size() == 3 + 15 * 4 + 2 && o.events[0].status == 0xB0 && o.events[0].a == 101 && o.events[2].a == 6 && o.events[2].b == 15, "An MPE instrument is first told of a zone of fifteen channels");
        require(o.events[3 + 4].status == 0xB2 && o.events[3 + 2].a == 6 && o.events[3 + 2].b == 48, "Each of its channels bends 48 semitones");
        const auto &b = o.events[o.events.size() - 2], &n = o.events.back();
        require(b.status == 0xE3 && close(o.bendOf(b), bendUp(5)) && n.status == 0x93 && n.a == 60 && n.b == 100 && n.copy == 0 && f.sounding() == 1, "A note keeps its channel and its bend goes before it");
        Out off;
        send(f, off, 99, 0x83, 60, 0);
        require(off.events.size() == 1 && off.events[0].status == 0x83 && f.sounding() == 0, "It ends on the same channel");
      }
      {
        // One pitch wheel: the note that started last sets it, and hands it back when it ends.
        Feed f;
        Out o, quiet;
        Spec spec;
        spec.bend = Bend::Wheel;
        spec.range = 2;
        f.set(quiet, spec);
        sendBend(f, o, 0, 1, 2);
        send(f, o, 0, 0x91, 60, 90);
        require(o.events.size() == 4 + 2 && o.events[2].a == 6 && o.events[2].b == 2 && o.events[4].status == 0xE0 && close(o.bendOf(o.events[4]), 16383) && o.events[5].status == 0x90 && o.events[5].a == 60,
                "An instrument with one wheel is told its range, then the bend of the note, then the note, all on one channel");
        Out second;
        sendBend(f, second, 50, 2, 0);
        send(f, second, 50, 0x92, 64, 90);
        require(second.events.size() == 2 && second.events[0].status == 0xE0 && close(second.bendOf(second.events[0]), 8192) && second.events[1].a == 64, "The note that starts last brings its own bend");
        Out ignored;
        sendBend(f, ignored, 60, 1, 1);
        require(ignored.events.empty(), "The bend of an earlier note is not sent while a later one sounds");
        Out moved;
        sendBend(f, moved, 70, 2, -1);
        send(f, moved, 71, 0xD2, 80, 0);
        send(f, moved, 72, 0xB2, 74, 100);
        require(moved.events.size() == 3 && close(moved.bendOf(moved.events[0]), 4096) && moved.events[1].status == 0xD0 && moved.events[1].a == 80 && moved.events[2].status == 0xB0 && moved.events[2].a == 74 && moved.events[2].b == 100,
                "Bend, pressure and slide of the last note go to the one channel");
        Out back;
        send(f, back, 80, 0x82, 64, 0);
        require(back.events.size() == 4 && back.events[0].status == 0x80 && back.events[0].a == 64 && close(back.bendOf(back.events[1]), 12288) && back.events[2].status == 0xD0 && back.events[2].a == 0 && back.events[3].b == 64,
                "When it ends, the note that is left gets its own bend, pressure and slide back");
        Out wide;
        sendBend(f, wide, 90, 1, 30);
        require(close(wide.bendOf(wide.events[0]), 16383), "A bend wider than the instrument's range stops at the range");
        Out end;
        f.stop(end, 100);
        require(end.of(0x80).size() == 1 && end.of(0xE0).size() == 1 && close(end.bendOf(end.of(0xE0)[0]), 8192) && f.sounding() == 0, "Stopping ends the notes and centres the wheel");
      }
      {
        // Copies: one note to a copy of the instrument, each with its own wheel.
        Feed f;
        Out o, quiet;
        Spec spec;
        spec.bend = Bend::Copies;
        spec.copies = 3;
        spec.range = 12;
        f.set(quiet, spec);
        sendBend(f, o, 0, 1, 12);
        send(f, o, 0, 0x91, 60, 100);
        sendBend(f, o, 0, 2, -6);
        send(f, o, 0, 0x92, 64, 100);
        send(f, o, 0, 0x93, 67, 100);
        const auto ons = o.of(0x90), bends = o.of(0xE0);
        require(ons.size() == 3 && ons[0].copy == 0 && ons[1].copy == 1 && ons[2].copy == 2 && ons[0].status == 0x90 && ons[2].status == 0x90, "Three notes go to three copies, each on the first channel");
        require(bends.size() == 2 && bends[0].copy == 0 && close(o.bendOf(bends[0]), 16383) && bends[1].copy == 1 && close(o.bendOf(bends[1]), 4096), "Each copy gets the bend of its own note");
        require(o.of(0xB0).size() == 3 * 4, "Every copy is told its bend range");
        Out fourth;
        send(f, fourth, 10, 0x94, 72, 100);
        require(fourth.events.size() == 3 && fourth.events[0].status == 0x80 && fourth.events[0].a == 60 && fourth.events[0].copy == 0 && close(fourth.bendOf(fourth.events[1]), 8192) && fourth.events[2].a == 72 && fourth.events[2].copy == 0,
                "A fourth note takes the copy of the note that started first, which ends");
        Out late;
        sendBend(f, late, 20, 2, 6);
        require(late.events.size() == 1 && late.events[0].copy == 1 && close(late.bendOf(late.events[0]), 12288), "A bend that moves reaches the copy its note is on");
        Out freed;
        send(f, freed, 30, 0x82, 64, 0);
        send(f, freed, 31, 0x95, 50, 100);
        require(freed.of(0x90)[0].copy == 1, "A copy that is free takes the next note");
        // Fewer copies: what sounds ends, and the instrument is told again.
        Out fewer;
        spec.copies = 1;
        f.set(fewer, spec);
        require(fewer.of(0x80).size() == 3 && f.sounding() == 0, "A change of the number of copies ends what sounds");
      }
      {
        // Keys, velocities, transposition, routing, and what is played from outside.
        Feed f;
        Out quiet;
        Spec spec;
        spec.bend = Bend::Wheel;
        spec.sendRange = false;
        spec.loKey = 60;
        spec.hiKey = 72;
        spec.loVel = 40;
        spec.transpose = 12;
        spec.bit = 1u << 3;
        f.set(quiet, spec);
        Out o;
        send(f, o, 0, 0x91, 59, 100);
        send(f, o, 0, 0x92, 73, 100);
        send(f, o, 0, 0x93, 64, 30);
        require(o.events.empty() && f.sounding() == 0, "Notes outside the layer's keys or velocities are not played");
        send(f, o, 0, 0x94, 64, 100);
        require(o.events.size() == 1 && o.events[0].a == 76, "A note inside them is transposed");
        spec.transpose = 0;
        f.set(quiet, spec);
        Out off;
        send(f, off, 5, 0x84, 64, 0);
        require(off.events.size() == 1 && off.events[0].status == 0x80 && off.events[0].a == 76, "It ends as the key it was played as, whatever the transposition is by then");
        Out routed;
        f.source(0, 1u << 4);
        send(f, routed, 6, 0x91, 64, 100);
        require(routed.events.empty(), "A note routed to another layer is not played");
        f.source(0, (1u << 4) | (1u << 3));
        send(f, routed, 7, 0x91, 64, 100);
        f.source(1, 0);
        send(f, routed, 7, 0x92, 65, 100);
        require(routed.of(0x90).size() == 2, "A note routed here, or to every layer, is");
        f.stop(quiet);
        spec.transpose = 7;
        f.set(quiet, spec);
        Out live;
        f.live(live, 0, 0x90, 60, 100);
        f.live(live, 0, 0x90, 59, 100);
        f.live(live, 1, 0xB0, 64, 127);
        spec.transpose = 0;
        f.set(quiet, spec);
        f.live(live, 2, 0x80, 60, 0);
        require(live.events.size() == 3 && live.events[0].a == 67 && live.events[1].a == 64 && live.events[2].status == 0x80 && live.events[2].a == 67, "What is played from outside keeps to the layer's keys, is transposed, and a pedal passes");
        f.live(live, 3, 0x91, 62, 90);
        Out let;
        f.liveOff(let);
        require(let.events.size() == 1 && let.events[0].status == 0x81 && let.events[0].a == 62, "Keys held from outside can all be let go");
      }
      {
        // The player tells a feed which note a channel is about to play, so a part reaches only its instruments.
        bend::Clip clip;
        clip.length = 4;
        clip.loop = false;
        bend::Note lead, bass;
        lead.start = 0;
        lead.pitch = 72;
        lead.route = 1u << 1;
        lead.bend = {{.5, 2}};
        bass.start = 0;
        bass.pitch = 36;
        bass.route = 1u << 2;
        clip.notes = {lead, bass};
        clip.sort();
        struct Both {
          Feed one, two;
          Out a, b;
          const bend::Clip &clip;
          void midi(int sample, uint8_t status, uint8_t x, uint8_t y) {
            one.midi(a, sample, status, x, y);
            two.midi(b, sample, status, x, y);
          }
          void source(int slot, int index) {
            one.source(slot, clip.notes[size_t(index)].route);
            two.source(slot, clip.notes[size_t(index)].route);
          }
          void voice(int, bool, int, float) {}
          void pitch(int, float) {}
        } both{{}, {}, {}, {}, clip};
        Out quiet;
        Spec first, second;
        first.bit = 1u << 1;
        first.bend = Bend::Mpe;
        second.bit = 1u << 2;
        second.range = 2;
        both.one.set(quiet, first);
        both.two.set(quiet, second);
        bend::Player player;
        player.playAs({true, bend::Mode::Mpe, heardRange, false, 1});
        player.setControlInterval(32);
        player.render(clip, 0, 120. / 60 / 48000, 48000, 120, true, both);
        const auto leadOns = both.a.of(0x90), bassOns = both.b.of(0x90);
        require(leadOns.size() == 1 && leadOns[0].a == 72 && bassOns.size() == 1 && bassOns[0].a == 36 && bassOns[0].status == 0x90, "Each part sounds on the instrument it is routed to");
        require(both.a.of(0xE0).size() > 20 && both.b.of(0xE0).empty(), "The bend of the lead does not reach the bass");
        require(both.a.of(0x80).size() == 1 && both.b.of(0x80).size() == 1 && both.one.sounding() == 0, "Both end");
        // The same clip for the host is still what the clip says: one channel, its own range.
        clip.channel = 5;
        clip.range = 2;
        struct Plain {
          std::vector<int> status;
          void midi(int, uint8_t s, uint8_t, uint8_t) { status.push_back(s); }
          void voice(int, bool, int, float) {}
          void pitch(int, float) {}
        } plain;
        bend::Player host;
        host.render(clip, 0, 120. / 60 / 48000, 4800, 120, true, plain);
        require(std::count(plain.status.begin(), plain.status.end(), 0x94) == 2, "The host is still sent the clip on its one channel");
      }
    }
    {
      // ---- 3.1.0: a drawn LFO, a controller lane, a wheel that is not left bent, and listening for MPE.
      using namespace autoaudio;
      {
        bend::Vibrato vib;
        vib.depth = 100;
        vib.rate = 1;
        vib.sync = true;
        vib.fade = 0;
        vib.shape = 4;
        vib.wave = {0, 1, 0, -1};
        require(std::abs(bend::vibratoAt(vib, .25, 120) - 1.f) < 1.e-4f && std::abs(bend::vibratoAt(vib, .125, 120) - .5f) < 1.e-4f && std::abs(bend::vibratoAt(vib, .75, 120) + 1.f) < 1.e-4f,
                "A drawn LFO follows the values it was given, with straight lines between them");
        require(std::abs(bend::vibratoAt(vib, .875, 120) + .5f) < 1.e-4f && std::abs(bend::vibratoAt(vib, 1.25, 120) - 1.f) < 1.e-4f, "Its last value joins its first, and every cycle is the same");
        vib.wave.clear();
        require(bend::vibratoAt(vib, .25, 120) == 0.f, "A drawn LFO with nothing drawn is silent");
      }
      struct Line {
        struct Event {
          int sample;
          uint8_t status, a, b;
        };
        std::vector<Event> events;
        int base = 0;
        void midi(int sample, uint8_t status, uint8_t a, uint8_t b) { events.push_back({base + sample, status, a, b}); }
        void voice(int, bool, int, float) {}
        void pitch(int, float) {}
        std::vector<Event> controller(int number) const {
          std::vector<Event> out;
          for (auto &e : events)
            if ((e.status & 0xF0) == 0xB0 && e.a == number)
              out.push_back(e);
          return out;
        }
        int noteOn(int key) const {
          for (auto &e : events)
            if ((e.status & 0xF0) == 0x90 && e.a == key)
              return e.sample;
          return -1;
        }
      };
      {
        // One more controller, drawn per note: expression (11) rests full up.
        bend::Clip clip;
        clip.loop = false;
        clip.sendRange = false;
        clip.ccNumber = 11;
        bend::Note a, b;
        a.start = 0;
        a.length = 1;
        a.pitch = 60;
        a.cc = {{0, .25f}, {1, 1}};
        b.start = 2;
        b.length = 1;
        b.pitch = 62;
        clip.notes = {a, b};
        clip.sort();
        bend::Player player;
        Line line;
        const double perSample = 2. / 48000;
        for (int at = 0; at < 96000; at += 512) {
          line.base = at;
          player.render(clip, at * perSample, perSample, 512, 120, true, line);
        }
        const auto cc = line.controller(11);
        require(!cc.empty() && cc.front().b == 32 && cc.front().sample <= line.noteOn(60), "A note that draws the clip's controller starts on its line, before the note");
        bool rising = true;
        int top = 0, firstRest = -1;
        for (size_t i = 0; i < cc.size(); ++i) {
          if (cc[i].sample < 24000) {
            rising = rising && (i == 0 || cc[i].b >= cc[i - 1].b);
            top = std::max(top, int(cc[i].b));
          } else if (firstRest < 0)
            firstRest = int(i);
        }
        require(rising && top >= 126 && cc.size() > 40, "The controller follows the line while the note sounds");
        require(firstRest < 0 || (cc[size_t(firstRest)].b == 127 && cc[size_t(firstRest)].sample <= line.noteOn(62)), "A note without a line finds the controller at rest");
        require(line.controller(1).empty() && line.controller(74).size() <= 1, "No other controller is touched");
        // The modulation wheel rests at zero: the next note puts it back there.
        clip.ccNumber = 1;
        bend::Player wheel;
        Line second;
        for (int at = 0; at < 144000; at += 512) {
          second.base = at;
          wheel.render(clip, at * perSample, perSample, 512, 120, true, second);
        }
        const auto mod = second.controller(1);
        require(!mod.empty() && mod.back().b == 0 && mod.back().sample <= second.noteOn(62) && mod.back().sample >= 24000, "The modulation wheel is put back to zero for the note that does not draw it");
        Line stopped;
        bend::Player third;
        third.render(clip, 0, perSample, 12000, 120, true, stopped);
        third.render(clip, .5, perSample, 512, 120, false, stopped);
        require(!stopped.controller(1).empty() && stopped.controller(1).back().b == 0, "Stopping puts the controller back to rest");
      }
      struct Copies {
        struct Event {
          int copy, sample;
          uint8_t status, a, b;
        };
        std::vector<Event> events;
        void emit(int copy, int sample, uint8_t status, uint8_t a, uint8_t b) { events.push_back({copy, sample, status, a, b}); }
        int count(int kind, int a = -1) const {
          int n = 0;
          for (auto &e : events)
            n += (e.status & 0xF0) == kind && (a < 0 || e.a == a);
          return n;
        }
      };
      {
        rack::Feed feed;
        rack::Spec spec;
        spec.bend = rack::Bend::Wheel;
        spec.range = 2;
        spec.extra = 11;
        spec.more[1] = 2; // 3.2.0: the clip's further controllers
        Copies sink;
        feed.set(sink, spec);
        feed.midi(sink, 0, 0xB1, 11, 40);
        feed.midi(sink, 0, 0x91, 60, 100);
        feed.midi(sink, 10, 0xB1, 11, 90);
        require(sink.count(0xB0, 11) == 2 && sink.events.back().b == 90 && (sink.events.back().status & 0x0F) == 0, "A layer on its pitch wheel is passed the clip's controller on its one channel");
        feed.midi(sink, 12, 0xB1, 2, 55);
        feed.midi(sink, 12, 0xB1, 3, 77);
        require(sink.count(0xB0, 2) == 1 && sink.events.back().b == 55 && sink.count(0xB0, 3) == 0, "and a further controller of the clip the same way; one the clip does not draw is not");
        feed.midi(sink, 20, 0x81, 60, 0);
        const int before = sink.count(0xE0);
        const int v = rack::bend14(1, rack::heardRange);
        feed.midi(sink, 30, 0xE1, uint8_t(v & 0x7F), uint8_t((v >> 7) & 0x7F));
        require(sink.count(0xE0) == before + 1, "With nothing sounding, a bend still reaches the instrument");
        feed.midi(sink, 40, 0xE1, 0, 64);
        const auto &last = sink.events.back();
        require((last.status & 0xF0) == 0xE0 && (last.a | (last.b << 7)) == 8192, "so a wheel is not left bent for what is played next");
        const int told = sink.count(0xB0, 101);
        feed.again(sink, 50);
        feed.midi(sink, 60, 0x91, 62, 100);
        require(sink.count(0xB0, 101) == told + 1, "A feed that is told to start again tells the instrument its bend range again");
        feed.stop(sink, 70);
        bool rested = false;
        for (auto &e : sink.events)
          rested = rested || (e.sample == 70 && (e.status & 0xF0) == 0xB0 && e.a == 11 && e.b == 127);
        require(rested, "Stopping puts the clip's controller back to rest on the instrument");
        rack::Feed mpe;
        spec.bend = rack::Bend::Mpe;
        Copies own;
        mpe.set(own, spec);
        mpe.midi(own, 0, 0xB3, 11, 77);
        require(own.events.back().status == 0xB3 && own.events.back().a == 11 && own.events.back().b == 77, "With MPE the controller stays on the note's own channel");
      }
      {
        // Listening for MPE. Made-up instruments: one that bends every channel by itself and keeps
        // to the range it is told, one with a single pitch wheel, one that keeps to two semitones
        // whatever it is told, one that bends by itself but keeps a range of 24, one that plays on
        // its first channel only, one that is silent and one that makes noise.
        struct Synth {
          int kind = 0;          // 0 per note, 1 one wheel, 3 silent, 4 noise
          double own = 0;        // > 0: the range it keeps, whatever it is told
          bool firstOnly = false;
          bool saw = false;      // a tone with overtones, as most instruments have
          int64_t wakes = 0, rendered = 0; // silent until so many samples have been asked of it (an instrument that is still starting)
          double rate = 48000;
          struct Voice {
            int channel, key;
            double phase;
          };
          std::vector<Voice> voices;
          std::array<double, 16> bend{}, range{};
          std::array<int, 16> msb{}, lsb{};
          double wheel = 0;
          int zone = -1, sent = 0;
          uint32_t seed = 7;
          std::vector<std::array<uint8_t, 3>> queue;
          Synth() {
            range.fill(2);
            msb.fill(127);
            lsb.fill(127);
          }
          void send(uint8_t status, uint8_t a, uint8_t b) { queue.push_back({status, a, b}); }
          void take(const std::array<uint8_t, 3> &m) {
            ++sent;
            const int kindOf = m[0] & 0xF0, channel = m[0] & 0x0F;
            const size_t c = size_t(channel);
            if (kindOf == 0x90 && m[2] > 0) {
              if (!firstOnly || channel == 0)
                voices.push_back({channel, m[1], 0});
            } else if (kindOf == 0x80 || kindOf == 0x90)
              voices.erase(std::remove_if(voices.begin(), voices.end(), [&](const Voice &v) { return v.channel == channel && v.key == m[1]; }), voices.end());
            else if (kindOf == 0xE0) {
              const int v = m[1] | (m[2] << 7);
              const double semis = double(v - 8192) / 8191. * (own > 0 ? own : range[c]);
              bend[c] = semis;
              wheel = semis;
            } else if (kindOf == 0xB0 && m[1] == 101)
              msb[c] = m[2];
            else if (kindOf == 0xB0 && m[1] == 100)
              lsb[c] = m[2];
            else if (kindOf == 0xB0 && m[1] == 6) {
              if (msb[c] == 0 && lsb[c] == 0)
                range[c] = m[2];
              else if (msb[c] == 0 && lsb[c] == 6 && channel == 0)
                zone = m[2];
            } else if (kindOf == 0xB0 && (m[1] == 120 || m[1] == 123))
              voices.erase(std::remove_if(voices.begin(), voices.end(), [&](const Voice &v) { return v.channel == channel; }), voices.end());
          }
          void render(float *out, int samples) {
            for (auto &m : queue)
              take(m);
            queue.clear();
            for (int i = 0; i < samples; ++i) {
              double y = 0;
              if (++rendered <= wakes) {
                out[i] = 0;
                continue;
              }
              if (kind == 4) {
                seed = seed * 1664525u + 1013904223u;
                y = voices.empty() ? 0 : (double(seed >> 8) / 8388608. - 1) * .2;
              } else if (kind != 3)
                for (auto &v : voices) {
                  const double semis = kind == 1 ? wheel : bend[size_t(v.channel)];
                  v.phase += 440. * std::pow(2., (v.key - 69 + semis) / 12.) / rate;
                  if (saw)
                    for (int partial = 1; partial <= 8; ++partial)
                      y += .15 / partial * std::sin(6.283185307179586 * partial * v.phase);
                  else
                    y += .2 * std::sin(6.283185307179586 * v.phase);
                }
              out[i] = float(y);
            }
          }
        };
        Synth perNote, rich, oneWheel, fixed, half, firstOnly, silent, noise, waking;
        waking.wakes = 68000; // silent while its wheel and its first note channel are tried, awake for the first channel after that
        rich.saw = true;
        oneWheel.kind = 1;
        fixed.own = 2;
        half.own = 24;
        half.saw = true;
        firstOnly.firstOnly = true;
        silent.kind = 3;
        noise.kind = 4;
        probe::Heard heard;
        require(probe::perNoteBends(perNote, 48000, &heard) == probe::Verdict::PerNote && heard.semitones == 16 && heard.stays > .8 && heard.stays < 1.2 && heard.moves > .8 && heard.moves < 1.2 && heard.apart > .9,
                "An instrument that bends each channel by itself is heard to do so: its sound where it was, and the same sound sixteen semitones higher");
        require(perNote.voices.empty() && perNote.zone == 0 && std::abs(perNote.bend[2]) < 1.e-6 && perNote.range[1] == 48, "Afterwards its notes are ended, its wheels centred and the zone taken back");
        require(probe::perNoteBends(rich, 48000, &heard) == probe::Verdict::PerNote && heard.semitones == 16 && heard.apart > .5, "A sound with overtones is heard the same way");
        require(probe::perNoteBends(oneWheel, 48000, &heard) == probe::Verdict::Shared && heard.stays < .2 && heard.moves > 1.5, "An instrument with one pitch wheel is heard to move both notes");
        require(probe::perNoteBends(fixed, 48000, &heard) == probe::Verdict::Shared && heard.moves < .2, "One whose bend hardly moves a note is not taken for MPE");
        require(probe::perNoteBends(half, 48000, &heard) == probe::Verdict::OtherRange && heard.range == 24 && heard.semitones == 8, "One that bends note by note but keeps a range of 24 is told apart, with its range");
        require(probe::perNoteBends(firstOnly, 48000, &heard) == probe::Verdict::FirstOnly && heard.alone < 1.e-4 && heard.first > .1 && firstOnly.voices.empty(), "One that is silent on the note channels but plays on the first has no MPE on");
        require(probe::perNoteBends(waking, 48000, &heard) == probe::Verdict::PerNote && heard.first > .1 && heard.alone > .1, "One that finds its voice while it is listened to is asked again, not called deaf on the note channels");
        require(probe::perNoteBends(silent, 48000) == probe::Verdict::Unknown && silent.sent > 10, "A silent instrument gives no answer");
        require(probe::perNoteBends(noise, 48000, &heard) == probe::Verdict::Unknown && heard.apart < .35, "Nor does a sound without a pitch");
        require(std::string(probe::name(probe::Verdict::PerNote)) == "yes" && std::string(probe::name(probe::Verdict::Shared)) == "no" && std::string(probe::name(probe::Verdict::Unknown)) == "unknown" &&
                    std::string(probe::name(probe::Verdict::FirstOnly)) == "first" && std::string(probe::name(probe::Verdict::OtherRange)) == "range",
                "The answers have their names");
        std::vector<float> tone(14400);
        for (size_t i = 0; i < tone.size(); ++i)
          tone[i] = .5f * float(std::sin(6.283185307179586 * 220. * double(i) / 48000.));
        require(std::abs(probe::amount(tone.data(), int(tone.size()), 220, 48000) - .5) < .01 && probe::amount(tone.data(), int(tone.size()), 330, 48000) < .005, "The measure of one frequency reads a tone's level and nothing beside it");
      }
    }
    {
      // ---- 3.2.0: legato (a glide into the next note plays on), the speed of an LFO over time, the range a clip needs.
      using namespace autoaudio;
      const auto make = [](double start, double length, int pitch) {
        bend::Note n;
        n.start = start;
        n.length = length;
        n.pitch = pitch;
        return n;
      };
      {
        // F sharp glides down to E over its last quarter, E follows at once: one note.
        std::vector<bend::Note> notes{make(0, 1, 66), make(1, 1, 64), make(2, 1, 69)};
        notes[0].bend = {{.75, 0}, {1, -2}};
        notes[0].bend[1].smooth = true;
        bend::joinGlides(notes);
        require(notes.size() == 2 && notes[0].pitch == 66 && notes[0].length == 2. && notes[1].pitch == 69, "A note that glides to the pitch of the note that follows plays on as that note");
        require(std::abs(bend::valueAt(notes[0].bend, .75)) < 1.e-6 && std::abs(bend::valueAt(notes[0].bend, 1) + 2) < 1.e-6 && std::abs(bend::valueAt(notes[0].bend, 1.9) + 2) < 1.e-6 && notes[0].bend[1].smooth,
                "Its line is the first note's, then holds the pitch of the second; the shape of the glide is kept");
        // The second note slides in from the first (it starts bent down to it): the same.
        std::vector<bend::Note> in{make(0, 1, 60), make(1, 2, 64)};
        in[1].bend = {{0, -4}, {.5, 0}};
        bend::joinGlides(in);
        require(in.size() == 1 && in[0].length == 3. && std::abs(bend::valueAt(in[0].bend, 1)) < 1.e-6 && std::abs(bend::valueAt(in[0].bend, 1.5) - 4) < 1.e-6 && std::abs(bend::valueAt(in[0].bend, 2.9) - 4) < 1.e-6,
                "A note that slides in from the note before it is played on from that note");
        // A chain of three, and what must stay apart.
        std::vector<bend::Note> chain{make(0, 1, 60), make(1, 1, 62), make(2, 1, 67)};
        chain[0].bend = {{.5, 0}, {1, 2}};
        chain[1].bend = {{.5, 0}, {1, 5}};
        bend::joinGlides(chain);
        require(chain.size() == 1 && chain[0].length == 3. && std::abs(bend::valueAt(chain[0].bend, 2.5) - 7) < 1.e-6 && bend::neededRange(chain) == 12.f, "A chain of glides is one note, and the range it needs is counted from where it began");
        std::vector<bend::Note> plateau{make(0, 2, 60), make(2, 1, 62)};
        plateau[0].bend = {{.25, 0}, {.5, 2}}; // up two semitones early, and held there: the D that follows is a new note
        bend::joinGlides(plateau);
        require(plateau.size() == 2, "A note that merely rests on the pitch of the next one is followed by a new attack");
        std::vector<bend::Note> apart{make(0, 1, 60), make(1, 1, 60), make(2, 1, 64), make(3.5, 1, 62), make(5, 1, 60), make(6, 1, 62)};
        apart[3].bend = {{.5, 0}, {1, -2}}; // glides down to C, but C comes half a beat later
        apart[4].bend = {{.5, 0}, {1, 2}};  // glides up to D, and D follows at once, but in another part
        apart[5].part = 2;
        bend::joinGlides(apart);
        require(apart.size() == 6, "The same key struck again, a step without a glide, a gap, another part: each stays its own note");
        std::vector<bend::Note> far{make(0, 1, 40), make(1, 1, 70)};
        far[0].bend = {{0, 0}, {1, 30}};
        bend::joinGlides(far);
        require(far.size() == 2, "A glide of more than two octaves is not carried by one note");
        std::vector<bend::Note> both{make(0, 1, 60), make(1, 1, 62)};
        both[0].bend = {{.5, 0}, {1, 2}};
        both[0].vib.depth = both[1].vib.depth = 30;
        bend::joinGlides(both);
        require(both.size() == 2, "Two notes that both have an LFO stay two");
        both[0].vib.depth = 0;
        both[1].vib.delay = .25f;
        both[0].pressure = {{0, .2f}, {1, .8f}};
        bend::joinGlides(both);
        require(both.size() == 1 && both[0].vib.depth == 30 && std::abs(both[0].vib.delay - 1.25f) < 1.e-6f && both[0].pressure.size() == 3 && both[0].pressure.back().t == 1. && both[0].pressure.back().v == 0.f,
                "The LFO of the second note begins where that note began; a pressure line of the first goes back to rest there");
        require(bend::neededRange({}) == 2.f && bend::neededRange(far) == 48.f, "The range a clip needs is the smallest usual one that holds its widest bend");
      }
      {
        // The speed of an LFO over its run: a factor on its rate, as a line.
        std::vector<bend::Point> speed{{0, 1}, {2, 3}};
        require(std::abs(bend::areaUnder({}, 1.5) - 1.5) < 1.e-9 && std::abs(bend::areaUnder(speed, 1) - 1.5) < 1.e-9 && std::abs(bend::areaUnder(speed, 2) - 4) < 1.e-9 && std::abs(bend::areaUnder(speed, 3) - 7) < 1.e-9,
                "How far an LFO has turned is the area under its speed line; past the last point the speed holds");
        bend::Vibrato vib;
        vib.depth = 100;
        vib.rate = 1;
        vib.sync = true;
        vib.fade = 0;
        vib.shape = 2; // a saw: its value says where in the cycle it is
        vib.speed = speed;
        require(std::abs(bend::vibratoAt(vib, 1, 120) - bend::vibratoAt(bend::Vibrato{100, 1, true, 0, 0, 2}, 1.5, 120)) < 1.e-5f, "With a speed line an LFO is as far along as a plain one after that much turning");
        int crossings = 0, late = 0;
        vib.shape = 0;
        for (double t = .002; t < 2; t += .002) {
          const bool crossed = (bend::vibratoAt(vib, t - .002, 120) < 0) != (bend::vibratoAt(vib, t, 120) < 0);
          crossings += crossed;
          late += crossed && t > 1;
        }
        require(crossings >= 7 && late > crossings - late, "An LFO whose speed rises swings faster towards the end");
      }
      {
        // The pitch wheel of an instrument, as it is heard.
        struct Tone {
          double own = 0, rate = 48000, phase = 0, wheel = 0, range = 2;
          int key = -1, msb = 127, lsb = 127;
          std::vector<std::array<uint8_t, 3>> queue;
          void send(uint8_t status, uint8_t a, uint8_t b) { queue.push_back({status, a, b}); }
          void render(float *out, int samples) {
            for (auto &m : queue) {
              const int kind = m[0] & 0xF0;
              if ((m[0] & 0x0F) != 0)
                continue; // it plays on its first channel only
              if (kind == 0x90 && m[2] > 0)
                key = m[1];
              else if (kind == 0x80)
                key = -1;
              else if (kind == 0xE0)
                wheel = double((m[1] | (m[2] << 7)) - 8192) / 8191.;
              else if (kind == 0xB0 && m[1] == 101)
                msb = m[2];
              else if (kind == 0xB0 && m[1] == 100)
                lsb = m[2];
              else if (kind == 0xB0 && m[1] == 6 && msb == 0 && lsb == 0)
                range = m[2];
            }
            queue.clear();
            for (int i = 0; i < samples; ++i) {
              double y = 0;
              if (key >= 0) {
                phase += 440. * std::pow(2., (key - 69 + wheel * (own > 0 ? own : range)) / 12.) / rate;
                for (int partial = 1; partial <= 6; ++partial)
                  y += .15 / partial * std::sin(6.283185307179586 * partial * phase);
              }
              out[i] = float(y);
            }
          }
        };
        Tone told, two, twelve, none;
        two.own = 2;
        twelve.own = 12;
        none.own = 1.e-9;
        probe::Heard heard;
        require(probe::perNoteBends(told, 48000, &heard) == probe::Verdict::FirstOnly && heard.wheel == 0, "An instrument that keeps to the bend range it is told is heard to do so");
        require(probe::perNoteBends(two, 48000, &heard) == probe::Verdict::FirstOnly && heard.wheel == 2, "One that bends two semitones whatever it is told: two");
        require(probe::perNoteBends(twelve, 48000, &heard) == probe::Verdict::FirstOnly && heard.wheel == 12, "One that keeps an octave: twelve");
        require(probe::perNoteBends(none, 48000, &heard) == probe::Verdict::FirstOnly && heard.wheel == -1, "One whose wheel does nothing gives no range");
      }
    }
    std::cout << "PASS: " << checks << " checks; metering, DSP revision " << dspRevision << ", rules " << rulesVersion
              << " (automatic, roles, styles, delivery profiles, reference matching, control layer, manual fields, locks), "
              << "vocal / instrument mixing, one track / a group / the whole song, loudness goals, verification gates, session protocol " << sessionProtocol << "; Auto Compose lines, vibrato and player, its piano and its instrument rack.\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n';
    return 1;
  }
}
