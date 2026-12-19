#pragma once
// Auto Compose's instrument rack, the part that knows no host (product 3.2.0).
//
// The rack hears the clip in one form only: one channel per note (channels 2 to 16), with pitch
// bend at 48 semitones, channel pressure, slide (CC 74) and pan (CC 10) on the note's own channel.
// That is what bend::Player sends when it plays "as" MPE. A Feed turns this stream into what one
// instrument of the rack can take:
//
//   Mpe     the stream as it is, for an instrument that has MPE switched on;
//   Wheel   one channel and one pitch wheel, for any instrument: the bend, pressure, slide and pan
//           of the note that started last are sent, so notes that overlap share them (the feed says
//           so by its name; nothing pretends otherwise);
//   Copies  several copies of an instrument that knows no MPE, one note to a copy, each with its
//           own pitch wheel, so that chords still bend apart. A copy is told its bend range.
//
// A feed also keeps to the layer's range of keys and velocities, transposes, and lets through only
// the notes that are routed to its layer. What is played into the plugin from outside (a keyboard,
// a key of the page, an auditioned chord) goes through `live`.
//
// The feed writes to a sink: emit(copy, sample, status, data1, data2). Nothing here allocates.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace autoaudio::rack {
constexpr int maxCopies = 8, slots = 15;
constexpr float heardRange = 48; // semitones of a full bend in the stream the rack hears
enum class Bend : int { Wheel = 0, Mpe = 1, Copies = 2 };
struct Spec {
  Bend bend = Bend::Wheel;
  float range = 2;      // semitones the instrument bends for a full pitch-bend message (Wheel, Copies)
  bool sendRange = true; // tell the instrument that range (RPN 0)
  int copies = 1;       // Copies: how many there are (1..maxCopies)
  int loKey = 0, hiKey = 127, loVel = 1, hiVel = 127, transpose = 0;
  uint32_t bit = 0;     // this layer's bit in a note's route; a route of 0 goes to every layer
  int extra = 1;        // the clip's own controller (its notes' `cc` lines), passed on like slide
  std::array<int, 3> more{-1, -1, -1}; // its further controllers (-1: none), passed on the same way
};
inline int bend14(float semitones, float range) {
  const float v = std::clamp(semitones / std::max(.01f, range), -1.f, 1.f);
  return std::clamp(int(std::lround(8192 + v * (v < 0 ? 8192.f : 8191.f))), 0, 16383);
}
// Where a controller rests when no note draws it (as bend::Player has it).
inline int restOf(int number) { return number == 7 || number == 11 ? 127 : number == 8 || number == 10 ? 64 : 0; }
inline float semitonesOf(int value14) { return float(value14 - 8192) / (value14 < 8192 ? 8192.f : 8191.f) * heardRange; }
class Feed {
  struct Slot {
    bool on = false;      // a note sounds here and this layer plays it
    int key = 60, copy = 0;
    float bend = 0;       // semitones
    int pressure = 0, slide = 64, pan = 64, extra = -1; // extra: -1 = the clip never sent it here
    std::array<int, 3> more{-1, -1, -1};
    uint64_t order = 0;
  };
  struct Copy {
    int bend = 8192, pressure = 0, slide = 64, pan = 64, extra = -1;
    std::array<int, 3> more{-1, -1, -1};
    int slot = -1;        // the note it plays (Copies)
    uint64_t used = 0;
  };
  std::array<Slot, slots> slot{};
  std::array<Copy, maxCopies> copy{};
  std::array<std::array<int8_t, 128>, 16> liveKey{}; // what a key played from outside was sent as (-1: not sounding)
  std::array<uint32_t, slots> pending{};             // the route of the note each slot is about to play
  Spec spec;
  uint64_t counter = 1;
  bool configured = false;
  int copies() const { return spec.bend == Bend::Copies ? std::clamp(spec.copies, 1, maxCopies) : 1; }
  int lead() const {
    int best = -1;
    for (int i = 0; i < slots; ++i)
      if (slot[size_t(i)].on && (best < 0 || slot[size_t(i)].order > slot[size_t(best)].order))
        best = i;
    return best;
  }
  // One copy's wheel, pressure, slide and pan are brought to what a slot holds; only what differs is sent.
  template <class Sink> void bring(Sink &sink, int sample, int c, const Slot &s) {
    auto &k = copy[size_t(c)];
    const int b = bend14(s.bend, spec.range);
    if (k.bend != b) {
      k.bend = b;
      sink.emit(c, sample, uint8_t(0xE0), uint8_t(b & 0x7F), uint8_t((b >> 7) & 0x7F));
    }
    if (k.pressure != s.pressure) {
      k.pressure = s.pressure;
      sink.emit(c, sample, uint8_t(0xD0), uint8_t(s.pressure), uint8_t(0));
    }
    if (k.slide != s.slide) {
      k.slide = s.slide;
      sink.emit(c, sample, uint8_t(0xB0), uint8_t(74), uint8_t(s.slide));
    }
    if (k.pan != s.pan) {
      k.pan = s.pan;
      sink.emit(c, sample, uint8_t(0xB0), uint8_t(10), uint8_t(s.pan));
    }
    if (s.extra >= 0 && k.extra != s.extra) {
      k.extra = s.extra;
      sink.emit(c, sample, uint8_t(0xB0), uint8_t(spec.extra), uint8_t(s.extra));
    }
    for (size_t m = 0; m < s.more.size(); ++m)
      if (spec.more[m] >= 0 && s.more[m] >= 0 && k.more[m] != s.more[m]) {
        k.more[m] = s.more[m];
        sink.emit(c, sample, uint8_t(0xB0), uint8_t(spec.more[m]), uint8_t(s.more[m]));
      }
  }
  template <class Sink> void follow(Sink &sink, int sample, int index) {
    const Slot &s = slot[size_t(index)];
    if (!s.on)
      return;
    if (spec.bend == Bend::Copies)
      bring(sink, sample, s.copy, s);
    else if (spec.bend == Bend::Wheel && lead() == index)
      bring(sink, sample, 0, s);
  }
  template <class Sink> void configure(Sink &sink, int sample) {
    configured = true;
    auto rpn = [&](int c, int channel, int semis, int cents) {
      sink.emit(c, sample, uint8_t(0xB0 | channel), uint8_t(101), uint8_t(0));
      sink.emit(c, sample, uint8_t(0xB0 | channel), uint8_t(100), uint8_t(0));
      sink.emit(c, sample, uint8_t(0xB0 | channel), uint8_t(6), uint8_t(semis));
      sink.emit(c, sample, uint8_t(0xB0 | channel), uint8_t(38), uint8_t(cents));
    };
    if (spec.bend == Bend::Mpe) {
      // A lower zone of fifteen member channels, each bending 48 semitones.
      sink.emit(0, sample, uint8_t(0xB0), uint8_t(101), uint8_t(0));
      sink.emit(0, sample, uint8_t(0xB0), uint8_t(100), uint8_t(6));
      sink.emit(0, sample, uint8_t(0xB0), uint8_t(6), uint8_t(15));
      for (int channel = 1; channel < 16; ++channel)
        rpn(0, channel, int(heardRange), 0);
    } else if (spec.sendRange) {
      const int semis = int(std::floor(spec.range)), cents = int(std::lround((spec.range - std::floor(spec.range)) * 100));
      for (int c = 0; c < copies(); ++c)
        rpn(c, 0, semis, cents);
    }
  }

public:
  Feed() { clear(); }
  // Forgets everything without sending anything (the instruments were just made, or are gone).
  void clear() {
    for (auto &s : slot)
      s = Slot{};
    for (auto &c : copy)
      c = Copy{};
    for (auto &row : liveKey)
      row.fill(int8_t(-1));
    pending.fill(0);
    configured = false;
    counter = 1;
  }
  const Spec &settings() const { return spec; }
  // New settings for the layer. When what the instrument is sent changes in kind (the way of
  // bending, the number of copies, the range), what sounds is ended first and the instrument is
  // told again; a change of keys, velocities or transposition takes effect with the next note.
  template <class Sink> void set(Sink &sink, const Spec &next, int sample = 0) {
    const bool again = next.bend != spec.bend || next.copies != spec.copies || next.range != spec.range || next.sendRange != spec.sendRange;
    if (again)
      stop(sink, sample);
    spec = next;
    if (again)
      configured = false;
  }
  int sounding() const {
    int n = 0;
    for (auto &s : slot)
      n += s.on;
    return n;
  }
  // The player is about to start note `route` in `index` (bend::Player calls sink.source).
  void source(int index, uint32_t route) {
    if (index >= 0 && index < slots)
      pending[size_t(index)] = route;
  }
  // One message of the stream the rack hears.
  template <class Sink> void midi(Sink &sink, int sample, uint8_t status, uint8_t a, uint8_t b) {
    const int kind = status & 0xF0, channel = status & 0x0F;
    if (channel == 0)
      return; // the master channel carries nothing a layer needs
    if (!configured)
      configure(sink, sample);
    const int index = channel - 1;
    Slot &s = slot[size_t(index)];
    if (kind == 0x90 && b > 0) {
      if (s.on)
        off(sink, sample, index);
      const uint32_t route = pending[size_t(index)];
      if ((route != 0 && (route & spec.bit) == 0) || a < spec.loKey || a > spec.hiKey || b < spec.loVel || b > spec.hiVel)
        return;
      s.key = std::clamp(int(a) + spec.transpose, 0, 127);
      s.order = counter++;
      if (spec.bend == Bend::Mpe) {
        s.on = true;
        sink.emit(0, sample, uint8_t(0x90 | channel), uint8_t(s.key), b);
        return;
      }
      int c = 0;
      if (spec.bend == Bend::Copies) {
        // The copy that has been free the longest; when none is free, the one whose note started first gives way.
        c = -1;
        for (int i = 0; i < copies(); ++i)
          if (copy[size_t(i)].slot < 0 && (c < 0 || copy[size_t(i)].used < copy[size_t(c)].used))
            c = i;
        if (c < 0) {
          c = 0;
          for (int i = 1; i < copies(); ++i)
            if (slot[size_t(copy[size_t(i)].slot)].order < slot[size_t(copy[size_t(c)].slot)].order)
              c = i;
          off(sink, sample, copy[size_t(c)].slot);
        }
        copy[size_t(c)].slot = index;
        copy[size_t(c)].used = counter++;
      }
      s.copy = c;
      s.on = true;
      bring(sink, sample, c, s); // the note starts on its own pitch, pressure, slide and side
      sink.emit(c, sample, uint8_t(0x90), uint8_t(s.key), b);
      return;
    }
    if (kind == 0x80 || kind == 0x90) {
      off(sink, sample, index);
      return;
    }
    if (kind == 0xE0)
      s.bend = semitonesOf(int(a) | (int(b) << 7));
    else if (kind == 0xD0)
      s.pressure = a;
    else if (kind == 0xB0 && a == 74)
      s.slide = b;
    else if (kind == 0xB0 && a == 10)
      s.pan = b;
    else if (kind == 0xB0 && a == spec.extra)
      s.extra = b;
    else if (kind == 0xB0 && (a == spec.more[0] || a == spec.more[1] || a == spec.more[2]))
      s.more[a == spec.more[0] ? 0 : a == spec.more[1] ? 1 : 2] = b;
    else
      return;
    if (spec.bend == Bend::Mpe)
      sink.emit(0, sample, status, a, b); // on its own channel it may run ahead of its note
    else if (spec.bend == Bend::Wheel && lead() < 0)
      bring(sink, sample, 0, s); // nothing sounds: the instrument is put where the stream is (a wheel is not left bent for what is played next)
    else
      follow(sink, sample, index);
  }
  template <class Sink> void off(Sink &sink, int sample, int index) {
    Slot &s = slot[size_t(index)];
    if (!s.on)
      return;
    s.on = false;
    if (spec.bend == Bend::Mpe) {
      sink.emit(0, sample, uint8_t(0x80 | (index + 1)), uint8_t(s.key), uint8_t(0));
      return;
    }
    sink.emit(s.copy, sample, uint8_t(0x80), uint8_t(s.key), uint8_t(0));
    if (spec.bend == Bend::Copies) {
      copy[size_t(s.copy)].slot = -1;
      copy[size_t(s.copy)].used = counter++;
    } else if (const int next = lead(); next >= 0)
      bring(sink, sample, 0, slot[size_t(next)]); // the note that is left gets its own bend back
  }
  // Ends every note of the clip and puts every wheel back in the middle.
  template <class Sink> void stop(Sink &sink, int sample = 0) {
    for (int i = 0; i < slots; ++i)
      off(sink, sample, i);
    if (spec.bend == Bend::Mpe)
      return;
    for (int c = 0; c < copies(); ++c) {
      Slot rest;
      rest.extra = copy[size_t(c)].extra >= 0 ? restOf(spec.extra) : -1;
      for (size_t m = 0; m < rest.more.size(); ++m)
        rest.more[m] = copy[size_t(c)].more[m] >= 0 && spec.more[m] >= 0 ? restOf(spec.more[m]) : -1;
      bring(sink, sample, c, rest);
    }
  }
  // The instrument was spoken to behind the feed's back (it was listened to, see Core/MpeProbe.h):
  // what sounds is ended and the instrument is told everything again with the next message.
  template <class Sink> void again(Sink &sink, int sample = 0) {
    stop(sink, sample);
    liveOff(sink, sample);
    for (auto &c : copy)
      c = Copy{};
    configured = false;
  }
  // A message from outside the clip: a keyboard, a key of the page. Notes keep to the layer's keys
  // and velocities and are transposed; everything else passes. It goes to the first copy.
  template <class Sink> void live(Sink &sink, int sample, uint8_t status, uint8_t a, uint8_t b) {
    const int kind = status & 0xF0, channel = status & 0x0F;
    if (!configured)
      configure(sink, sample);
    if (kind == 0x90 && b > 0) {
      if (a < spec.loKey || a > spec.hiKey || b < spec.loVel || b > spec.hiVel)
        return;
      auto &sent = liveKey[size_t(channel)][a & 0x7F];
      if (sent >= 0)
        sink.emit(0, sample, uint8_t(0x80 | channel), uint8_t(sent), uint8_t(0));
      sent = int8_t(std::clamp(int(a) + spec.transpose, 0, 127));
      sink.emit(0, sample, status, uint8_t(sent), b);
    } else if (kind == 0x80 || kind == 0x90) {
      auto &sent = liveKey[size_t(channel)][a & 0x7F];
      if (sent < 0)
        return;
      sink.emit(0, sample, uint8_t(0x80 | channel), uint8_t(sent), b);
      sent = -1;
    } else if (status < 0xF0)
      sink.emit(0, sample, status, a, b);
  }
  // Every key played from outside is let go.
  template <class Sink> void liveOff(Sink &sink, int sample = 0) {
    for (int channel = 0; channel < 16; ++channel)
      for (int key = 0; key < 128; ++key)
        if (auto &sent = liveKey[size_t(channel)][size_t(key)]; sent >= 0) {
          sink.emit(0, sample, uint8_t(0x80 | channel), uint8_t(sent), uint8_t(0));
          sent = -1;
        }
  }
};
} // namespace autoaudio::rack
