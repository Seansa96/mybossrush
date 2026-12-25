"""Generate stylized, rhythm-focused combat WAV sound effects for MyBossRush.

Run standalone with Python 3 or imported from SetupEncounter.py to produce
48 kHz 16-bit stereo WAV files ready for Unreal Engine import.
"""
import math
import os
import random
import struct
import wave

SAMPLE_RATE = 48000


def _soft_clip(x: float, drive: float = 1.0) -> float:
    return math.tanh(x * drive)


def _svf_bandpass(samples, freq_fn, q: float = 2.0):
    """Simple stereo-friendly state-variable bandpass filter."""
    out = [0.0] * len(samples)
    low = 0.0
    band = 0.0
    inv_q = 1.0 / max(0.5, q)
    for i, x in enumerate(samples):
        t = i / SAMPLE_RATE
        fc = max(30.0, min(SAMPLE_RATE * 0.42, freq_fn(t)))
        f = 2.0 * math.sin(math.pi * fc / SAMPLE_RATE)
        low += f * band
        high = x - low - inv_q * band
        band += f * high
        out[i] = band
    return out


def _svf_lowpass(samples, freq_fn, q: float = 0.9):
    out = [0.0] * len(samples)
    low = 0.0
    band = 0.0
    inv_q = 1.0 / max(0.5, q)
    for i, x in enumerate(samples):
        t = i / SAMPLE_RATE
        fc = max(30.0, min(SAMPLE_RATE * 0.42, freq_fn(t)))
        f = 2.0 * math.sin(math.pi * fc / SAMPLE_RATE)
        low += f * band
        high = x - low - inv_q * band
        band += f * high
        out[i] = low
    return out


def _normalize_and_write(path: str, left, right, peak_db: float = -1.2):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    peak = max(
        max((abs(v) for v in left), default=1e-6),
        max((abs(v) for v in right), default=1e-6),
        1e-6,
    )
    target = 10.0 ** (peak_db / 20.0)
    scale = target / peak

    # Apply tiny 2ms fade-in/fade-out guard to prevent clicks
    fade_n = min(96, len(left) // 4)
    frames = bytearray()
    for i in range(len(left)):
        env = 1.0
        if i < fade_n:
            env = i / float(max(1, fade_n))
        elif i >= len(left) - fade_n:
            env = (len(left) - 1 - i) / float(max(1, fade_n))
        l_val = max(-1.0, min(1.0, left[i] * scale * env))
        r_val = max(-1.0, min(1.0, right[i] * scale * env))
        frames += struct.pack("<hh", int(l_val * 32767.0), int(r_val * 32767.0))

    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(bytes(frames))


def _make_noise(n: int, seed: int):
    rng = random.Random(seed)
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def synth_auto_attack_swing(path: str):
    """Crisp, taut stylized swing cue (~0.20s) leading cleanly into contact."""
    dur = 0.20
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 101)
    noise_r = _make_noise(n, 102)

    def sweep_freq(t):
        u = t / dur
        if u < 0.35:
            return 360.0 + (1520.0 - 360.0) * (u / 0.35)
        return 1520.0 * (0.36 ** ((u - 0.35) / 0.65))

    air_l = _svf_bandpass(noise_l, sweep_freq, q=2.1)
    air_r = _svf_bandpass(noise_r, sweep_freq, q=2.1)

    left = [0.0] * n
    right = [0.0] * n
    phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        # Fast attack peaking at ~38ms, clean tail
        env = (1.0 - math.exp(-t / 0.012)) * math.exp(-max(0.0, t - 0.025) / 0.058)
        whip_f = 230.0 * math.exp(-t / 0.09) + 85.0
        phase += 2.0 * math.pi * whip_f / SAMPLE_RATE
        whip = math.sin(phase) * 0.24 * math.exp(-t / 0.065)

        pan = -0.22 + 0.44 * u
        gl = math.cos((pan + 1.0) * math.pi * 0.25)
        gr = math.sin((pan + 1.0) * math.pi * 0.25)
        left[i] = _soft_clip((air_l[i] * 1.6 * env + whip) * gl, 1.15)
        right[i] = _soft_clip((air_r[i] * 1.6 * env + whip) * gr, 1.15)

    _normalize_and_write(path, left, right, peak_db=-2.0)


def synth_auto_attack_hit(path: str):
    """Visceral, rhythmic melee hit (~0.24s) with crisp snap + warm D/A pulse."""
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 201)
    noise_r = _make_noise(n, 202)
    snap_l = _svf_bandpass(noise_l, lambda t: 2800.0 + 1800.0 * math.exp(-t / 0.010), q=1.5)
    snap_r = _svf_bandpass(noise_r, lambda t: 2950.0 + 1700.0 * math.exp(-t / 0.010), q=1.5)

    left = [0.0] * n
    right = [0.0] * n
    body_phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # Punchy low-mid body drop (185 Hz -> 66 Hz)
        body_f = 66.0 + 119.0 * math.exp(-t / 0.024)
        body_phase += 2.0 * math.pi * body_f / SAMPLE_RATE
        body = math.sin(body_phase) * math.exp(-t / 0.055)

        # Crisp transient click/snap
        snap_env = math.exp(-t / 0.013)
        click = math.sin(2.0 * math.pi * 1650.0 * t) * math.exp(-t / 0.005) * 0.45

        # Stylized musical steel-pulse (D4 + A4 + crisp upper shimmer)
        tone_env = (1.0 - math.exp(-t / 0.003)) * math.exp(-t / 0.072)
        tone_l = (
            0.34 * math.sin(2.0 * math.pi * 293.66 * t)
            + 0.24 * math.sin(2.0 * math.pi * 440.0 * t)
            + 0.11 * math.sin(2.0 * math.pi * 1174.66 * t) * math.exp(-t / 0.045)
        ) * tone_env
        tone_r = (
            0.34 * math.sin(2.0 * math.pi * 294.4 * t)
            + 0.24 * math.sin(2.0 * math.pi * 439.1 * t)
            + 0.11 * math.sin(2.0 * math.pi * 1176.2 * t) * math.exp(-t / 0.045)
        ) * tone_env

        left[i] = _soft_clip(body * 0.92 + snap_l[i] * snap_env * 1.45 + click + tone_l, 1.75)
        right[i] = _soft_clip(body * 0.92 + snap_r[i] * snap_env * 1.45 + click + tone_r, 1.75)

    _normalize_and_write(path, left, right, peak_db=-1.0)


def synth_strike_swing(path: str):
    """Energized heavier swing cue (~0.27s) immediately communicating Strike activation."""
    dur = 0.27
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 301)
    noise_r = _make_noise(n, 302)

    def sweep_freq(t):
        u = t / dur
        return 260.0 + 1300.0 * math.sin(math.pi * min(1.0, u * 1.15))

    whoosh_l = _svf_bandpass(noise_l, sweep_freq, q=2.4)
    whoosh_r = _svf_bandpass(noise_r, sweep_freq, q=2.4)

    left = [0.0] * n
    right = [0.0] * n
    p_low = 0.0
    p_shimmer = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        env = (1.0 - math.exp(-t / 0.014)) * math.exp(-max(0.0, t - 0.045) / 0.085)

        low_f = 175.0 * math.exp(-t / 0.12) + 72.0
        p_low += 2.0 * math.pi * low_f / SAMPLE_RATE
        low_body = math.sin(p_low) * 0.34 * env

        shim_f = 440.0 + 147.33 * u  # A4 -> D5 energetic lift
        p_shimmer += 2.0 * math.pi * shim_f / SAMPLE_RATE
        shimmer = (math.sin(p_shimmer) * 0.22 + math.sin(p_shimmer * 2.0) * 0.09) * math.sin(math.pi * u) * math.exp(-t / 0.14)

        left[i] = _soft_clip(whoosh_l[i] * 1.5 * env + low_body + shimmer, 1.35)
        right[i] = _soft_clip(whoosh_r[i] * 1.5 * env + low_body + shimmer * 0.96, 1.35)

    _normalize_and_write(path, left, right, peak_db=-1.5)


def synth_strike_hit(path: str):
    """Heavy, resonant signature cooldown impact (~0.44s) that punctuates the Adventurer rhythm."""
    dur = 0.44
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 401)
    noise_r = _make_noise(n, 402)
    crack_l = _svf_bandpass(noise_l, lambda t: 2200.0 + 2600.0 * math.exp(-t / 0.020), q=1.3)
    crack_r = _svf_bandpass(noise_r, lambda t: 2350.0 + 2450.0 * math.exp(-t / 0.020), q=1.3)

    left = [0.0] * n
    right = [0.0] * n
    sub_phase = 0.0
    echo_delay = int(0.015 * SAMPLE_RATE)
    for i in range(n):
        t = i / SAMPLE_RATE

        # Deep sub-punch (148 Hz -> 42 Hz)
        sub_f = 42.0 + 106.0 * math.exp(-t / 0.042)
        sub_phase += 2.0 * math.pi * sub_f / SAMPLE_RATE
        sub = math.sin(sub_phase) * math.exp(-t / 0.115)

        # Double-hit cleave crack (0ms + 15ms micro-layer for thick tactile weight)
        crack_env1 = math.exp(-t / 0.022)
        t2 = max(0.0, t - 0.015)
        crack_env2 = (0.72 * math.exp(-t2 / 0.026)) if i >= echo_delay else 0.0
        snap_l = crack_l[i] * crack_env1 + (crack_l[i - echo_delay] * crack_env2 if i >= echo_delay else 0.0)
        snap_r = crack_r[i] * crack_env1 + (crack_r[i - echo_delay] * crack_env2 if i >= echo_delay else 0.0)

        # Luminous harmonic bloom (D4 + A4 + D5 + soft F#5 shimmer)
        bloom_env = (1.0 - math.exp(-t / 0.005)) * math.exp(-t / 0.165)
        hi_env = math.exp(-t / 0.095)
        chord_l = (
            0.34 * math.sin(2.0 * math.pi * 293.66 * t)
            + 0.28 * math.sin(2.0 * math.pi * 440.00 * t)
            + 0.24 * math.sin(2.0 * math.pi * 587.33 * t)
            + 0.12 * math.sin(2.0 * math.pi * 739.99 * t) * hi_env
            + 0.08 * math.sin(2.0 * math.pi * 1174.66 * t) * hi_env
        ) * bloom_env
        chord_r = (
            0.34 * math.sin(2.0 * math.pi * 295.00 * t)
            + 0.28 * math.sin(2.0 * math.pi * 438.60 * t)
            + 0.24 * math.sin(2.0 * math.pi * 589.10 * t)
            + 0.12 * math.sin(2.0 * math.pi * 738.20 * t) * hi_env
            + 0.08 * math.sin(2.0 * math.pi * 1177.80 * t) * hi_env
        ) * bloom_env

        left[i] = _soft_clip(sub * 1.10 + snap_l * 1.35 + chord_l, 2.0)
        right[i] = _soft_clip(sub * 1.10 + snap_r * 1.35 + chord_r, 2.0)

    _normalize_and_write(path, left, right, peak_db=-0.8)


def synth_boss_cone_windup(path: str):
    """Ominous rising boss charge telegraph (~1.20s) synced to Sevarog's cone windup."""
    dur = 1.20
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 501)
    noise_r = _make_noise(n, 502)

    def vortex_freq(t):
        u = min(1.0, t / dur)
        return 170.0 * (11.5 ** (u ** 1.35))

    vortex_l = _svf_bandpass(noise_l, vortex_freq, q=3.6)
    vortex_r = _svf_bandpass(noise_r, vortex_freq, q=3.6)

    left = [0.0] * n
    right = [0.0] * n
    p1 = p2 = p3 = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        # Steady ominous swell peaking around 1.12s, brief intake dip at 1.14..1.20s so impact hits harder
        if t < 1.12:
            crescendo = 0.14 + 0.86 * (u / (1.12 / dur)) ** 1.45
        else:
            crescendo = max(0.08, 1.0 - ((t - 1.12) / 0.08) * 0.85)
        attack = 1.0 - math.exp(-t / 0.06)

        # Accelerating subtle warning pulse in final 0.55s
        pulse = 1.0
        if t > 0.60:
            pu = (t - 0.60) / 0.60
            pulse = 0.84 + 0.16 * math.sin(2.0 * math.pi * (5.0 + 9.0 * pu) * (t - 0.60))

        base_f = 54.0 * (2.0 ** (u ** 1.3))
        p1 += 2.0 * math.pi * base_f / SAMPLE_RATE
        p2 += 2.0 * math.pi * (base_f * 1.498) / SAMPLE_RATE  # dark fifth
        p3 += 2.0 * math.pi * (base_f * 1.414) / SAMPLE_RATE  # ominous tritone tension

        # Warm dark saw-ish wave via odd+even harmonics
        drone_l = (
            0.55 * math.sin(p1)
            + 0.25 * math.sin(p1 * 2.0)
            + 0.22 * math.sin(p2)
            + 0.18 * math.sin(p3 + 0.3) * u
        )
        drone_r = (
            0.55 * math.sin(p1 + 0.15)
            + 0.25 * math.sin(p1 * 2.0 - 0.1)
            + 0.22 * math.sin(p2 - 0.25)
            + 0.18 * math.sin(p3 - 0.2) * u
        )

        env = attack * crescendo * pulse
        left[i] = _soft_clip((drone_l * 0.62 + vortex_l[i] * 1.65) * env, 1.55)
        right[i] = _soft_clip((drone_r * 0.62 + vortex_r[i] * 1.65) * env, 1.55)

    _normalize_and_write(path, left, right, peak_db=-1.5)


def synth_boss_cone_impact(path: str):
    """Massive seismic cleave slam (~0.68s) with sub drop + dark hammer shockwave."""
    dur = 0.68
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 601)
    noise_r = _make_noise(n, 602)

    rumble_l = _svf_lowpass(noise_l, lambda t: 110.0 + 1800.0 * math.exp(-t / 0.085), q=1.2)
    rumble_r = _svf_lowpass(noise_r, lambda t: 110.0 + 1800.0 * math.exp(-t / 0.085), q=1.2)
    crack_l = _svf_bandpass(noise_l, lambda t: 1900.0 * math.exp(-t / 0.03) + 450.0, q=1.2)
    crack_r = _svf_bandpass(noise_r, lambda t: 2050.0 * math.exp(-t / 0.03) + 450.0, q=1.2)

    left = [0.0] * n
    right = [0.0] * n
    sub_phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # Seismic bass drop (124 Hz -> 28 Hz)
        sub_f = 28.0 + 96.0 * math.exp(-t / 0.068)
        sub_phase += 2.0 * math.pi * sub_f / SAMPLE_RATE
        sub = math.sin(sub_phase) * math.exp(-t / 0.24)

        # Dark iron spectral ring
        ring_env = math.exp(-t / 0.21)
        ring_l = (
            0.22 * math.sin(2.0 * math.pi * 110.0 * t)
            + 0.16 * math.sin(2.0 * math.pi * 155.56 * t)
            + 0.11 * math.sin(2.0 * math.pi * 233.08 * t) * math.exp(-t / 0.13)
        ) * ring_env
        ring_r = (
            0.22 * math.sin(2.0 * math.pi * 111.3 * t)
            + 0.16 * math.sin(2.0 * math.pi * 154.10 * t)
            + 0.11 * math.sin(2.0 * math.pi * 234.90 * t) * math.exp(-t / 0.13)
        ) * ring_env

        rumble_env = math.exp(-t / 0.23)
        crack_env = math.exp(-t / 0.032)

        left[i] = _soft_clip(sub * 1.25 + rumble_l[i] * rumble_env * 1.45 + crack_l[i] * crack_env * 1.55 + ring_l, 2.3)
        right[i] = _soft_clip(sub * 1.25 + rumble_r[i] * rumble_env * 1.45 + crack_r[i] * crack_env * 1.55 + ring_r, 2.3)

    _normalize_and_write(path, left, right, peak_db=-0.6)


def synth_boss_player_hit(path: str):
    """Distinct punishing damage-taken crunch (~0.28s) when boss cleave connects with player."""
    dur = 0.28
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 701)
    noise_r = _make_noise(n, 702)
    crunch_l = _svf_bandpass(noise_l, lambda t: 1350.0 * math.exp(-t / 0.03) + 320.0, q=1.5)
    crunch_r = _svf_bandpass(noise_r, lambda t: 1450.0 * math.exp(-t / 0.03) + 320.0, q=1.5)

    left = [0.0] * n
    right = [0.0] * n
    p_thud = 0.0
    p_sting = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        thud_f = 50.0 + 115.0 * math.exp(-t / 0.025)
        p_thud += 2.0 * math.pi * thud_f / SAMPLE_RATE
        thud = math.sin(p_thud) * math.exp(-t / 0.078)

        sting_f = 210.0 + 165.0 * math.exp(-t / 0.055)
        p_sting += 2.0 * math.pi * sting_f / SAMPLE_RATE
        sting = (math.sin(p_sting) * 0.30 + math.sin(p_sting * 1.414) * 0.16) * math.exp(-t / 0.085)

        crunch_env = math.exp(-t / 0.026)
        left[i] = _soft_clip(thud * 1.05 + crunch_l[i] * crunch_env * 1.4 + sting, 2.1)
        right[i] = _soft_clip(thud * 1.05 + crunch_r[i] * crunch_env * 1.4 + sting * 0.94, 2.1)

    _normalize_and_write(path, left, right, peak_db=-1.0)


def synth_flourish_hit(path: str):
    """Bright, triumphant dual-hit finisher (~0.48s) for Adventurer's Flourish proc."""
    dur = 0.48
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 801)
    noise_r = _make_noise(n, 802)
    snap_l = _svf_bandpass(noise_l, lambda t: 3200.0 + 2400.0 * math.exp(-t / 0.018), q=1.4)
    snap_r = _svf_bandpass(noise_r, lambda t: 3350.0 + 2200.0 * math.exp(-t / 0.018), q=1.4)

    left = [0.0] * n
    right = [0.0] * n
    sub_p = 0.0
    d2 = int(0.055 * SAMPLE_RATE)
    for i in range(n):
        t = i / SAMPLE_RATE
        sub_f = 48.0 + 125.0 * math.exp(-t / 0.036)
        sub_p += 2.0 * math.pi * sub_f / SAMPLE_RATE
        sub = math.sin(sub_p) * math.exp(-t / 0.12)
        t2 = max(0.0, t - 0.055)
        hit2_env = math.exp(-t2 / 0.030) if i >= d2 else 0.0
        bloom = (1.0 - math.exp(-t / 0.005)) * math.exp(-t / 0.22)
        chord_l = (
            0.30 * math.sin(2.0 * math.pi * 440.0 * t)
            + 0.28 * math.sin(2.0 * math.pi * 587.33 * t)
            + 0.24 * math.sin(2.0 * math.pi * 880.0 * t)
            + 0.14 * math.sin(2.0 * math.pi * 1174.66 * t) * math.exp(-t / 0.14)
        ) * bloom
        chord_r = (
            0.30 * math.sin(2.0 * math.pi * 441.5 * t)
            + 0.28 * math.sin(2.0 * math.pi * 585.8 * t)
            + 0.24 * math.sin(2.0 * math.pi * 882.2 * t)
            + 0.14 * math.sin(2.0 * math.pi * 1171.5 * t) * math.exp(-t / 0.14)
        ) * bloom
        left[i] = _soft_clip(sub * 1.1 + snap_l[i] * (math.exp(-t / 0.020) + 0.8 * hit2_env) * 1.3 + chord_l, 1.9)
        right[i] = _soft_clip(sub * 1.1 + snap_r[i] * (math.exp(-t / 0.020) + 0.8 * hit2_env) * 1.3 + chord_r, 1.9)

    _normalize_and_write(path, left, right, peak_db=-0.8)


def synth_ability_buff(path: str):
    """Crisp energizing power-up chime/whoosh (~0.36s) for Dash, Defense, Poise, Rage."""
    dur = 0.36
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 901)
    noise_r = _make_noise(n, 902)
    air_l = _svf_bandpass(noise_l, lambda t: 380.0 + 1800.0 * (t / dur), q=2.8)
    air_r = _svf_bandpass(noise_r, lambda t: 410.0 + 1850.0 * (t / dur), q=2.8)

    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        env = (1.0 - math.exp(-t / 0.018)) * math.exp(-max(0.0, t - 0.06) / 0.14)
        f = 293.66 * (2.0 ** (u * 0.75))
        p += 2.0 * math.pi * f / SAMPLE_RATE
        tone = (0.45 * math.sin(p) + 0.25 * math.sin(p * 1.5) + 0.15 * math.sin(p * 2.0)) * env
        left[i] = _soft_clip(tone + air_l[i] * 0.85 * env, 1.4)
        right[i] = _soft_clip(tone * 0.98 + air_r[i] * 0.85 * env, 1.4)

    _normalize_and_write(path, left, right, peak_db=-1.5)


def synth_ability_interrupt(path: str):
    """Sharp crystalline shatter/cancel snap (~0.30s) for Adventurer's Interrupt."""
    dur = 0.30
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1001)
    noise_r = _make_noise(n, 1002)
    snap_l = _svf_bandpass(noise_l, lambda t: 3800.0 * math.exp(-t / 0.04) + 1200.0, q=2.0)
    snap_r = _svf_bandpass(noise_r, lambda t: 3950.0 * math.exp(-t / 0.04) + 1250.0, q=2.0)

    left = [0.0] * n
    right = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t / 0.085)
        bell_l = (0.35 * math.sin(2.0 * math.pi * 1320.0 * t) + 0.28 * math.sin(2.0 * math.pi * 987.77 * t) + 0.20 * math.sin(2.0 * math.pi * 1975.5 * t)) * env
        bell_r = (0.35 * math.sin(2.0 * math.pi * 1324.0 * t) + 0.28 * math.sin(2.0 * math.pi * 984.0 * t) + 0.20 * math.sin(2.0 * math.pi * 1981.0 * t)) * env
        left[i] = _soft_clip(bell_l + snap_l[i] * math.exp(-t / 0.024) * 1.4, 1.8)
        right[i] = _soft_clip(bell_r + snap_r[i] * math.exp(-t / 0.024) * 1.4, 1.8)

    _normalize_and_write(path, left, right, peak_db=-1.0)


def synth_boss_soul_bolt_cast(path: str):
    """Eerie high-tension spectral cast hum (~2.0s) signaling an interruptible boss spell."""
    dur = 2.0
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1101)
    noise_r = _make_noise(n, 1102)
    shimmer_l = _svf_bandpass(noise_l, lambda t: 600.0 + 2200.0 * ((t / dur) ** 1.2), q=4.0)
    shimmer_r = _svf_bandpass(noise_r, lambda t: 640.0 + 2250.0 * ((t / dur) ** 1.2), q=4.0)

    left = [0.0] * n
    right = [0.0] * n
    p1 = p2 = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        env = (1.0 - math.exp(-t / 0.08)) * (0.25 + 0.75 * (u ** 1.2))
        pulse = 0.80 + 0.20 * math.sin(2.0 * math.pi * (4.0 + 8.0 * u) * t)
        f1 = 220.0 * (1.75 ** u)
        p1 += 2.0 * math.pi * f1 / SAMPLE_RATE
        p2 += 2.0 * math.pi * (f1 * 1.414) / SAMPLE_RATE
        hum_l = (0.42 * math.sin(p1) + 0.28 * math.sin(p2) + 0.16 * math.sin(p1 * 2.0)) * env * pulse
        hum_r = (0.42 * math.sin(p1 + 0.2) + 0.28 * math.sin(p2 - 0.2) + 0.16 * math.sin(p1 * 2.0 + 0.1)) * env * pulse
        left[i] = _soft_clip(hum_l + shimmer_l[i] * 1.1 * env, 1.5)
        right[i] = _soft_clip(hum_r + shimmer_r[i] * 1.1 * env, 1.5)

    _normalize_and_write(path, left, right, peak_db=-1.6)


def synth_boss_teleport(path: str):
    """Dark spectral blink whoosh (~0.32s)."""
    dur = 0.32
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1201)
    noise_r = _make_noise(n, 1202)
    air_l = _svf_bandpass(noise_l, lambda t: 1800.0 * math.exp(-t / 0.11) + 220.0, q=2.8)
    air_r = _svf_bandpass(noise_r, lambda t: 1920.0 * math.exp(-t / 0.11) + 240.0, q=2.8)
    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        env = (1.0 - math.exp(-t / 0.015)) * math.exp(-t / 0.11)
        f = 420.0 * math.exp(-t / 0.08) + 65.0
        p += 2.0 * math.pi * f / SAMPLE_RATE
        tone = math.sin(p) * 0.45 * env
        left[i] = _soft_clip(tone + air_l[i] * 1.45 * env, 1.6)
        right[i] = _soft_clip(tone * 0.96 + air_r[i] * 1.45 * env, 1.6)
    _normalize_and_write(path, left, right, peak_db=-1.5)


def synth_boss_cataclysm_channel(path: str):
    """5.0s ominous rising unholy coalescing vortex for Grand Cataclysm."""
    dur = 5.0
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1301)
    noise_r = _make_noise(n, 1302)
    vortex_l = _svf_bandpass(noise_l, lambda t: 140.0 + 1700.0 * ((t / dur) ** 1.5), q=3.8)
    vortex_r = _svf_bandpass(noise_r, lambda t: 155.0 + 1740.0 * ((t / dur) ** 1.5), q=3.8)
    left = [0.0] * n
    right = [0.0] * n
    p1 = p2 = p3 = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        swell = 0.15 + 0.85 * (u ** 1.35)
        if t > 4.80:
            swell *= max(0.10, 1.0 - (t - 4.80) / 0.20 * 0.85)
        pulse = 0.82 + 0.18 * math.sin(2.0 * math.pi * (2.0 + 8.0 * u) * t)
        f = 48.0 * (2.4 ** (u ** 1.25))
        p1 += 2.0 * math.pi * f / SAMPLE_RATE
        p2 += 2.0 * math.pi * (f * 1.414) / SAMPLE_RATE
        p3 += 2.0 * math.pi * (f * 1.500) / SAMPLE_RATE
        drone_l = (0.48 * math.sin(p1) + 0.24 * math.sin(p2) + 0.20 * math.sin(p3)) * swell * pulse
        drone_r = (0.48 * math.sin(p1 + 0.2) + 0.24 * math.sin(p2 - 0.15) + 0.20 * math.sin(p3 + 0.1)) * swell * pulse
        left[i] = _soft_clip(drone_l + vortex_l[i] * 1.35 * swell, 1.7)
        right[i] = _soft_clip(drone_r + vortex_r[i] * 1.35 * swell, 1.7)
    _normalize_and_write(path, left, right, peak_db=-1.6)


def synth_boss_cataclysm_blast(path: str):
    """Huge unholy purple shockwave detonation (~0.85s)."""
    dur = 0.85
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1401)
    noise_r = _make_noise(n, 1402)
    boom_l = _svf_lowpass(noise_l, lambda t: 95.0 + 2200.0 * math.exp(-t / 0.11), q=1.3)
    boom_r = _svf_lowpass(noise_r, lambda t: 95.0 + 2200.0 * math.exp(-t / 0.11), q=1.3)
    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 26.0 + 130.0 * math.exp(-t / 0.075)
        p += 2.0 * math.pi * f / SAMPLE_RATE
        sub = math.sin(p) * math.exp(-t / 0.32)
        ring = (0.24 * math.sin(2.0 * math.pi * 92.5 * t) + 0.16 * math.sin(2.0 * math.pi * 130.8 * t)) * math.exp(-t / 0.28)
        left[i] = _soft_clip(sub * 1.3 + boom_l[i] * math.exp(-t / 0.29) * 1.6 + ring, 2.4)
        right[i] = _soft_clip(sub * 1.3 + boom_r[i] * math.exp(-t / 0.29) * 1.6 + ring * 0.96, 2.4)
    _normalize_and_write(path, left, right, peak_db=-0.5)


def synth_boss_shackles_pulse(path: str):
    """Dark void wave chime + pulse (~0.55s) for Shackles of Night 10s AoE."""
    dur = 0.55
    n = int(dur * SAMPLE_RATE)
    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        f = 52.0 + 90.0 * math.exp(-t / 0.06)
        p += 2.0 * math.pi * f / SAMPLE_RATE
        wave = math.sin(p) * math.exp(-t / 0.19)
        chime_env = math.exp(-t / 0.24)
        chime_l = (0.28 * math.sin(2.0 * math.pi * 220.0 * t) + 0.22 * math.sin(2.0 * math.pi * 311.13 * t) + 0.14 * math.sin(2.0 * math.pi * 622.25 * t)) * chime_env
        chime_r = (0.28 * math.sin(2.0 * math.pi * 221.4 * t) + 0.22 * math.sin(2.0 * math.pi * 309.50 * t) + 0.14 * math.sin(2.0 * math.pi * 624.80 * t)) * chime_env
        left[i] = _soft_clip(wave * 1.05 + chime_l, 1.8)
        right[i] = _soft_clip(wave * 1.05 + chime_r, 1.8)
    _normalize_and_write(path, left, right, peak_db=-1.0)


def synth_boss_shackles_charge(path: str):
    """10.0s growing dark spectral void hum building tension into each Shackles pulse."""
    dur = 10.0
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1601)
    noise_r = _make_noise(n, 1602)
    haze_l = _svf_bandpass(noise_l, lambda t: 180.0 + 1350.0 * ((t / dur) ** 1.6), q=4.2)
    haze_r = _svf_bandpass(noise_r, lambda t: 195.0 + 1380.0 * ((t / dur) ** 1.6), q=4.2)
    left = [0.0] * n
    right = [0.0] * n
    p_sub = p_fifth = p_tritone = p_shimmer = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = t / dur
        # Smooth attack, slow eerie crescendo over 10s, brief intake dip in final 0.14s so the pulse detonation hits harder
        attack = 1.0 - math.exp(-t / 0.35)
        swell = 0.10 + 0.90 * (u ** 1.55)
        if t > 9.86:
            swell *= max(0.12, 1.0 - ((t - 9.86) / 0.14) * 0.88)

        # Accelerating ominous heartbeat throb that deepens in the final 4 seconds
        throb_rate = 1.1 + 5.4 * (u ** 2.2)
        throb_depth = 0.06 + 0.22 * (u ** 1.8)
        throb = (1.0 - throb_depth) + throb_depth * (0.5 + 0.5 * math.sin(2.0 * math.pi * throb_rate * t))

        # Rising dark spectral hum (55 Hz A1 -> ~102 Hz) with eerie minor-second / tritone shadow harmonics
        base_f = 55.0 * (1.85 ** (u ** 1.45))
        p_sub += 2.0 * math.pi * base_f / SAMPLE_RATE
        p_fifth += 2.0 * math.pi * (base_f * 1.498) / SAMPLE_RATE
        p_tritone += 2.0 * math.pi * (base_f * 1.414) / SAMPLE_RATE
        p_shimmer += 2.0 * math.pi * (base_f * 4.0 * (1.0 + 0.008 * math.sin(2.0 * math.pi * 1.3 * t))) / SAMPLE_RATE

        hum_l = (
            0.52 * math.sin(p_sub)
            + 0.22 * math.sin(p_sub * 2.0 + 0.2)
            + 0.24 * math.sin(p_fifth) * (0.35 + 0.65 * u)
            + 0.18 * math.sin(p_tritone) * (u ** 1.2)
            + 0.14 * math.sin(p_shimmer) * (u ** 1.6)
        )
        hum_r = (
            0.52 * math.sin(p_sub + 0.18)
            + 0.22 * math.sin(p_sub * 2.0 - 0.15)
            + 0.24 * math.sin(p_fifth - 0.22) * (0.35 + 0.65 * u)
            + 0.18 * math.sin(p_tritone + 0.28) * (u ** 1.2)
            + 0.14 * math.sin(p_shimmer - 0.35) * (u ** 1.6)
        )

        env = attack * swell * throb
        left[i] = _soft_clip((hum_l * 0.78 + haze_l[i] * 1.15 * (0.25 + 0.75 * u)) * env, 1.55)
        right[i] = _soft_clip((hum_r * 0.78 + haze_r[i] * 1.15 * (0.25 + 0.75 * u)) * env, 1.55)

    _normalize_and_write(path, left, right, peak_db=-1.8)


def synth_boss_laser_lock(path: str):
    """Crisp Fyrakk-style lock-in ping (~0.24s) signaling 1s before laser discharge."""
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        env = (1.0 - math.exp(-t / 0.004)) * math.exp(-t / 0.075)
        f = 880.0 + 440.0 * (t / dur)
        p += 2.0 * math.pi * f / SAMPLE_RATE
        sig = (0.50 * math.sin(p) + 0.25 * math.sin(p * 2.0) + 0.15 * math.sin(p * 3.0)) * env
        left[i] = _soft_clip(sig, 1.35)
        right[i] = _soft_clip(sig * 0.98, 1.35)
    _normalize_and_write(path, left, right, peak_db=-1.2)


def synth_boss_laser_fire(path: str):
    """Searing high-energy Blaze laser beam discharge (~0.42s)."""
    dur = 0.42
    n = int(dur * SAMPLE_RATE)
    noise_l = _make_noise(n, 1501)
    noise_r = _make_noise(n, 1502)
    sear_l = _svf_bandpass(noise_l, lambda t: 3200.0 * math.exp(-t / 0.12) + 750.0, q=1.6)
    sear_r = _svf_bandpass(noise_r, lambda t: 3350.0 * math.exp(-t / 0.12) + 780.0, q=1.6)
    left = [0.0] * n
    right = [0.0] * n
    p = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        env = (1.0 - math.exp(-t / 0.005)) * math.exp(-t / 0.145)
        f = 740.0 * math.exp(-t / 0.11) + 110.0
        p += 2.0 * math.pi * f / SAMPLE_RATE
        beam = (0.60 * math.sin(p) + 0.30 * math.sin(p * 2.0) + 0.18 * math.sin(p * 3.0)) * env
        left[i] = _soft_clip(beam + sear_l[i] * 1.45 * env, 2.0)
        right[i] = _soft_clip(beam + sear_r[i] * 1.45 * env, 2.0)
    _normalize_and_write(path, left, right, peak_db=-0.8)


def generate_all(output_dir: str):
    os.makedirs(output_dir, exist_ok=True)
    specs = [
        ("SFX_AutoAttack_Swing.wav", synth_auto_attack_swing),
        ("SFX_AutoAttack_Hit.wav", synth_auto_attack_hit),
        ("SFX_AdventurersStrike_Swing.wav", synth_strike_swing),
        ("SFX_AdventurersStrike_Hit.wav", synth_strike_hit),
        ("SFX_Boss_ConeWindup.wav", synth_boss_cone_windup),
        ("SFX_Boss_ConeImpact.wav", synth_boss_cone_impact),
        ("SFX_Boss_PlayerHit.wav", synth_boss_player_hit),
        ("SFX_Ability_Flourish_Hit.wav", synth_flourish_hit),
        ("SFX_Ability_Buff.wav", synth_ability_buff),
        ("SFX_Ability_Interrupt.wav", synth_ability_interrupt),
        ("SFX_Boss_SoulBoltCast.wav", synth_boss_soul_bolt_cast),
        ("SFX_Boss_Teleport.wav", synth_boss_teleport),
        ("SFX_Boss_CataclysmChannel.wav", synth_boss_cataclysm_channel),
        ("SFX_Boss_CataclysmBlast.wav", synth_boss_cataclysm_blast),
        ("SFX_Boss_ShacklesPulse.wav", synth_boss_shackles_pulse),
        ("SFX_Boss_ShacklesCharge.wav", synth_boss_shackles_charge),
        ("SFX_Boss_LaserLock.wav", synth_boss_laser_lock),
        ("SFX_Boss_LaserFire.wav", synth_boss_laser_fire),
    ]
    paths = []
    for filename, fn in specs:
        full_path = os.path.join(output_dir, filename)
        fn(full_path)
        paths.append(full_path)
    return paths


if __name__ == "__main__":
    project_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    out = os.path.join(project_root, "Intermediate", "GeneratedAudio")
    generated = generate_all(out)
    for p in generated:
        print(f"GENERATED_AUDIO {p} ({os.path.getsize(p)} bytes)")
