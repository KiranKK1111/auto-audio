#pragma once
// Auto Compose core (product 3.2.0; the plugin was called Note Bend until 2.4.0). A clip of notes in which every note carries its own pitch line:
// points joined by shaped segments or Bezier curves, with an LFO (vibrato) laid over it, and
// optional pressure, slide (CC 74) and pan (CC 10) lines.
// The player turns the clip into MIDI for a stretch of beats: note on and off, pitch bend,
// channel pressure, slide and pan, either on one channel (one bend for the instrument, taken from the note that
// started last) or with one channel per note (MPE, lower zone), so that chords can bend apart.
// Nothing here knows about a host: the processor, the MIDI file export and the tests all use it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace autoaudio::bend {
constexpr double tau = 6.28318530717958647692;
// One point of a line. `t` is in beats from the start of its note. `v` is semitones away from the
// note's pitch on the pitch line, 0..1 on the pressure line. `bow` (-1..1) and `smooth` shape the
// segment that ends at this point: bow > 0 arrives late (slow, then fast), bow < 0 arrives early,
// smooth eases in and out of both ends. A point can also carry Bezier handles, given as (beats,
// value) away from the point: `in` shapes the segment that ends here, `out` the one that starts
// here. A segment with a handle at either end is a cubic curve and ignores bow and smooth.
struct Point {
  double t = 0;
  float v = 0;
  float bow = 0;
  bool smooth = false;
  bool hasIn = false, hasOut = false;
  float inT = 0, inV = 0, outT = 0, outV = 0;
};
// An LFO (a vibrato) over the pitch line of one note.
// How far the depth points of a vibrato may take it, as a multiple of its depth (either way).
inline constexpr double envMost = 96;
struct Vibrato {
  float depth = 0;    // cents either side of the line; 0 = none
  float rate = 5.5f;  // cycles per second, or per beat when `sync`
  bool sync = false;
  float delay = 0;    // beats from the start of the note before it begins
  float fade = .25f;  // beats over which it reaches its depth (used when `env` is empty)
  int shape = 0;      // 0 sine, 1 triangle, 2 saw, 3 square, 4 drawn (`wave`)
  float end = 0;      // beats from the start of the note where it stops; 0 = the end of the note
  std::vector<Point> env; // its depth over the run: t in beats from `delay`, v times `depth` (3.2.2: any size, below 0 the wave turns over)
  std::vector<Point> speed; // its speed over the run: t in beats from `delay`, v a factor on `rate` (1 = as set); straight lines between the points
  std::vector<float> wave; // shape 4: one cycle drawn by hand, evenly spaced values -1..1, joined by straight lines
};
// A clip can draw up to four controllers per note: the one its lane shows (`ccNumber`, the notes'
// `cc` lines) and three more that were drawn before the lane was turned to another (3.2.0).
inline constexpr int moreControllers = 3;
struct Note {
  double start = 0, length = 1; // beats
  int pitch = 60;               // MIDI note number
  float velocity = .8f;         // 0..1
  std::vector<Point> bend, pressure, slide, pan; // semitones; 0..1; 0..1; 0..1 (.5 = centre)
  std::vector<Point> cc;        // 0..1: a line for one more controller, the clip's `ccNumber`
  std::array<std::vector<Point>, moreControllers> more; // 0..1: lines for the clip's further controllers, `ccMore`
  Vibrato vib;
  uint32_t route = 0; // which instruments of the rack play it, one bit each; 0 = all of them
  int part = 0;       // the part it belongs to (notes glide into one another only inside a part)
};
enum class Mode : int { Single = 0, Mpe = 1 };
struct Clip {
  double length = 16; // beats
  bool loop = true;   // repeats every `length` beats; otherwise it plays once from beat 0
  Mode mode = Mode::Single;
  float range = 2;    // semitones the instrument bends for a full pitch-bend message
  bool sendRange = true; // tell the instrument the range (RPN 0) when playback starts
  int channel = 1;    // 1..16, the channel of Single mode
  int ccNumber = 1;   // the controller the notes' `cc` lines are sent as (1 = modulation wheel)
  std::array<int, moreControllers> ccMore{-1, -1, -1}; // the controllers the notes' `more` lines are sent as (-1: none)
  int controllerOf(int k) const { return k == 0 ? ccNumber : ccMore[size_t(k - 1)]; }
  float needed = 2;   // the bend range its widest bend needs: 2, 12, 24 or 48 (see measure)
  // The time signature and where it changes (3.2.0): each holds from its beat on; the first is at beat 0.
  // An empty list is four quarters. Used by what counts bars: the metronome, the MIDI file, what loaded instruments are told.
  struct Sig {
    double beat = 0;
    int num = 4, den = 4;
    double bar() const { return num * 4. / den; }
  };
  std::vector<Sig> sigs;
  Sig sigAt(double beat) const {
    if (sigs.empty())
      return {};
    size_t i = 0;
    while (i + 1 < sigs.size() && sigs[i + 1].beat <= beat + 1e-9)
      ++i;
    return sigs[i];
  }
  // Where the bar a beat lies in begins.
  double barStart(double beat) const {
    const Sig s = sigAt(beat);
    return s.beat + std::floor((std::max(beat, s.beat) - s.beat) / s.bar() + 1e-9) * s.bar();
  }
  std::vector<Note> notes; // sorted by start (see sort)
  void sort() {
    for (auto &n : notes) {
      auto byTime = [](const Point &a, const Point &b) { return a.t < b.t; };
      std::stable_sort(n.bend.begin(), n.bend.end(), byTime);
      std::stable_sort(n.pressure.begin(), n.pressure.end(), byTime);
      std::stable_sort(n.slide.begin(), n.slide.end(), byTime);
      std::stable_sort(n.pan.begin(), n.pan.end(), byTime);
      std::stable_sort(n.cc.begin(), n.cc.end(), byTime);
      for (auto &line : n.more)
        std::stable_sort(line.begin(), line.end(), byTime);
      std::stable_sort(n.vib.env.begin(), n.vib.env.end(), byTime);
      std::stable_sort(n.vib.speed.begin(), n.vib.speed.end(), byTime);
    }
    std::stable_sort(notes.begin(), notes.end(), [](const Note &a, const Note &b) { return a.start < b.start; });
  }
};
// Position along a segment (0..1) after its shape.
inline double shaped(double u, float bow, bool smooth) {
  u = std::clamp(u, 0., 1.);
  if (bow > 0)
    u = std::pow(u, 1 + 3. * bow);
  else if (bow < 0)
    u = 1 - std::pow(1 - u, 1 - 3. * bow);
  return smooth ? u * u * (3 - 2 * u) : u;
}
// A segment between two points at time `t`. With a handle at either end it is a cubic Bezier
// curve whose control points stay between the two points in time, so it has one value per time;
// the time is solved by bisection. Without handles it is the shaped line.
inline float segmentAt(const Point &a, const Point &b, double t) {
  const double span = b.t - a.t;
  if (span <= 0)
    return b.v;
  const double x = std::clamp((t - a.t) / span, 0., 1.);
  if (!a.hasOut && !b.hasIn)
    return float(a.v + (b.v - a.v) * shaped(x, b.bow, b.smooth));
  const double x1 = a.hasOut ? std::clamp(double(a.outT) / span, 0., 1.) : 1. / 3;
  const double x2 = b.hasIn ? std::clamp(1 + double(b.inT) / span, 0., 1.) : 2. / 3;
  const double y1 = a.hasOut ? a.v + a.outV : a.v + (b.v - a.v) / 3.;
  const double y2 = b.hasIn ? b.v + b.inV : b.v - (b.v - a.v) / 3.;
  double lo = 0, hi = 1;
  for (int i = 0; i < 24; ++i) {
    const double u = .5 * (lo + hi), w = 1 - u;
    (3 * w * w * u * x1 + 3 * w * u * u * x2 + u * u * u < x ? lo : hi) = u;
  }
  const double u = .5 * (lo + hi), w = 1 - u;
  return float(w * w * w * a.v + 3 * w * w * u * y1 + 3 * w * u * u * y2 + u * u * u * b.v);
}
// A line at `t` beats into its note. The pitch line starts on the note (0) unless a point sits at
// the start; the other lines start at their first point (`fromZero` false). After the last point
// a line holds its value.
inline float valueAt(const std::vector<Point> &points, double t, bool fromZero = true) {
  if (points.empty())
    return 0;
  if (t <= points.front().t) {
    const auto &p = points.front();
    if (!fromZero || p.t <= 0)
      return p.v;
    return segmentAt(Point{}, p, t);
  }
  for (size_t i = 1; i < points.size(); ++i)
    if (t <= points[i].t)
      return segmentAt(points[i - 1], points[i], t);
  return points.back().v;
}
// The area under a line of plain points from 0 to `x` (the line holds its first value before its
// first point and its last value after its last). For the speed of an LFO: how far it has turned.
inline double areaUnder(const std::vector<Point> &points, double x) {
  if (points.empty() || x <= 0)
    return std::max(0., x);
  double area = 0, at = 0;
  float value = points.front().v;
  for (auto &p : points) {
    if (p.t <= at) {
      value = p.v;
      continue;
    }
    const double to = std::min(x, p.t);
    if (to > at) {
      const double reached = value + (p.v - value) * (to - at) / (p.t - at);
      area += .5 * (value + reached) * (to - at);
    }
    if (x <= p.t)
      return area;
    at = p.t;
    value = p.v;
  }
  return area + value * (x - at);
}
inline float vibratoAt(const Vibrato &v, double t, double bpm) {
  if (v.depth <= 0)
    return 0;
  const double x = t - v.delay;
  if (x <= 0 || (v.end > v.delay && t >= v.end))
    return 0;
  const double grown = !v.env.empty() ? std::clamp(double(valueAt(v.env, x, false)), -envMost, envMost) : v.fade > 0 ? std::min(1., x / v.fade) : 1.;
  const double turned = areaUnder(v.speed, x); // beats of turning at the speed that is set
  const double cycles = v.sync ? turned * v.rate : turned * 60. / std::max(1., bpm) * v.rate;
  const double phase = cycles - std::floor(cycles);
  double drawn = 0;
  if (v.shape == 4 && !v.wave.empty()) {
    const double place = phase * double(v.wave.size());
    const size_t i0 = size_t(place) % v.wave.size(), i1 = (i0 + 1) % v.wave.size();
    drawn = v.wave[i0] + (place - std::floor(place)) * (v.wave[i1] - v.wave[i0]);
  }
  const double wave = v.shape == 4   ? drawn
                      : v.shape == 1 ? (phase < .25 ? 4 * phase : phase < .75 ? 2 - 4 * phase : 4 * phase - 4)
                      : v.shape == 2 ? (phase < .5 ? 2 * phase : 2 * phase - 2)
                      : v.shape == 3 ? (phase < .5 ? 1. : -1.)
                                     : std::sin(tau * phase);
  return float(v.depth / 100. * grown * wave);
}
// Semitones away from the note's own pitch, `t` beats into the note.
inline float offsetAt(const Note &n, double t, double bpm) { return valueAt(n.bend, t) + vibratoAt(n.vib, t, bpm); }
inline int bend14(float semitones, float range) {
  const float v = std::clamp(semitones / std::max(.01f, range), -1.f, 1.f);
  return std::clamp(int(std::lround(8192 + v * (v < 0 ? 8192.f : 8191.f))), 0, 16383);
}
// Legato. A note that glides to the pitch of the note that follows it at once, in the same part,
// is played on as that note: one note with one line, no new attack. That is what makes a drawn
// glide sound like a voice, a flute or a string sliding and not like two keys. Two notes count as
// one when the second starts where the first ends, the pitch the first ends on is the pitch the
// second starts on, and the pitch is moving there: the first note is still gliding as it ends, or
// the second starts bent (a note that only happens to be followed by the same pitch is struck
// again). A chain of such notes
// becomes one note as long as it stays within two octaves of where it began. Lines of pressure,
// slide, pan and the controller are carried over; an LFO of the first note ends where the second
// begins, and an LFO of the second begins there (two notes that both have one are left as two).
inline void joinGlides(std::vector<Note> &notes) {
  if (notes.size() < 2)
    return;
  std::stable_sort(notes.begin(), notes.end(), [](const Note &a, const Note &b) { return a.start < b.start; });
  std::vector<bool> gone(notes.size(), false);
  const auto shifted = [](std::vector<Point> line, double by, float up) {
    for (auto &p : line) {
      p.t += by;
      p.v += up;
    }
    return line;
  };
  const auto carry = [&](std::vector<Point> &into, const std::vector<Point> &from, double at, float rest) {
    if (from.empty() && into.empty())
      return;
    if (into.empty())
      into.push_back(Point{0, rest});
    if (from.empty()) {
      Point back;
      back.t = at;
      back.v = rest;
      into.push_back(back);
      return;
    }
    for (auto p : from) {
      p.t += at;
      into.push_back(p);
    }
  };
  for (size_t i = 0; i < notes.size(); ++i) {
    if (gone[i])
      continue;
    Note &a = notes[i];
    for (;;) {
      const double end = a.start + a.length;
      const float endsOn = float(a.pitch) + valueAt(a.bend, a.length);
      size_t found = notes.size();
      auto first = std::lower_bound(notes.begin(), notes.end(), end - 1. / 128, [](const Note &n, double beat) { return n.start < beat; });
      for (auto it = first; it != notes.end() && it->start <= end + 1. / 128; ++it) {
        const size_t j = size_t(it - notes.begin());
        if (j == i || gone[j] || it->part != a.part || it->route != a.route)
          continue;
        const float startsOn = float(it->pitch) + valueAt(it->bend, 0);
        const double before = a.length - std::min(.125, a.length / 2);
        const bool gliding = std::abs(valueAt(a.bend, a.length) - valueAt(a.bend, before)) > .02f || std::abs(valueAt(it->bend, 0)) > .05f;
        if (std::abs(startsOn - endsOn) > .05f || !gliding || std::abs(it->pitch - a.pitch) > 24 || (a.vib.depth > 0 && it->vib.depth > 0))
          continue;
        found = j;
        break;
      }
      if (found == notes.size())
        break;
      const Note &b = notes[found];
      const double at = b.start - a.start;
      const float up = float(b.pitch - a.pitch);
      // The pitch line: the first note's, a point where the second begins, then the second's, lifted.
      std::vector<Point> line;
      for (auto &p : a.bend)
        if (p.t < at - 1.e-9)
          line.push_back(p);
      Point joint;
      joint.t = at;
      joint.v = up + valueAt(b.bend, 0);
      if (!a.bend.empty() && a.bend.back().t >= at - 1.e-9) { // the shape of the glide into it is kept
        joint.bow = a.bend.back().bow;
        joint.smooth = a.bend.back().smooth;
        joint.hasIn = a.bend.back().hasIn;
        joint.inT = a.bend.back().inT;
        joint.inV = a.bend.back().inV;
      }
      if (!b.bend.empty() && b.bend.front().t <= 1.e-9 && b.bend.front().hasOut) {
        joint.hasOut = true;
        joint.outT = b.bend.front().outT;
        joint.outV = b.bend.front().outV;
      }
      line.push_back(joint);
      for (auto &p : shifted(b.bend, at, up))
        if (p.t > at + 1.e-9)
          line.push_back(p);
      if (b.bend.empty() || b.bend.back().t < b.length - 1.e-9) { // the second note holds what it ends on
        Point hold;
        hold.t = at + b.length;
        hold.v = up + valueAt(b.bend, b.length);
        if (line.back().v != hold.v || !b.bend.empty())
          line.push_back(hold);
      }
      a.bend = std::move(line);
      carry(a.pressure, b.pressure, at, 0.f);
      carry(a.slide, b.slide, at, .5f);
      carry(a.pan, b.pan, at, .5f);
      carry(a.cc, b.cc, at, 0.f);
      for (size_t k = 0; k < a.more.size(); ++k)
        carry(a.more[k], b.more[k], at, 0.f);
      if (a.vib.depth > 0) {
        if (!(a.vib.end > a.vib.delay))
          a.vib.end = float(a.length); // it stops where the next note begins
      } else if (b.vib.depth > 0) {
        a.vib = b.vib;
        a.vib.delay += float(at);
        if (a.vib.end > 0)
          a.vib.end += float(at);
      }
      a.length = at + b.length;
      gone[found] = true;
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < notes.size(); ++i)
    if (!gone[i]) {
      if (kept != i)
        notes[kept] = std::move(notes[i]);
      ++kept;
    }
  notes.resize(kept);
}
// The bend range a clip needs: the smallest of the usual ranges that holds its widest bend, LFO included.
inline float neededRange(const std::vector<Note> &notes) {
  float most = 0;
  for (auto &n : notes) {
    float line = 0;
    for (auto &p : n.bend)
      line = std::max(line, std::abs(p.v));
    float grows = 1; // the depth points can make the vibrato wider than its depth
    for (auto &p : n.vib.env)
      grows = std::max(grows, std::abs(p.v));
    most = std::max(most, line + (n.vib.depth > 0 ? n.vib.depth / 100.f * grows : 0.f));
  }
  for (float range : {2.f, 12.f, 24.f, 48.f})
    if (most <= range + 1.e-4f)
      return range;
  return 48;
}
// Turns a clip into MIDI. The sink receives
//   midi(sample, status, data1, data2)                 every message, in time order per channel
//   voice(slot, on, pitch, velocity)                   a note starts or ends in one of 16 slots
//   pitch(slot, semitones)                             the offset that slot sounds at right now
// (the last two let a built-in tone follow exactly what is sent). `render` is called with the
// stretch of beats one block covers; beats run on, and a clip that loops reads them modulo its
// length. A jump in the beats, or `playing` false, ends every note and centres every bend.
class Player {
  struct Voice {
    bool on = false;
    int channel = 0, pitch = 60, note = -1;
    double startAbs = 0, endAbs = 0;
    int bend = 8192;
    uint64_t order = 0, freed = 0;
  };
  std::array<Voice, 16> voices{};
  // What each channel was last told. Pressure rests at 0, slide and pan in the middle; a note
  // without a line of its own puts its channel back there, so nothing is left over from the
  // note that had the channel before.
  std::array<int, 16> channelBend{}, channelPressure{}, channelSlide{}, channelPan{};
  std::array<std::array<int, 1 + moreControllers>, 16> channelExtra{}; // the clip's own controllers: -1 = never sent on this channel
  static const std::vector<Point> &lineOf(const Note &n, int k) { return k == 0 ? n.cc : n.more[size_t(k - 1)]; }
  // Where a controller rests when no note draws it: expression and volume full up, balance and pan in the middle, the others down.
  static int restOf(int number) { return number == 7 || number == 11 ? 127 : number == 8 || number == 10 ? 64 : 0; }
  template <class Sink> void sendExtra(Sink &sink, int sample, int channel, int k, int number, int value) {
    if (number < 0 || channelExtra[size_t(channel)][size_t(k)] == value)
      return;
    channelExtra[size_t(channel)][size_t(k)] = value;
    cc(sink, sample, channel, number, value);
  }
  static int seven(float v) { return std::clamp(int(std::lround(v * 127)), 0, 127); }
  double expected = -1.e18;
  bool wasPlaying = false;
  uint64_t counter = 1;
  int control = 32; // samples between updates of bend and pressure
  std::array<int, 1 + moreControllers> extraNumber{1, -1, -1, -1}; // the clip's own controllers, as of the last block (stop() has no clip to ask)
  static constexpr double jump = .02; // beats: a difference beyond this is a jump of the transport
public:
  // The same clip can be played as another kind of output than the one it names: the instrument
  // rack always hears one channel per note at 48 semitones, whatever the host is sent.
  struct As {
    bool on = false;
    Mode mode = Mode::Mpe;
    float range = 48;
    bool sendRange = false;
    int channel = 1;
  };
  void playAs(const As &a) { as = a; }

private:
  As as;
  Mode modeOf(const Clip &c) const { return as.on ? as.mode : c.mode; }
  float rangeOf(const Clip &c) const { return as.on ? as.range : c.range; }
  bool sendRangeOf(const Clip &c) const { return as.on ? as.sendRange : c.sendRange; }
  int channelOf(const Clip &c) const { return as.on ? as.channel : c.channel; }
  template <class Sink> void cc(Sink &sink, int sample, int channel, int number, int value) {
    sink.midi(sample, uint8_t(0xB0 | channel), uint8_t(number), uint8_t(std::clamp(value, 0, 127)));
  }
  template <class Sink> void sendBend(Sink &sink, int sample, int channel, int value) {
    if (channelBend[size_t(channel)] == value)
      return;
    channelBend[size_t(channel)] = value;
    sink.midi(sample, uint8_t(0xE0 | channel), uint8_t(value & 0x7F), uint8_t((value >> 7) & 0x7F));
  }
  template <class Sink> void sendPressure(Sink &sink, int sample, int channel, int value) {
    if (channelPressure[size_t(channel)] == value)
      return;
    channelPressure[size_t(channel)] = value;
    sink.midi(sample, uint8_t(0xD0 | channel), uint8_t(value), 0);
  }
  template <class Sink> void sendSlide(Sink &sink, int sample, int channel, int value) {
    if (channelSlide[size_t(channel)] == value)
      return;
    channelSlide[size_t(channel)] = value;
    cc(sink, sample, channel, 74, value);
  }
  template <class Sink> void sendPan(Sink &sink, int sample, int channel, int value) {
    if (channelPan[size_t(channel)] == value)
      return;
    channelPan[size_t(channel)] = value;
    cc(sink, sample, channel, 10, value);
  }
  void rest() {
    channelBend.fill(8192);
    channelPressure.fill(0);
    channelSlide.fill(64);
    channelPan.fill(64);
    for (auto &c : channelExtra)
      c.fill(-1);
  }
  template <class Sink> void configure(Sink &sink, const Clip &clip) {
    if (!sendRangeOf(clip))
      return;
    const float span = rangeOf(clip);
    const int semis = int(std::floor(span)), cents = int(std::lround((span - std::floor(span)) * 100));
    auto range = [&](int channel) {
      cc(sink, 0, channel, 101, 0);
      cc(sink, 0, channel, 100, 0);
      cc(sink, 0, channel, 6, semis);
      cc(sink, 0, channel, 38, cents);
    };
    if (modeOf(clip) == Mode::Mpe) {
      // MPE configuration: a lower zone of fifteen member channels, then their bend range.
      cc(sink, 0, 0, 101, 0);
      cc(sink, 0, 0, 100, 6);
      cc(sink, 0, 0, 6, 15);
      for (int channel = 1; channel < 16; ++channel)
        range(channel);
    } else
      range(std::clamp(channelOf(clip), 1, 16) - 1);
  }
  // On one channel the notes that sound share one pitch wheel: it follows the note struck last, except
  // that a note that bends or carries a vibrato is followed before one that does not (a held chord
  // under a gliding melody does not take the glide away, 3.2.2).
  int lead(const Clip &clip) const {
    int best = -1;
    bool bestMoves = false;
    for (int i = 0; i < 16; ++i) {
      const auto &v = voices[size_t(i)];
      if (!v.on)
        continue;
      const bool moves = v.note >= 0 && v.note < int(clip.notes.size()) && (!clip.notes[size_t(v.note)].bend.empty() || clip.notes[size_t(v.note)].vib.depth > 0);
      if (best < 0 || (moves && !bestMoves) || (moves == bestMoves && v.order > voices[size_t(best)].order)) {
        best = i;
        bestMoves = moves;
      }
    }
    return best;
  }
  template <class Sink> void end(Sink &sink, int slot, int sample) {
    auto &v = voices[size_t(slot)];
    if (!v.on)
      return;
    sink.midi(sample, uint8_t(0x80 | v.channel), uint8_t(v.pitch), 0);
    sink.voice(slot, false, v.pitch, 0.f);
    v.on = false;
    v.freed = counter++;
  }
  template <class Sink> void begin(Sink &sink, const Clip &clip, int index, double startAbs, double endAbs, int sample, double bpm) {
    const Note &n = clip.notes[size_t(index)];
    const bool mpe = modeOf(clip) == Mode::Mpe;
    const float span = rangeOf(clip);
    const int slots = mpe ? 15 : 16;
    int slot = -1;
    for (int i = 0; i < slots; ++i) // the slot that has been free the longest: its release has had most time
      if (!voices[size_t(i)].on && (slot < 0 || voices[size_t(i)].freed < voices[size_t(slot)].freed))
        slot = i;
    if (slot < 0) { // none free: the note that started first gives way
      slot = 0;
      for (int i = 1; i < slots; ++i)
        if (voices[size_t(i)].order < voices[size_t(slot)].order)
          slot = i;
      end(sink, slot, sample);
    }
    auto &v = voices[size_t(slot)];
    v.on = true;
    v.note = index;
    v.pitch = std::clamp(n.pitch, 0, 127);
    v.channel = mpe ? slot + 1 : std::clamp(channelOf(clip), 1, 16) - 1;
    v.startAbs = startAbs;
    v.endAbs = endAbs;
    v.order = counter++;
    // What the note starts with goes out before the note, so it never starts on the wrong pitch,
    // pressure, slide or side.
    // A sink that sorts notes by where they are to sound is told which note this slot now holds.
    if constexpr (requires { sink.source(slot, index); })
      sink.source(slot, index);
    const float offset = offsetAt(n, 0, bpm);
    sendBend(sink, sample, v.channel, bend14(offset, span));
    sendPressure(sink, sample, v.channel, n.pressure.empty() ? 0 : seven(valueAt(n.pressure, 0, false)));
    sendSlide(sink, sample, v.channel, n.slide.empty() ? 64 : seven(valueAt(n.slide, 0, false)));
    sendPan(sink, sample, v.channel, n.pan.empty() ? 64 : seven(valueAt(n.pan, 0, false)));
    // The clip's own controller: a note that draws it starts on its line; one that does not puts back what an earlier note left.
    for (int k = 0; k <= moreControllers; ++k) {
      const auto &line = lineOf(n, k);
      const int number = clip.controllerOf(k);
      if (number < 0)
        continue;
      if (!line.empty())
        sendExtra(sink, sample, v.channel, k, number, seven(valueAt(line, 0, false)));
      else if (channelExtra[size_t(v.channel)][size_t(k)] >= 0)
        sendExtra(sink, sample, v.channel, k, number, restOf(number));
    }
    sink.midi(sample, uint8_t(0x90 | v.channel), uint8_t(v.pitch), uint8_t(std::clamp(int(std::lround(n.velocity * 127)), 1, 127)));
    sink.voice(slot, true, v.pitch, std::clamp(n.velocity, 0.f, 1.f));
  }

public:
  void reset() {
    for (auto &v : voices)
      v = Voice{};
    rest();
    expected = -1.e18;
    wasPlaying = false;
    counter = 1;
  }
  Player() { rest(); }
  void setControlInterval(int samples) { control = std::max(1, samples); }
  int sounding() const {
    int count = 0;
    for (auto &v : voices)
      count += v.on;
    return count;
  }
  // The clip was replaced while notes sound: they end when they were going to, and no line of the
  // new clip is applied to them (their indices may name other notes now).
  void orphan() {
    for (auto &v : voices)
      v.note = -1;
  }
  // Ends every note and puts every channel back to rest: bend centred, no pressure, slide and
  // pan in the middle (only what is not there already is sent).
  template <class Sink> void stop(Sink &sink, int sample = 0) {
    for (int i = 0; i < 16; ++i)
      end(sink, i, sample);
    for (int channel = 0; channel < 16; ++channel) {
      sendBend(sink, sample, channel, 8192);
      sendPressure(sink, sample, channel, 0);
      sendSlide(sink, sample, channel, 64);
      sendPan(sink, sample, channel, 64);
      for (int k = 0; k <= moreControllers; ++k)
        if (extraNumber[size_t(k)] >= 0 && channelExtra[size_t(channel)][size_t(k)] >= 0 && channelExtra[size_t(channel)][size_t(k)] != restOf(extraNumber[size_t(k)]))
          sendExtra(sink, sample, channel, k, extraNumber[size_t(k)], restOf(extraNumber[size_t(k)]));
    }
  }
  template <class Sink> void render(const Clip &clip, double beat0, double beatsPerSample, int samples, double bpm, bool playing, Sink &sink) {
    if (!playing || samples <= 0 || beatsPerSample <= 0) {
      if (wasPlaying)
        stop(sink, 0);
      wasPlaying = false;
      return;
    }
    if (wasPlaying && std::abs(beat0 - expected) > jump)
      stop(sink, 0);
    if (!wasPlaying)
      configure(sink, clip);
    wasPlaying = true;
    for (int k = 0; k <= moreControllers; ++k)
      extraNumber[size_t(k)] = clip.controllerOf(k);
    expected = beat0 + beatsPerSample * samples;
    const double length = std::max(.25, clip.length);
    const bool mpe = modeOf(clip) == Mode::Mpe;
    const float span = rangeOf(clip);
    for (int at = 0; at < samples; at += control) {
      const int count = std::min(control, samples - at);
      const double b0 = beat0 + at * beatsPerSample, b1 = b0 + count * beatsPerSample;
      auto sampleOf = [&](double beat) { return std::clamp(at + int(std::floor((beat - b0) / beatsPerSample)), at, at + count - 1); };
      // 1. Notes that end inside this stretch.
      for (int i = 0; i < 16; ++i)
        if (voices[size_t(i)].on && voices[size_t(i)].endAbs < b1)
          end(sink, i, sampleOf(voices[size_t(i)].endAbs));
      // 2. Where the lines of the sounding notes are at the start of the stretch.
      const int leader = mpe ? -1 : lead(clip);
      for (int i = 0; i < 16; ++i) {
        auto &v = voices[size_t(i)];
        if (!v.on || v.note < 0 || v.note >= int(clip.notes.size()))
          continue;
        const Note &n = clip.notes[size_t(v.note)];
        const double t = std::max(0., b0 - v.startAbs);
        if (mpe || i == leader) {
          sendBend(sink, at, v.channel, bend14(offsetAt(n, t, bpm), span));
          if (!n.pressure.empty())
            sendPressure(sink, at, v.channel, seven(valueAt(n.pressure, t, false)));
          if (!n.slide.empty())
            sendSlide(sink, at, v.channel, seven(valueAt(n.slide, t, false)));
          if (!n.pan.empty())
            sendPan(sink, at, v.channel, seven(valueAt(n.pan, t, false)));
          for (int k = 0; k <= moreControllers; ++k)
            if (const auto &line = lineOf(n, k); !line.empty())
              sendExtra(sink, at, v.channel, k, clip.controllerOf(k), seven(valueAt(line, t, false)));
        }
      }
      for (int i = 0; i < 16; ++i)
        if (voices[size_t(i)].on) // what the instrument sounds: the bend of the channel the note is on
          sink.pitch(i, (channelBend[size_t(voices[size_t(i)].channel)] - 8192) / (channelBend[size_t(voices[size_t(i)].channel)] < 8192 ? 8192.f : 8191.f) * span);
      // 3. Notes that start inside this stretch (a looping clip reads the beats modulo its length).
      if (b1 <= 0)
        continue;
      const double from = std::max(0., b0);
      const int64_t firstRound = clip.loop ? int64_t(std::floor(from / length)) : 0;
      const int64_t lastRound = clip.loop ? int64_t(std::floor(std::nextafter(b1, 0.) / length)) : 0;
      for (int64_t round = firstRound; round <= lastRound; ++round) {
        const double base = double(round) * length;
        const double lo = std::max(from, base) - base, hi = (clip.loop ? std::min(b1, base + length) : b1) - base;
        auto first = std::lower_bound(clip.notes.begin(), clip.notes.end(), lo, [](const Note &n, double beat) { return n.start < beat; });
        for (auto it = first; it != clip.notes.end() && it->start < hi; ++it) {
          if (it->length <= 0 || (clip.loop && it->start >= length))
            continue;
          const double startAbs = base + it->start;
          // A note of a looping clip ends with the clip at the latest: the next round starts clean.
          const double endAbs = clip.loop ? std::min(startAbs + it->length, base + length) : startAbs + it->length;
          begin(sink, clip, int(it - clip.notes.begin()), startAbs, endAbs, sampleOf(startAbs), bpm);
        }
      }
    }
  }
};
} // namespace autoaudio::bend
