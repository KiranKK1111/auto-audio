#pragma once
// Cross-instance coordination, session protocol 7 (autoaudio::sessionProtocol): snapshots carry the kind of mixing.
// Process-local registry of Auto Mixer instances. Instances publish compact feature snapshots and
// receive versioned commands; audio never travels through here. Grouping is automatic: instances
// are "co-playing" when their host transports agree, which is how separate open projects in one
// host process stay apart without the user naming sessions.
#include "../Core/Types.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
namespace autoaudio::session {
constexpr int64_t heartbeatTimeoutMs = 3000;     // stale-instance detection
constexpr double transportToleranceSeconds = 1.0; // co-playing alignment window
struct Snapshot {
  std::string id, name;
  Features features;  // committed analysis snapshot (input side)
  Plan plan;          // committed plan
  double transportSeconds = -1; // host position when published, -1 = unknown
  bool playing = false, stable = false, holding = false;
  int64_t heartbeatMs = 0;
  uint64_t sessionBatch = 0; // last session batch this instance applied
  int role = 0;              // the role the user chose (Role), 0 = automatic
  int kind = 0;              // vocal or instrument mixing (MixKind), 0 = not chosen (protocol 7)
  int protocol = sessionProtocol;
};
struct Command {
  uint64_t batch = 0;
  uint32_t basePlanVersion = 0; // the plan the command was computed from
  Settings settings;
  std::vector<std::string> reasons;
  std::string coordinator;
  int protocol = sessionProtocol;
};
// Live levels shared between the audio threads of the instances in one process (lock-free; no
// audio travels through here). Each playing track publishes three numbers of its output per block:
// the envelope of its voice band (1-4 kHz), the envelope of its low end (< 120 Hz) and its 3 s
// power, with what it is (Settings::liveKind) and its transport position. The others read them to
// make room for a lead voice, to let a bass step aside for a kick and to hold the voice against the
// music, without any routing in the host.
struct LiveSlot {
  std::atomic<uint64_t> owner{0};
  std::atomic<float> voice{0}, low{0}, power{0};
  std::array<std::atomic<float>, liveBands> band{}; // power of the track in each live band
  std::atomic<int> priority{0};                     // Settings::livePriority
  std::atomic<int> kind{0};
  std::atomic<double> transport{-1};
  std::atomic<bool> playing{false};
  std::atomic<int64_t> stampMs{0};
  // The first sample of the block this instance last put out, and where in the song that block
  // began. An instance whose input block begins with exactly that sample at that place is fed by
  // this one: the two sit on the same channel, one after the other (product 2.3.0).
  std::atomic<int64_t> signIndex{INT64_MIN};
  std::atomic<float> signValue{0};
  std::atomic<int64_t> followedMs{0}; // when an instance after this one last recognised it
  std::atomic<uint64_t> nameHash{0};  // the host's name of the channel: the same for two on one channel
};
struct LiveView {
  float voice = 0, kick = 0, musicPower = 0; // lead-voice envelope, drum low-end envelope, power of everything but lead voices
  std::array<float, liveBands> above{};      // band power of the co-playing tracks of higher priority
  std::array<float, liveBands> all{};        // band power of all other co-playing tracks
  int peers = 0;
};
class LiveBus {
public:
  static constexpr int capacity = 64;
  static std::array<LiveSlot, capacity> &slots() {
    static std::array<LiveSlot, capacity> s;
    return s;
  }
  static int claim(uint64_t id) {
    auto &s = slots();
    for (int i = 0; i < capacity; ++i) {
      uint64_t expected = 0;
      if (s[size_t(i)].owner.compare_exchange_strong(expected, id))
        return i;
    }
    return -1;
  }
  static void release(int slot) {
    if (slot < 0 || slot >= capacity)
      return;
    auto &s = slots()[size_t(slot)];
    s.voice.store(0);
    s.low.store(0);
    s.power.store(0);
    for (auto &b : s.band)
      b.store(0);
    s.priority.store(0);
    s.playing.store(false);
    s.stampMs.store(0);
    s.signIndex.store(INT64_MIN);
    s.signValue.store(0);
    s.followedMs.store(0);
    s.nameHash.store(0);
    s.owner.store(0);
  }
  // Signature of the block an instance has just put out (audio thread, two stores).
  static void sign(int slot, int64_t index, float value) {
    if (slot < 0 || slot >= capacity)
      return;
    auto &s = slots()[size_t(slot)];
    s.signValue.store(value, std::memory_order_relaxed);
    s.signIndex.store(index, std::memory_order_relaxed);
  }
  // The instance whose output this input block is, or -1. Bit-exact: no measure of likeness.
  // A bus that is fed by one track alone also hears that track's output bit for bit, but it is a
  // different channel with a different name: only an instance on a channel of the same name counts.
  static int upstream(int self, int64_t index, float value) {
    if (self < 0 || self >= capacity)
      return -1;
    auto &all = slots();
    const uint64_t name = all[size_t(self)].nameHash.load(std::memory_order_relaxed);
    for (int i = 0; i < capacity; ++i) {
      if (i == self)
        continue;
      auto &s = all[size_t(i)];
      if (s.owner.load(std::memory_order_relaxed) != 0 && s.signIndex.load(std::memory_order_relaxed) == index &&
          s.signValue.load(std::memory_order_relaxed) == value && s.nameHash.load(std::memory_order_relaxed) == name)
        return i;
    }
    return -1;
  }
  static void publish(int slot, float voice, float low, float power, int kind, double transport, bool playing, int64_t nowMs) {
    if (slot < 0 || slot >= capacity)
      return;
    auto &s = slots()[size_t(slot)];
    s.voice.store(voice, std::memory_order_relaxed);
    s.low.store(low, std::memory_order_relaxed);
    s.power.store(power, std::memory_order_relaxed);
    s.kind.store(kind, std::memory_order_relaxed);
    s.transport.store(transport, std::memory_order_relaxed);
    s.playing.store(playing, std::memory_order_relaxed);
    s.stampMs.store(nowMs, std::memory_order_relaxed);
  }
  // Band powers and priority of a track (DSP revision 12), published with the levels above.
  static void publishBands(int slot, const float *bandPower, int priority) {
    if (slot < 0 || slot >= capacity)
      return;
    auto &s = slots()[size_t(slot)];
    for (int b = 0; b < liveBands; ++b)
      s.band[size_t(b)].store(bandPower[b], std::memory_order_relaxed);
    s.priority.store(priority, std::memory_order_relaxed);
  }
  // What the other co-playing tracks are doing right now (same transport within a second, fresh).
  static LiveView view(int self, double transport, bool playing, int64_t nowMs, int ownPriority = 99) {
    LiveView v;
    if (transport < 0 || !playing)
      return v;
    auto &all = slots();
    for (int i = 0; i < capacity; ++i) {
      if (i == self)
        continue;
      auto &s = all[size_t(i)];
      if (s.owner.load(std::memory_order_relaxed) == 0 || !s.playing.load(std::memory_order_relaxed) ||
          nowMs - s.stampMs.load(std::memory_order_relaxed) > 400 ||
          std::abs(s.transport.load(std::memory_order_relaxed) - transport) > transportToleranceSeconds)
        continue;
      ++v.peers;
      const int kind = s.kind.load(std::memory_order_relaxed);
      if (kind == 1)
        v.voice = std::max(v.voice, s.voice.load(std::memory_order_relaxed));
      else
        v.musicPower += s.power.load(std::memory_order_relaxed);
      if (kind == 3)
        v.kick = std::max(v.kick, s.low.load(std::memory_order_relaxed));
      const bool higher = s.priority.load(std::memory_order_relaxed) > ownPriority;
      for (int b = 0; b < liveBands; ++b) {
        const float power = s.band[size_t(b)].load(std::memory_order_relaxed);
        v.all[size_t(b)] += power;
        if (higher)
          v.above[size_t(b)] += power;
      }
    }
    return v;
  }
};
// The song over its timeline (DSP revision 15). Every playing track writes the power of its
// output into the cell of the song it is at (cells of two seconds, thirty minutes). The sum over
// the tracks is the energy of the song in that cell, known for every part that has played once.
// How full a section is, is the level of its cell against the median of the known cells.
class SongMap {
public:
  static constexpr int cells = 900;
  static constexpr double cellSeconds = 2;
  using Row = std::array<std::atomic<float>, cells>;
  static std::array<Row, LiveBus::capacity> &rows() {
    static std::array<Row, LiveBus::capacity> r{};
    return r;
  }
  // Rows that hold anything: a session of eight tracks reads eight rows, not all sixty-four.
  static std::array<std::atomic<bool>, LiveBus::capacity> &used() {
    static std::array<std::atomic<bool>, LiveBus::capacity> u{};
    return u;
  }
  static void write(int slot, int cell, float power) {
    if (slot >= 0 && slot < LiveBus::capacity && cell >= 0 && cell < cells) {
      rows()[size_t(slot)][size_t(cell)].store(power, std::memory_order_relaxed);
      used()[size_t(slot)].store(true, std::memory_order_relaxed);
    }
  }
  static void clear(int slot) {
    if (slot >= 0 && slot < LiveBus::capacity) {
      used()[size_t(slot)].store(false, std::memory_order_relaxed);
      for (auto &c : rows()[size_t(slot)])
        c.store(0, std::memory_order_relaxed);
    }
  }
  // The same value for every track of the song: worked out once per half second and cell for the
  // whole process, however many instances ask.
  static float intensityShared(double transport, int64_t nowMs) {
    if (transport < 0)
      return 0;
    static std::atomic<int64_t> stamp{0};
    static std::atomic<int> cell{-1};
    static std::atomic<float> value{0};
    const int at = std::clamp(int(transport / cellSeconds), 0, cells - 1);
    if (cell.load(std::memory_order_relaxed) == at && std::abs(nowMs - stamp.load(std::memory_order_relaxed)) < 450)
      return value.load(std::memory_order_relaxed);
    const float v = intensity(transport);
    value.store(v, std::memory_order_relaxed);
    cell.store(at, std::memory_order_relaxed);
    stamp.store(nowMs, std::memory_order_relaxed);
    return v;
  }
  // -1 (sparse) .. 1 (full): 6 dB under / over the median level of the known cells, averaged with
  // the neighbouring cells. 0 until fifteen cells (half a minute of the song) are known.
  static float intensity(double transport) {
    if (transport < 0)
      return 0;
    std::array<float, cells> level{}, known;
    auto &r = rows();
    auto &u = used();
    for (int s = 0; s < LiveBus::capacity; ++s) {
      if (!u[size_t(s)].load(std::memory_order_relaxed))
        continue;
      for (int c = 0; c < cells; ++c)
        level[size_t(c)] += r[size_t(s)][size_t(c)].load(std::memory_order_relaxed);
    }
    size_t count_known = 0;
    for (int c = 0; c < cells; ++c) {
      const float sum = level[size_t(c)];
      level[size_t(c)] = sum > 1.e-9f ? 10 * std::log10(sum) : -200.f;
      if (sum > 1.e-9f)
        known[count_known++] = level[size_t(c)];
    }
    if (count_known < 15)
      return 0;
    std::nth_element(known.begin(), known.begin() + long(count_known / 2), known.begin() + long(count_known));
    const float median = known[count_known / 2];
    const int at = std::clamp(int(transport / cellSeconds), 0, cells - 1);
    float sum = 0;
    int count = 0;
    for (int c = std::max(0, at - 1); c <= std::min(cells - 1, at + 1); ++c)
      if (level[size_t(c)] > -199) {
        sum += level[size_t(c)];
        ++count;
      }
    if (!count || level[size_t(at)] < -199)
      return 0;
    return std::clamp((sum / float(count) - median) / 6, -1.f, 1.f);
  }
};
// Taps (DSP revision 17, finer than 16). Every playing track writes its signal below 1.5 kHz,
// reduced to about 5600 values a second, at the position of the song it belongs to. Two tracks that
// carry the same source (a bass through DI and amplifier, two microphones on one drum) are found
// by their correlation: its sign tells whether they cancel, its lag which of them arrives early.
class LowTap {
public:
  static constexpr int size = 16384;
  struct Row {
    std::array<std::atomic<float>, size> data{};
    std::atomic<int64_t> latest{-1};
  };
  static std::array<Row, LiveBus::capacity> &rows() {
    static std::array<Row, LiveBus::capacity> r{};
    return r;
  }
  static void write(int slot, int64_t index, float value) {
    if (slot < 0 || slot >= LiveBus::capacity || index < 0)
      return;
    auto &row = rows()[size_t(slot)];
    row.data[size_t(index % size)].store(value, std::memory_order_relaxed);
    row.latest.store(index, std::memory_order_relaxed);
  }
  static void clear(int slot) {
    if (slot < 0 || slot >= LiveBus::capacity)
      return;
    auto &row = rows()[size_t(slot)];
    row.latest.store(-1, std::memory_order_relaxed);
    for (auto &v : row.data)
      v.store(0, std::memory_order_relaxed);
  }
  struct Relation {
    float correlation = 0; // -1 .. 1 at the nearest lag where the two agree or cancel strongly
    int lag = 0;           // in values: positive when the second track carries the first one late
    float lagFine = 0;     // the same, between the values (from the curve around the peak)
    bool valid = false;    // both tracks played the same stretch and carry signal there
  };
  static Relation relation(int a, int b, int maxLag = 34, int length = 4096) {
    Relation out;
    if (a < 0 || b < 0 || a >= LiveBus::capacity || b >= LiveBus::capacity || a == b)
      return out;
    auto &ra = rows()[size_t(a)], &rb = rows()[size_t(b)];
    const int64_t la = ra.latest.load(std::memory_order_relaxed), lb = rb.latest.load(std::memory_order_relaxed);
    if (la < 0 || lb < 0 || std::abs(la - lb) > size / 4)
      return out;
    const int64_t end = std::min(la, lb) - maxLag, start = end - length;
    if (start - maxLag <= std::max(la, lb) - size || start - maxLag < 0)
      return out;
    // Scratch that is kept per thread: a check allocates nothing after the first one.
    thread_local std::vector<float> x, y;
    thread_local std::vector<double> r;
    x.resize(static_cast<size_t>(length));
    y.resize(static_cast<size_t>(length + 2 * maxLag));
    double xx = 0;
    for (int i = 0; i < length; ++i) {
      x[size_t(i)] = ra.data[size_t((start + i) % size)].load(std::memory_order_relaxed);
      xx += double(x[size_t(i)]) * x[size_t(i)];
    }
    for (int i = 0; i < length + 2 * maxLag; ++i)
      y[size_t(i)] = rb.data[size_t((start - maxLag + i) % size)].load(std::memory_order_relaxed);
    if (xx / length < 1.e-8)
      return out;
    // Screen (product 2.3.0): the same correlation from every eighth value, at every lag. For a
    // pair that carries the same source it reads what the full sum reads, give or take 0.05; a
    // pair that stays under 0.4 at every lag is unrelated, and the full sum (eight times the
    // work) is not made. Most pairs of a session end here.
    {
      const int step = 8;
      double sx = 0, strongest = 0;
      for (int i = 0; i < length; i += step)
        sx += double(x[size_t(i)]) * x[size_t(i)];
      bool heard = false;
      if (sx > 0)
        for (int lag = -maxLag; lag <= maxLag; ++lag) {
          double xy = 0, yy = 0;
          for (int i = 0; i < length; i += step) {
            const double v = y[size_t(i + maxLag + lag)];
            xy += x[size_t(i)] * v;
            yy += v * v;
          }
          if (yy / (length / step) < 1.e-8)
            continue;
          heard = true;
          strongest = std::max(strongest, std::abs(xy / std::sqrt(sx * yy)));
        }
      if (heard && strongest < .4) {
        out.valid = true; // compared, and unrelated: no figure is given
        return out;
      }
    }
    r.assign(static_cast<size_t>(2 * maxLag + 1), 0.);
    double best = 0;
    for (int lag = -maxLag; lag <= maxLag; ++lag) {
      double xy = 0, yy = 0;
      for (int i = 0; i < length; ++i) {
        const double v = y[size_t(i + maxLag + lag)];
        xy += x[size_t(i)] * v;
        yy += v * v;
      }
      if (yy / length < 1.e-8)
        continue;
      r[size_t(lag + maxLag)] = xy / std::sqrt(xx * yy);
      best = std::max(best, std::abs(r[size_t(lag + maxLag)]));
      out.valid = true;
    }
    if (!out.valid)
      return out;
    // A periodic source agrees again one period later and cancels half a period later. Of all
    // lags that come within a tenth of the strongest, the nearest local peak is the true relation.
    int chosen = 0;
    bool found = false;
    for (int distance = 0; distance <= maxLag && !found; ++distance)
      for (int lag : {distance, -distance}) {
        const double v = std::abs(r[size_t(lag + maxLag)]);
        const double left = lag > -maxLag ? std::abs(r[size_t(lag + maxLag - 1)]) : 0, right = lag < maxLag ? std::abs(r[size_t(lag + maxLag + 1)]) : 0;
        if (v >= .9 * best && v >= left && v >= right) {
          chosen = lag;
          found = true;
          break;
        }
      }
    out.lag = chosen;
    out.correlation = float(r[size_t(chosen + maxLag)]);
    out.lagFine = float(chosen);
    if (chosen > -maxLag && chosen < maxLag) {
      const double l = std::abs(r[size_t(chosen + maxLag - 1)]), c = std::abs(r[size_t(chosen + maxLag)]), rr = std::abs(r[size_t(chosen + maxLag + 1)]);
      const double d = l - 2 * c + rr;
      if (std::abs(d) > 1.e-9)
        out.lagFine = float(chosen + std::clamp(.5 * (l - rr) / d, -.5, .5));
    }
    return out;
  }
};
// The link from Auto Master to the Auto Mixers of the same host (DSP revision 17). The two
// products are separate modules, so the block lives in memory named after the process (Windows)
// and is the same for both; elsewhere it is shared inside one module only. Auto Master writes the
// cuts it would make to the whole mix, in the ten live bands; the tracks that cause them take over
// a share and say that they are there, and Auto Master then leaves that share to them.
struct MasterBlock {
  std::array<std::atomic<float>, liveBands> cutDb{};
  std::atomic<double> transport{-1};
  std::atomic<int64_t> masterStampMs{0}, trackStampMs{0};
};
#if defined(_WIN32)
extern "C" {
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *, void *, unsigned long, unsigned long, unsigned long, const char *);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *, unsigned long, unsigned long, unsigned long, size_t);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
}
#endif
class MasterLink {
public:
  // One clock for both modules.
  static int64_t now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  }
  static MasterBlock &block() {
    static MasterBlock *shared = [] {
      static MasterBlock local;
      MasterBlock *b = &local;
#if defined(_WIN32)
      const std::string name = "Local\\AutoAudio.MasterLink.6." + std::to_string(GetCurrentProcessId());
      if (void *mapping = CreateFileMappingA(reinterpret_cast<void *>(static_cast<intptr_t>(-1)), nullptr, 4 /* read-write */, 0,
                                             static_cast<unsigned long>(sizeof(MasterBlock)), name.c_str()))
        if (void *view = MapViewOfFile(mapping, 0xF001F /* all access */, 0, 0, sizeof(MasterBlock)))
          b = static_cast<MasterBlock *>(view); // fresh memory is zero: no cuts, no stamps
#endif
      return b;
    }();
    return *shared;
  }
  // Auto Master: the cuts it asks of the tracks (dB per band, >= 0).
  static void request(const std::array<float, liveBands> &cutDb, double transport, int64_t nowMs) {
    auto &b = block();
    for (int i = 0; i < liveBands; ++i)
      b.cutDb[size_t(i)].store(std::clamp(cutDb[size_t(i)], 0.f, limits::maxMasterTrimDb), std::memory_order_relaxed);
    b.transport.store(transport, std::memory_order_relaxed);
    b.masterStampMs.store(nowMs, std::memory_order_relaxed);
  }
  // A track: the cuts asked for right now (zero when no master is playing the same song), and
  // the sign of life the master waits for.
  static std::array<float, liveBands> asked(double transport, bool playing, int64_t nowMs) {
    std::array<float, liveBands> out{};
    auto &b = block();
    if (!playing || transport < 0)
      return out;
    b.trackStampMs.store(nowMs, std::memory_order_relaxed);
    if (nowMs - b.masterStampMs.load(std::memory_order_relaxed) > 3000 ||
        std::abs(b.transport.load(std::memory_order_relaxed) - transport) > 2 * transportToleranceSeconds)
      return out;
    for (int i = 0; i < liveBands; ++i)
      out[size_t(i)] = b.cutDb[size_t(i)].load(std::memory_order_relaxed);
    return out;
  }
  static bool tracksPresent(int64_t nowMs) { return nowMs - block().trackStampMs.load(std::memory_order_relaxed) <= 3000; }
  static void reset() {
    auto &b = block();
    for (auto &c : b.cutDb)
      c.store(0);
    b.transport.store(-1);
    b.masterStampMs.store(0);
    b.trackStampMs.store(0);
  }
};
class Registry {
  mutable std::mutex mutex;
  std::map<std::string, Snapshot> nodes;
  std::map<std::string, Command> inbox;
  uint64_t nextBatch = 1;

public:
  static Registry &instance() {
    static Registry r;
    return r;
  }
  void publish(const Snapshot &s) {
    std::lock_guard lock(mutex);
    nodes[s.id] = s;
  }
  // The part of a snapshot that changes all the time, written in place: nothing is copied or
  // allocated. False when the instance has not published a full snapshot yet.
  bool beat(const std::string &id, double transportSeconds, bool playing, bool stable, bool holding, uint64_t sessionBatch, int64_t nowMs) {
    std::lock_guard lock(mutex);
    auto it = nodes.find(id);
    if (it == nodes.end())
      return false;
    auto &s = it->second;
    s.transportSeconds = transportSeconds;
    s.playing = playing;
    s.stable = stable;
    s.holding = holding;
    s.sessionBatch = sessionBatch;
    s.heartbeatMs = nowMs;
    return true;
  }
  // What an instance needs to know about its group on every tick, read in place.
  struct Summary {
    int size = 0;               // co-playing instances including the caller, 0 when it is unknown
    bool coordinator = false;   // the caller has the smallest id of the group
    bool allStable = false;     // every member is stable and has valid measurements
    uint64_t configuration = 0; // as configuration(group(...))
  };
  Summary summary(const std::string &self, int64_t nowMs) const {
    std::lock_guard lock(mutex);
    Summary out;
    auto me = nodes.find(self);
    if (me == nodes.end())
      return out;
    uint64_t h = 1469598103934665603ull;
    out.allStable = true;
    bool first = true;
    for (auto &[id, s] : nodes) {
      if (id != self && !aligned(me->second, s, nowMs))
        continue;
      ++out.size;
      if (first)
        out.coordinator = id == self; // the map is sorted: the first member has the smallest id
      first = false;
      out.allStable = out.allStable && s.stable && s.features.valid;
      for (unsigned char c : id)
        h = (h ^ c) * 1099511628211ull;
      h = (h ^ (s.plan.version + 1)) * 1099511628211ull;
    }
    out.configuration = h;
    return out;
  }
  void remove(const std::string &id) {
    std::lock_guard lock(mutex);
    nodes.erase(id);
    inbox.erase(id);
  }
  size_t size() const {
    std::lock_guard lock(mutex);
    return nodes.size();
  }
  static bool aligned(const Snapshot &a, const Snapshot &b, int64_t nowMs) {
    if (nowMs - a.heartbeatMs > heartbeatTimeoutMs || nowMs - b.heartbeatMs > heartbeatTimeoutMs)
      return false;
    if (a.transportSeconds < 0 || b.transportSeconds < 0)
      return false; // unknown transport: never assume the same project
    if (a.playing != b.playing)
      return false;
    auto extrapolate = [&](const Snapshot &s) {
      return s.transportSeconds + (s.playing ? double(nowMs - s.heartbeatMs) / 1000. : 0.);
    };
    return std::abs(extrapolate(a) - extrapolate(b)) <= transportToleranceSeconds;
  }
  // Alive, transport-aligned peers including the caller itself (sorted by id).
  std::vector<Snapshot> group(const std::string &self, int64_t nowMs) const {
    std::lock_guard lock(mutex);
    std::vector<Snapshot> out;
    auto me = nodes.find(self);
    if (me == nodes.end())
      return out;
    for (auto &[id, s] : nodes)
      if (id == self || aligned(me->second, s, nowMs))
        out.push_back(s);
    return out;
  }
  // Deterministic election: the smallest id in the group coordinates.
  static std::string coordinator(const std::vector<Snapshot> &group) {
    std::string best;
    for (auto &s : group)
      if (best.empty() || s.id < best)
        best = s.id;
    return best;
  }
  // Hash of the membership and plan versions, so a session pass runs once per configuration.
  static uint64_t configuration(const std::vector<Snapshot> &group) {
    uint64_t h = 1469598103934665603ull;
    for (auto &s : group) {
      for (unsigned char c : s.id)
        h = (h ^ c) * 1099511628211ull;
      h = (h ^ (s.plan.version + 1)) * 1099511628211ull;
    }
    return h;
  }
  uint64_t newBatch() {
    std::lock_guard lock(mutex);
    return nextBatch++;
  }
  void post(const std::string &to, const Command &c) {
    std::lock_guard lock(mutex);
    if (nodes.count(to))
      inbox[to] = c;
  }
  std::optional<Command> take(const std::string &id) {
    std::lock_guard lock(mutex);
    auto it = inbox.find(id);
    if (it == inbox.end())
      return std::nullopt;
    Command c = std::move(it->second);
    inbox.erase(it);
    return c;
  }
  std::optional<Snapshot> find(const std::string &id) const {
    std::lock_guard lock(mutex);
    auto it = nodes.find(id);
    if (it == nodes.end())
      return std::nullopt;
    return it->second;
  }
};
} // namespace autoaudio::session
