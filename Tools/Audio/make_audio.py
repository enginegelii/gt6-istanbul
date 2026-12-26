"""Original procedural audio for the game: one music track and the first sound effects. Everything is synthesised here, nothing is sampled.

Output: Tools/Audio/out/*.wav (44.1 kHz, 16 bit). Import into Unreal with Tools/UnrealPython/import_audio.py.
Deterministic (fixed seed).

Music: "Bogaz Neon" - 104 BPM synthwave in D Hicaz (D Eb F# G A Bb C): pulsing saw bass, arpeggio, pad, a reed-like lead with ornaments,
four-on-the-floor drums with a darbuka-style maksum pattern on top. 64 bars, loops seamlessly.
"""
import math
import pathlib
import wave

import numpy as np
from scipy import signal

SR = 44100
OUT = pathlib.Path(__file__).parent / "out"
rng = np.random.default_rng(1453)


def hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def env(n, a, d, s, r):
    """ADSR over n samples (a, d, r in seconds; s level)."""
    a, d, r = int(a * SR), int(d * SR), int(r * SR)
    e = np.full(n + r, s)
    k = min(a, n + r)
    e[:k] = np.linspace(0, 1, k, endpoint=False)
    k2 = min(a + d, n + r)
    if k2 > k:
        e[k:k2] = np.linspace(1, s, k2 - k, endpoint=False)
    e[n:] = np.linspace(e[n - 1] if n > 0 else s, 0, r)
    return e


def saw(freq, n, cutoff, vib=None, square=0.0):
    """Band-limited saw (or saw/square mix) by additive synthesis; harmonics roll off above cutoff."""
    f = np.full(n, float(freq)) if np.isscalar(freq) else freq
    if vib is not None:
        f = f * vib
    ph = 2 * np.pi * np.cumsum(f) / SR
    f0 = float(np.mean(f))
    out = np.zeros(n)
    k = 1
    while k * f0 < min(cutoff * 3.0, SR * 0.45) and k < 60:
        amp = (1.0 / k) / math.sqrt(1 + (k * f0 / cutoff) ** 4)
        if square and k % 2 == 0:
            amp *= (1 - square)
        out += amp * np.sin(k * ph)
        k += 1
    return out


def put(buf, t, x, gain=1.0, pan=0.0):
    i = int(t * SR)
    if i >= buf.shape[0]:
        return
    x = x[: buf.shape[0] - i]
    buf[i:i + len(x), 0] += x * gain * math.sqrt(0.5 * (1 - pan))
    buf[i:i + len(x), 1] += x * gain * math.sqrt(0.5 * (1 + pan))


def reverb_ir(seconds, bright):
    n = int(seconds * SR)
    ir = rng.standard_normal((n, 2)) * np.exp(-np.linspace(0, 6.9, n))[:, None]
    b, a = signal.butter(2, bright / (SR / 2))
    ir = signal.lfilter(b, a, ir, axis=0)
    ir[: int(0.012 * SR)] *= 0.2
    return ir / np.sqrt((ir ** 2).sum())


def reverb(x, seconds=2.0, bright=5000.0):
    ir = reverb_ir(seconds, bright)
    return np.stack([signal.fftconvolve(x[:, c], ir[:, c])[: x.shape[0]] for c in (0, 1)], axis=1)


def delay(x, time, fb, mix, cross=True):
    d = int(time * SR)
    out = x.copy()
    tap = x.copy()
    for _ in range(6):
        tap = np.roll(tap, d, axis=0) * fb
        tap[:d] = 0
        if cross:
            tap = tap[:, ::-1]
        out += tap * mix
    return out


def loop_fold(x, n):
    """Fold everything after n samples back onto the start so the loop has no gap in its reverb tails."""
    out = x[:n].copy()
    tail = x[n:]
    out[: len(tail)] += tail
    return out


def write(name, x, peak=0.89):
    x = np.asarray(x, dtype=np.float64)
    if x.ndim == 1:
        x = x[:, None]
    x = x / (np.abs(x).max() + 1e-9) * peak
    OUT.mkdir(exist_ok=True)
    with wave.open(str(OUT / name), "wb") as w:
        w.setnchannels(x.shape[1])
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    rms = 20 * math.log10(math.sqrt((x ** 2).mean()) + 1e-9)
    print(f"{name}: {x.shape[0] / SR:.2f} s, {x.shape[1]} ch, rms {rms:.1f} dBFS")


# ------------------------------------------------------------------ music

def music():
    bpm = 104.0
    beat = 60.0 / bpm
    bar = 4 * beat
    s16 = beat / 4
    bars = 64
    n = int(round(bars * bar * SR))
    tail = int(4 * SR)

    def track():
        return np.zeros((n + tail, 2))
    kick_t = []
    drums, bass, arp, pad, lead, perc = track(), track(), track(), track(), track(), track()

    #                root(bass midi), chord tones (midi, around octave 4)
    CH = {"D": (38, (62, 66, 69)), "Cm": (36, (60, 63, 67)), "Gm": (43, (62, 67, 70)), "Eb": (39, (63, 67, 70))}
    prog_a = ["D", "D", "Eb", "D", "D", "D", "Cm", "D"]
    prog_b = ["D", "D", "Cm", "D", "Gm", "Eb", "Cm", "D"]

    def section(b):
        if b < 8:
            return "intro"
        if b < 24:
            return "a"
        if b < 40:
            return "b"
        if b < 48:
            return "break"
        return "c"

    # drum voices
    def kick():
        m = int(0.32 * SR)
        t = np.arange(m) / SR
        f = 46 + 130 * np.exp(-t * 34)
        x = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 9.5)
        x[: int(0.004 * SR)] += rng.standard_normal(int(0.004 * SR)) * 0.25
        return np.tanh(x * 1.8)

    def snare():
        m = int(0.26 * SR)
        t = np.arange(m) / SR
        nz = rng.standard_normal(m)
        b, a = signal.butter(2, [900 / (SR / 2), 7500 / (SR / 2)], "band")
        x = signal.lfilter(b, a, nz) * np.exp(-t * 19) * 1.3 + np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28) * 0.7
        return x

    def hat(length, open_=False):
        m = int(length * SR)
        t = np.arange(m) / SR
        b, a = signal.butter(2, 7200 / (SR / 2), "high")
        return signal.lfilter(b, a, rng.standard_normal(m)) * np.exp(-t * (11 if open_ else 55))

    def dum():
        m = int(0.22 * SR)
        t = np.arange(m) / SR
        return np.sin(2 * np.pi * np.cumsum(72 + 60 * np.exp(-t * 50)) / SR) * np.exp(-t * 17)

    def tek(bright=1.0):
        m = int(0.09 * SR)
        t = np.arange(m) / SR
        b, a = signal.butter(2, [1800 / (SR / 2), 5200 * bright / (SR / 2)], "band")
        return signal.lfilter(b, a, rng.standard_normal(m)) * np.exp(-t * 60) * 2.4 + np.sin(2 * np.pi * 780 * t) * np.exp(-t * 80) * 0.5

    K, SN, HC, HO, DUM, TEK = kick(), snare(), hat(0.06), hat(0.3, True), dum(), tek()

    for b in range(bars):
        sec = section(b)
        t0 = b * bar
        chord = (prog_a if sec in ("intro", "a") else prog_b)[b % 8]
        root, tones = CH[chord]
        full = sec in ("a", "b", "c")
        last = b % 8 == 7

        # drums
        if full:
            for q in range(4):
                kick_t.append(t0 + q * beat)
                put(drums, t0 + q * beat, K, 1.0)
            if last and sec != "c":
                kick_t.append(t0 + 3.5 * beat)
                put(drums, t0 + 3.5 * beat, K, 0.8)
            for q in (1, 3):
                put(drums, t0 + q * beat, SN, 0.62)
            for s in range(16):
                acc = 0.30 if s % 4 == 2 else 0.17 if s % 2 == 0 else 0.10
                put(drums, t0 + s * s16, HO if (s % 4 == 2 and sec != "a") else HC, acc * (1 + 0.15 * rng.standard_normal()), 0.25 if s % 2 else -0.2)
            if last:
                for s in range(8, 16):  # snare roll into the next phrase
                    put(drums, t0 + s * s16, SN, 0.18 + 0.045 * (s - 8))
        # darbuka-style maksum: dum tek . tek dum . tek .   (8th notes)
        if sec != "break" or b % 2 == 0:
            g = 0.55 if sec == "intro" else 0.75
            for s8, v in enumerate("DT.TD.T."):
                if v == "D":
                    put(perc, t0 + s8 * beat / 2, DUM, g * 0.9, -0.15)
                elif v == "T":
                    put(perc, t0 + s8 * beat / 2, TEK, g * 0.55, 0.3)
            if b % 4 == 3:
                for s in (13, 14, 15):
                    put(perc, t0 + s * s16, tek(1.2), 0.35, 0.5)

        # bass: 16th pulse, root with octave jumps
        if sec != "intro":
            pat = [0, 0, 12, 0, 0, 12, 0, 0, 0, 0, 12, 0, 0, 12, 0, 7] if full else [0, None, None, None, None, None, 0, None, None, None, None, None, None, None, None, None]
            for s, off in enumerate(pat):
                if off is None:
                    continue
                dur = s16 * (0.85 if full else 5.5)
                m = int(dur * SR)
                cut = 520 + 420 * (0.5 + 0.5 * math.sin(b * 0.4)) + (500 if off else 0)
                x = saw(hz(root + off), m + int(0.03 * SR), cut, square=0.3)
                x += 0.6 * np.sin(2 * np.pi * hz(root) * np.arange(len(x)) / SR)  # sub
                x *= env(m, 0.004, 0.09, 0.55, 0.03)[: len(x)]
                put(bass, t0 + s * s16, x, 0.62)

        # arpeggio: 16ths over the chord, brighter as sections build
        if sec != "break" or b >= 44:
            order = [0, 1, 2, 1, 0, 2, 1, 2] if b % 2 == 0 else [2, 1, 0, 1, 2, 0, 1, 0]
            bright = {"intro": 900 + 250 * b, "a": 2600, "b": 3200, "break": 1500, "c": 4200}[sec]
            for s in range(16):
                note = tones[order[s % 8]] + (12 if (s // 8 + b) % 2 else 0)
                m = int(s16 * 0.9 * SR)
                x = saw(hz(note), m + int(0.08 * SR), bright, square=0.5) * env(m, 0.003, 0.07, 0.25, 0.08)[: m + int(0.08 * SR)]
                put(arp, t0 + s * s16, x, 0.21, 0.55 if s % 2 else -0.55)

        # pad: slow detuned chord
        m = int(bar * SR)
        e = env(m, 0.5 if sec in ("intro", "break") else 0.12, 0.3, 0.8, 0.7)
        for i, note in enumerate(tones + (tones[0] + 12,)):
            for det in (-0.07, 0.06):
                x = saw(hz(note + det), len(e), 1300 if sec != "c" else 2000)
                put(pad, t0, x * e, 0.085, (-0.6, 0.6, -0.2, 0.3)[i] * (1 if det > 0 else -1))

    # lead: reed-like voice with vibrato, short slides and grace notes
    A4, Bb4, G4, Fs4, Eb4, D4, C5, D5, Eb5, Fs5, G5, A5 = 69, 70, 67, 66, 63, 62, 72, 74, 75, 78, 79, 81
    phrase1 = [(A4, 1.5), (Bb4, .5), (A4, 1), (G4, 1), (Fs4, 1.5), (G4, .5), (A4, 2), (G4, 1), (Fs4, 1), (Eb4, 1.5), (Fs4, .5), (D4, 3), (None, 1),
               (D5, 1.5), (C5, .5), (Bb4, 1), (A4, 1), (Bb4, 1.5), (A4, .5), (G4, 2), (Fs4, 1), (G4, .5), (A4, .5), (G4, 1), (Fs4, .5), (Eb4, .5), (D4, 4)]
    phrase2 = [(D5, 1), (Eb5, .5), (D5, .5), (C5, 1), (Bb4, 1), (A4, 1.5), (Bb4, .5), (C5, 1), (D5, 1), (Eb5, 1.5), (D5, .5), (C5, 1), (Bb4, 1), (A4, 3), (None, 1),
               (G5, 1), (Fs5, .5), (Eb5, .5), (D5, 2), (Eb5, .5), (D5, .5), (C5, .5), (Bb4, .5), (A4, 2), (Bb4, 1), (A4, .5), (G4, .5), (Fs4, 1), (Eb4, 1), (D4, 4)]
    sparse = [(A4, 4), (Bb4, 2), (A4, 2), (G4, 3), (Fs4, 1), (D4, 4), (D5, 4), (C5, 2), (Bb4, 2), (A4, 6), (None, 2)]

    def play(phrase, start_bar, gain, octave=0):
        t = start_bar * bar
        prev = None
        for note, beats in phrase:
            dur = beats * beat
            if note is not None:
                note += octave
                m = int(dur * 0.94 * SR)
                tt = np.arange(m + int(0.12 * SR)) / SR
                f = np.full(len(tt), hz(note))
                if prev is not None and abs(prev - note) <= 4:
                    f *= 2 ** ((prev - note) / 12 * np.exp(-tt * 38))          # slide from the previous note
                elif beats >= 1:
                    f *= 2 ** ((1 / 12) * np.exp(-tt * 55) * (tt > 0.0))       # grace note from a semitone above
                vib = 1 + 0.011 * np.sin(2 * np.pi * 5.6 * tt) * np.clip((tt - 0.16) * 5, 0, 1)
                x = saw(f, len(tt), 2600, vib=vib, square=0.75)
                b_, a_ = signal.butter(2, [600 / (SR / 2), 3400 / (SR / 2)], "band")
                x = 0.55 * x + 0.9 * signal.lfilter(b_, a_, x)                 # nasal formant
                x *= env(m, 0.025, 0.12, 0.8, 0.12)[: len(tt)]
                put(lead, t, x, gain)
                prev = note
            t += dur

    play(phrase1, 24, 0.30)
    play(phrase2, 32, 0.30)
    play(sparse, 40, 0.22)
    play(phrase2, 48, 0.30)
    play(phrase1, 56, 0.30, 12)

    # sidechain: bass, pad and arp duck under every kick
    duck = np.ones(n + tail)
    for t in kick_t:
        i = int(t * SR)
        m = int(0.26 * SR)
        d = 1 - 0.62 * np.exp(-np.arange(m) / SR * 13)
        duck[i:i + m] = np.minimum(duck[i:i + m], d[: len(duck[i:i + m])])
    for tr in (bass, pad, arp):
        tr *= duck[:, None]

    arp = delay(arp, beat * 0.75, 0.5, 0.45)
    lead = delay(lead, beat * 0.75, 0.45, 0.3)
    wet = reverb(pad * 0.9 + lead * 0.8 + arp * 0.5 + perc * 0.35 + drums * 0.08, 2.4, 5200)
    b_, a_ = signal.butter(2, 38 / (SR / 2), "high")
    mix = drums * 0.95 + perc * 0.8 + bass + arp + pad + lead + wet * 0.32
    mix = signal.lfilter(b_, a_, mix, axis=0)
    mix = loop_fold(mix, n)
    mix = np.tanh(mix * 1.5 / np.abs(mix).max() * 1.6) / 1.0       # gentle bus saturation
    write("MUS_BogazNeon.wav", mix, 0.92)


# ------------------------------------------------------------------ effects

def noise_loop(seconds, lo, hi):
    n = int(seconds * SR)
    x = rng.standard_normal(n + SR)
    if lo:
        b, a = signal.butter(2, [lo / (SR / 2), hi / (SR / 2)], "band")
    else:
        b, a = signal.butter(2, hi / (SR / 2))
    x = signal.lfilter(b, a, x)[SR // 2:]
    f = np.linspace(0, 1, SR // 2)
    out = x[:n].copy()
    out[: SR // 2] = out[: SR // 2] * f + x[n:n + SR // 2] * (1 - f)   # crossfade the seam
    return out / (np.abs(out).max() + 1e-9)


def engine(name, base, harmonics, rough, seconds=2.0):
    """Engine drone that loops exactly: all partials are multiples of 1/seconds."""
    n = int(seconds * SR)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for k, amp in harmonics:
        f = round(base * k * seconds) / seconds
        x += amp * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28))
    pulse = 0.5 + 0.5 * np.sin(2 * np.pi * round(base * 2 * seconds) / seconds * t)
    x *= 0.65 + 0.35 * pulse ** 2
    x += noise_loop(seconds, 300, 2600) * rough * (0.4 + 0.6 * pulse ** 3)
    x += noise_loop(seconds, 0, 140) * rough * 0.8
    write(name, np.tanh(x * 1.2), 0.8)


def horn(name, freqs, seconds):
    n = int(seconds * SR)
    t = np.arange(n) / SR
    x = sum(saw(f, n, 3200, square=0.6) for f in freqs)
    b, a = signal.butter(2, [350 / (SR / 2), 3000 / (SR / 2)], "band")
    x = signal.lfilter(b, a, x)
    e = np.minimum(1, t / 0.015) * np.minimum(1, (seconds - t) / 0.06)
    write(name, x * e, 0.85)


def gull(t_len=0.9, f0=1500):
    n = int(t_len * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for c in range(3):                                   # three short cries falling in pitch
        s, d = c * 0.28, 0.24
        m = (t >= s) & (t < s + d)
        u = (t[m] - s) / d
        f = f0 * (1.0 + 0.35 * np.sin(np.pi * u) - 0.25 * u) * (1 - 0.06 * c)
        ph = 2 * np.pi * np.cumsum(f) / SR
        out[m] = (np.sin(ph) + 0.5 * np.sin(2 * ph) + 0.25 * np.sin(3 * ph)) * np.sin(np.pi * u) ** 0.7
    return out


def sea(seconds=16.0):
    n = int(seconds * SR)
    t = np.arange(n) / SR
    out = np.zeros((n, 2))
    wash = noise_loop(seconds, 250, 3800)
    low = noise_loop(seconds, 0, 220)
    swell = 0.45 + 0.3 * np.sin(2 * np.pi * t / 4.0) + 0.25 * np.sin(2 * np.pi * t / (seconds / 3) + 1.0)   # periods divide the loop length
    lap = noise_loop(seconds, 1200, 6000) * np.clip(np.sin(2 * np.pi * t / 2.0 + 0.7), 0, 1) ** 4
    out[:, 0] = wash * swell * 0.5 + low * 0.5 + lap * 0.22
    out[:, 1] = np.roll(wash, SR // 3) * swell * 0.5 + low * 0.5 + np.roll(lap, SR // 5) * 0.22
    far = np.zeros((n, 2))
    for at, f0, pan, g in ((1.6, 1500, -0.5, 0.20), (6.3, 1750, 0.6, 0.14), (10.9, 1400, 0.1, 0.17)):
        put(far, at, gull(0.9, f0), g, pan)
    hn = int(2.2 * SR)
    th = np.arange(hn) / SR
    ferry = (saw(146.0, hn, 900, square=0.4) + saw(110.0, hn, 700)) * np.minimum(1, th / 0.12) * np.minimum(1, (2.2 - th) / 0.5)
    put(far, 12.4, ferry, 0.16, -0.3)
    wet = reverb(np.concatenate([far, np.zeros((2 * SR, 2))]), 2.2, 3500)
    far = far + loop_fold(wet, n) * 0.6
    write("AMB_Sea.wav", out + far, 0.7)


def city(seconds=12.0):
    n = int(seconds * SR)
    t = np.arange(n) / SR
    out = np.zeros((n, 2))
    for c in (0, 1):
        rumble = noise_loop(seconds, 0, 160)
        mid = noise_loop(seconds, 200, 1400) * (0.6 + 0.4 * np.sin(2 * np.pi * t / 6.0 + c))
        out[:, c] = rumble * 0.8 + mid * 0.22
    far = np.zeros((n, 2))
    for at, fr, pan in ((2.1, (415.0, 494.0), 0.5), (7.6, (466.0, 554.0), -0.6), (7.95, (466.0, 554.0), -0.6)):
        m = int(0.28 * SR)
        x = sum(saw(f, m, 2000, square=0.6) for f in fr) * np.minimum(1, np.arange(m) / SR / 0.01) * np.minimum(1, (0.28 - np.arange(m) / SR) / 0.05)
        put(far, at, x, 0.05, pan)
    wet = reverb(np.concatenate([far, np.zeros((2 * SR, 2))]), 1.8, 2200)
    write("AMB_City.wav", out + far * 0.4 + loop_fold(wet, n) * 0.9, 0.6)


def impact():
    n = int(0.5 * SR)
    t = np.arange(n) / SR
    b, a = signal.butter(2, [180 / (SR / 2), 3200 / (SR / 2)], "band")
    x = signal.lfilter(b, a, rng.standard_normal(n)) * np.exp(-t * 22) * 1.5
    x += np.sin(2 * np.pi * np.cumsum(60 + 90 * np.exp(-t * 30)) / SR) * np.exp(-t * 14)
    x += np.sin(2 * np.pi * 620 * t) * np.exp(-t * 35) * 0.25 + np.sin(2 * np.pi * 1130 * t) * np.exp(-t * 45) * 0.15   # hollow metal ring
    write("SFX_Impact.wav", x, 0.9)


def main():
    music()
    engine("SFX_EngineCar.wav", 27.0, [(1, .5), (2, 1.0), (3, .35), (4, .7), (6, .4), (8, .25), (10, .12), (12, .1)], 0.22)
    engine("SFX_EngineMoto.wav", 21.0, [(1, .9), (2, 1.0), (3, .8), (4, .55), (5, .5), (6, .35), (7, .3), (8, .25), (10, .2), (12, .14), (14, .1)], 0.4)
    horn("SFX_HornCar.wav", (420.0, 507.0), 0.75)
    horn("SFX_HornMoto.wav", (640.0, 760.0), 0.6)
    sea()
    city()
    impact()


if __name__ == "__main__":
    main()
