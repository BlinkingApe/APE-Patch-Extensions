#!/usr/bin/env python3
"""Makes Real High Tones: the 3-9.8 kHz of a real ship, put on the rhythm of the
game's own propeller recordings. ape.act adds them to those recordings in memory.

    python tools/make_high_tones.py <OAE's data/Sound> <GWX-KC's data/Sound> <folder with 240.wav and 26.wav>

Writes data/sounds/high-tones-4.raw (merchants) and -5.raw (warships) for OAE and
high-tones-kc-4.raw and -5.raw for GWX-KC: 22,050 Hz, 16 bit, mono, each as long as
the game's Propeller_N_hyd.wav. In KC's every fourth beat is heavier, the one its
beat chart counts. Needs numpy, scipy and ffmpeg. The recordings aren't in the repo, so this is run by hand.

The ships: Ocean Networks Canada, 2016, by way of VTUAD (Yuan, Wang, Li),
https://zenodo.org/records/23773305, CC BY 4.0. See data/sounds/LICENSE.txt.
"""
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import butter, resample_poly, sosfiltfilt

RATE = 22050
SEAM = 4410         # samples over which the end runs into the start
STRENGTH = -12      # dB against the game's recording: chosen by the user's ear
SHIPS = {4: ("240.wav", 200), 5: ("26.wav", 100)}   # and from which second
# KC's propellers are quieter than the hull around them, so there the strength goes by both together.
KC_STRENGTH = {4: ("Cargo_hyd", -25 - 10 * np.log10(10 ** -1.3 + 10 ** -1.43)), 5: ("Corvette_hyd", -25 - 10 * np.log10(10 ** -1.3 + 10 ** -1.38))}
KC_BEATS = 12       # in each recording
KC_HEAVY, KC_LIGHT = 4, -2   # dB, every fourth beat and the others
KC_TOP = 10 ** (-7 / 20) * 32768   # the tones' own peaks are bent softly below this
OUT = Path(__file__).resolve().parent.parent / "data" / "sounds"


def band(y, low, high):
    return sosfiltfilt(butter(4, [low, high], "band", fs=RATE, output="sos"), y)


def loudness(y):
    """The power as it rises and falls, slower than 12 Hz."""
    power = y ** 2
    f = np.fft.rfft(power)
    f[np.fft.rfftfreq(len(y), 1 / RATE) >= 12] = 0
    return np.maximum(np.fft.irfft(f, len(y)), power.mean() * .02)


def ship(path, start):
    at = int(subprocess.check_output(["ffprobe", "-v", "error", "-show_entries", "stream=sample_rate", "-of", "csv=p=0", str(path)]))
    raw = subprocess.check_output(["ffmpeg", "-v", "error", "-ss", str(start), "-t", "9", "-i", str(path), "-af", "pan=mono|c0=c0", "-f", "f32le", "-"])
    return resample_poly(np.frombuffer(raw, np.float32).astype(float), RATE, at)


def rms(y):
    return np.sqrt((y ** 2).mean())


def on_beat(game, recording, low, high):
    """The ship's high tones on the game's beat; also that beat."""
    n = len(game)
    beat = loudness(band(np.tile(game, 3), low, high)[n:2 * n])
    h = band(recording[:n + SEAM], 3000, 9800)
    h /= np.sqrt(loudness(h))  # its own beat out
    w = np.linspace(0, 1, SEAM)
    h[:SEAM] = h[:SEAM] * np.sqrt(w) + h[n:n + SEAM] * np.sqrt(1 - w)
    return h[:n] * np.sqrt(beat) * (beat / beat.mean()) ** .5, beat


def tones(game, recording):
    h, _ = on_beat(game, recording, 1000, 6000)
    return h * np.sqrt((game ** 2).mean() / (h ** 2).mean()) * 10 ** (STRENGTH / 20)


def kc_tones(game, recording, hull, strength):
    """All beats made equally strong, then every fourth one heavier."""
    h, beat = on_beat(game, recording, 300, 3000)
    h *= 10 ** (strength / 20) * np.hypot(rms(game), hull) / rms(h)
    wanted, n = rms(h), len(h)
    step, k = n / KC_BEATS, np.arange(n)
    centre = (-np.angle(np.fft.rfft(beat)[KC_BEATS]) / (2 * np.pi) * step) % step
    which = np.round((k - centre) / step).astype(int) % KC_BEATS
    each = np.array([rms(h[which == i]) for i in range(KC_BEATS)])
    gain = (np.where(np.arange(KC_BEATS) % 4 == 0, 10 ** (KC_HEAVY / 20), 10 ** (KC_LIGHT / 20)) * each.mean() / each)[which]
    s = int(.02 * RATE)
    h = h * np.convolve(np.r_[gain[-s:], gain, gain[:s]], np.ones(2 * s + 1) / (2 * s + 1), "valid")
    h = KC_TOP * np.tanh(h / KC_TOP)
    return h * wanted / rms(h)


def wav(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, RATE)
        return np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float)


def level(path):
    """How strong a recording of any rate is, its channels mixed."""
    with wave.open(str(path)) as w:
        y = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float).reshape(-1, w.getnchannels()).mean(1)
        return rms(y if w.getframerate() == RATE else resample_poly(y, RATE, w.getframerate()))


def write(name, game, made):
    made = np.rint(made).astype("<i2")
    both = game + made
    over = int((np.abs(both) > 32767).sum())
    print(f"{name}: {len(made)} samples, loudest {np.abs(made).max()}, with the game's {np.abs(both).max():.0f}, over full scale {over}")
    made.tofile(OUT / f"{name}.raw")


if __name__ == "__main__":
    oae, kc, ships = map(Path, sys.argv[1:4])
    for blades, (name, start) in SHIPS.items():
        recording = ship(ships / name, start)
        game = wav(oae / f"Propeller_{blades}_hyd.wav")
        write(f"high-tones-{blades}", game, tones(game, recording))
        game, (hull, strength) = wav(kc / f"Propeller_{blades}_hyd.wav"), KC_STRENGTH[blades]
        write(f"high-tones-kc-{blades}", game, kc_tones(game, recording, level(kc / f"{hull}.wav"), strength))
