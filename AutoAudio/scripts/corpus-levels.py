import os, json, subprocess, statistics

ROOT = 'D:/tmp/corpus/musdb7'
# The integration executable of this checkout (scripts/build-windows.ps1 -IntegrationTests).
EXE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'build', 'AutoMixerIntegrationTests.exe')
CACHE = 'D:/tmp/corpus/levels.json'


def lufs(path):
    out = subprocess.run([EXE, '--features', path.replace('/', '\\')], capture_output=True, text=True).stdout
    try:
        return json.loads(out[out.index('{'):out.rindex('}') + 1])['lufs']
    except Exception:
        return None


if os.path.exists(CACHE):
    rows = json.load(open(CACHE))
else:
    rows = []
    for split in ('train', 'test'):
        for song in sorted(os.listdir(os.path.join(ROOT, split))):
            d = os.path.join(ROOT, split, song)
            rows.append((song, {k: lufs(os.path.join(d, k + '.wav')) for k in ('vocals', 'drums', 'bass', 'other', 'accompaniment')}))
    json.dump(rows, open(CACHE, 'w'))
print(len(rows), 'songs')


def pct(v, p):
    v = sorted(v)
    k = (len(v) - 1) * p / 100
    f = int(k)
    return v[f] + (v[min(f + 1, len(v) - 1)] - v[f]) * (k - f)


for part in ('drums', 'bass', 'other', 'accompaniment'):
    d = [v[part] - v['vocals'] for _, v in rows if v[part] is not None and v['vocals'] is not None and v['vocals'] > -40 and v[part] > -45]
    print(f"{part:14s} relative to the vocal, n={len(d)}: 10% {pct(d,10):+.1f}  25% {pct(d,25):+.1f}  median {pct(d,50):+.1f}  75% {pct(d,75):+.1f}  90% {pct(d,90):+.1f} dB")
