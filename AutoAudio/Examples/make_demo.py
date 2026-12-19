"""Generate an original 32-second, 120 BPM DAW test session. Python standard library only."""
import argparse
import math
import random
import struct
import wave
from pathlib import Path

RATE = 44100
BEAT = 0.5
TAU = 2 * math.pi


def note(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def render(folder):
    folder.mkdir(parents=True, exist_ok=True)
    randomizer = random.Random(1729)
    roots = (45, 41, 48, 43)
    # A minor, F major, C major, G major. Each chord lasts one bar.
    chords = ((57, 60, 64), (53, 57, 60), (60, 64, 67), (55, 59, 62))
    files = {}
    try:
        for name in ('Rhythm', 'Harmony', 'Pre-master'):
            handle = wave.open(str(folder / (name + '.wav')), 'wb')
            handle.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
            files[name] = handle
        for bar in range(16):
            root = note(roots[bar % 4])
            pitches = [note(n) for n in chords[bar % 4]]
            parts = {name: bytearray() for name in files}
            for i in range(RATE * 2):
                t = i / RATE
                beat = int(t / BEAT)
                beat_time = t - BEAT * beat
                kick = .42 * math.exp(-beat_time * 16) * math.sin(TAU * (49 * beat_time + 2.5 * (1 - math.exp(-beat_time * 32))))
                snare = .19 * math.exp(-beat_time * 22) * randomizer.uniform(-1, 1) if beat % 2 else 0
                hat = .06 * math.exp(-(t % .25) * 68) * randomizer.uniform(-1, 1)
                bass = .15 * math.exp(-beat_time * 3) * math.sin(TAU * root * t)
                rhythm = kick + snare + hat + bass
                arp_time = t % .25
                arp_pitch = pitches[int(t / .25) % 3]
                arp = .15 * min(1, arp_time * 130) * math.exp(-arp_time * 12) * math.sin(TAU * arp_pitch * 2 * t)
                env = min(1, t * 7, (2 - t) * 8) * (.65 if bar < 8 else 1)
                pad = [env * .05 * sum(math.sin(TAU * p * (1 + c * .001) * t) for p in pitches) for c in (-1, 1)]
                harmony = [p + arp for p in pad]
                levels = {'Rhythm': (rhythm, rhythm), 'Harmony': harmony,
                          'Pre-master': [rhythm + h for h in harmony]}
                for name, pair in levels.items():
                    parts[name].extend(struct.pack('<hh', *(round(32767 * max(-1, min(1, x))) for x in pair)))
            for name, data in parts.items():
                files[name].writeframes(data)
    finally:
        for handle in files.values():
            handle.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path, nargs='?', default=Path('AutoAudio-Demo'))
    render(parser.parse_args().folder)
