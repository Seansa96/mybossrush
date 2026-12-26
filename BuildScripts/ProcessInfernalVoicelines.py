"""Clean up, deepen, and demonically distort Infernal Demon Lord's 23 voicelines into UE5-ready 48 kHz WAVs.

Usage:
    python BuildScripts/ProcessInfernalVoicelines.py
    python BuildScripts/ProcessInfernalVoicelines.py --intensity 1.25

Requires: Python 3, numpy, scipy, and SoX (`sox` on PATH).
"""
import argparse
import math
import shutil
import subprocess
import tempfile
import wave
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from scipy import signal

TARGET_SR = 48000


@dataclass(frozen=True)
class DemonicProfile:
    name: str
    core_pitch_cents: float
    sub_pitch_cents: float
    sub_mix: float
    sub_delay_ms: float
    sub_lp_hz: float
    overdrive_gain: float
    overdrive_mix: float
    growl_hz: float
    growl_mix: float
    reverb_args: tuple[str, ...]
    reverb_mix: float
    tail_pad_s: float
    target_active_rms_db: float


PROFILES: dict[str, DemonicProfile] = {
    # Snappy, snarling grunts & interrupt snarls (tight reverb tail, zero onset lag)
    "tight": DemonicProfile(
        name="tight",
        core_pitch_cents=-240.0,
        sub_pitch_cents=-760.0,
        sub_mix=0.34,
        sub_delay_ms=9.0,
        sub_lp_hz=620.0,
        overdrive_gain=3.4,
        overdrive_mix=0.28,
        growl_hz=48.0,
        growl_mix=0.10,
        reverb_args=("42", "58", "58", "72", "6", "0"),
        reverb_mix=0.20,
        tail_pad_s=0.50,
        target_active_rms_db=-15.4,
    ),
    # Commanding demonic combat calls (Charge, Abyssal Rain, Fires of Eternal Rage, Dance of Hell)
    "medium": DemonicProfile(
        name="medium",
        core_pitch_cents=-275.0,
        sub_pitch_cents=-830.0,
        sub_mix=0.38,
        sub_delay_ms=12.0,
        sub_lp_hz=660.0,
        overdrive_gain=4.0,
        overdrive_mix=0.32,
        growl_hz=44.0,
        growl_mix=0.12,
        reverb_args=("62", "54", "76", "84", "12", "0"),
        reverb_mix=0.27,
        tail_pad_s=0.85,
        target_active_rms_db=-15.0,
    ),
    # Towering abyssal demon lord (Pull, Chaos Rain, Eruption, Death)
    "full": DemonicProfile(
        name="full",
        core_pitch_cents=-310.0,
        sub_pitch_cents=-900.0,
        sub_mix=0.42,
        sub_delay_ms=15.0,
        sub_lp_hz=700.0,
        overdrive_gain=4.5,
        overdrive_mix=0.36,
        growl_hz=40.0,
        growl_mix=0.14,
        reverb_args=("74", "50", "86", "92", "16", "0"),
        reverb_mix=0.33,
        tail_pad_s=1.35,
        target_active_rms_db=-14.8,
    ),
}

# Mapping: (raw filename in Downloads, canonical UE asset name matching InstallInfernalAudio.py, cue, profile)
VOICELINE_MANIFEST: list[tuple[str, str, str, str]] = [
    ("idl_pull_1.wav", "idl_pull_1", "Pull", "full"),
    ("idl_pull2.wav", "idl_pull_2", "Pull", "full"),
    ("idl_pull_3.wav", "idl_pull_3", "Pull", "full"),
    ("idl_charge_1.wav", "idl_charge_1", "InfernalCharge", "medium"),
    ("idl_charge_2.wav", "idl_charge_2", "InfernalCharge", "medium"),
    ("idl_charge_3.wav", "idl_charge_3", "InfernalCharge", "medium"),
    ("idl_grunt_1.wav", "idl_grunt_1", "ChargeRelease", "tight"),
    ("idl_grunt_2.wav", "idl_grunt_2", "ChargeRelease", "tight"),
    ("idl_abyssalrain_1.wav", "idl_abyssalrain_1", "AbyssalRain", "medium"),
    ("idl_abyssalrain_2.wav", "idl_abyssalrain_2", "AbyssalRain", "medium"),
    ("idl_chaosrain_1.wav", "idl_chaosrain_1", "ChaosRain", "full"),
    ("idl_chaosrain_2.wav", "idl_chaosrain_2", "ChaosRain", "full"),
    ("idl_chaosrain_3.wav", "idl_chaosrain_3", "ChaosRain", "full"),
    ("idl_dance_1.wav", "idl_dance_1", "DanceOfHell", "medium"),
    ("idl_dance_2.wav", "idl_dance_2", "DanceOfHell", "medium"),
    ("idl_dance_3.wav", "idl_dance_3", "DanceOfHell", "medium"),
    ("idl_cast_1.wav", "idl_cast_1", "FiresOfEternalRage", "medium"),
    ("idl_cast_2.wav", "idl_cast_2", "FiresOfEternalRage", "medium"),
    ("idl_cast_3.wav", "idl_cast_3", "FiresOfEternalRage", "medium"),
    ("idL-successfulinterrupt_1.wav", "idl_successfulinterrupt_1", "Interrupted", "tight"),
    ("idl_successfulinterrupt_2.wav", "idl_successfulinterrupt_2", "Interrupted", "tight"),
    ("idl_eruption.wav", "idl_eruption_1", "Eruption", "full"),
    ("idl_death.wav", "idl_death_1", "Death", "full"),
]


def read_wav_stereo_f64(path: Path) -> tuple[np.ndarray, int]:
    with wave.open(str(path), "rb") as wf:
        ch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        n = wf.getnframes()
        raw = wf.readframes(n)
    if sw != 2:
        raise ValueError(f"Expected 16-bit PCM WAV, got {sw * 8}-bit: {path}")
    data = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    if ch == 1:
        data = np.stack([data, data], axis=1)
    elif ch == 2:
        data = data.reshape(-1, 2)
    else:
        raise ValueError(f"Unsupported channel count {ch}: {path}")
    return data, sr


def write_wav_stereo_pcm16(path: Path, data: np.ndarray, sr: int) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    clipped = np.clip(data, -1.0, 1.0)
    pcm = np.round(clipped * 32767.0).astype("<i2")
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(pcm.tobytes())


def butter_sos_filter(data: np.ndarray, sr: int, cutoff, btype: str, order: int = 2) -> np.ndarray:
    sos = signal.butter(order, cutoff, btype=btype, fs=sr, output="sos")
    return signal.sosfiltfilt(sos, data, axis=0)


def peaking_eq(data: np.ndarray, sr: int, freq: float, gain_db: float, q: float = 1.1) -> np.ndarray:
    a = 10.0 ** (gain_db / 40.0)
    w0 = 2.0 * math.pi * freq / sr
    alpha = math.sin(w0) / (2.0 * q)
    b0 = 1.0 + alpha * a
    b1 = -2.0 * math.cos(w0)
    b2 = 1.0 - alpha * a
    a0 = 1.0 + alpha / a
    a1 = -2.0 * math.cos(w0)
    a2 = 1.0 - alpha / a
    b = np.array([b0 / a0, b1 / a0, b2 / a0], dtype=np.float64)
    a_coeffs = np.array([1.0, a1 / a0, a2 / a0], dtype=np.float64)
    return signal.lfilter(b, a_coeffs, data, axis=0)


def trim_silence(
    data: np.ndarray,
    sr: int,
    threshold_db: float = -36.0,
    pre_roll_ms: float = 12.0,
    post_roll_ms: float = 45.0,
    fade_in_ms: float = 8.0,
    fade_out_ms: float = 25.0,
) -> np.ndarray:
    mono_sq = np.mean(data * data, axis=1)
    win = max(1, int(0.010 * sr))
    rms = np.sqrt(np.convolve(mono_sq, np.ones(win) / win, mode="same") + 1e-18)
    peak_rms = float(np.max(rms))
    thresh = max(10.0 ** (threshold_db / 20.0), peak_rms * (10.0 ** (-34.0 / 20.0)))
    active = np.flatnonzero(rms >= thresh)
    if active.size == 0:
        return data.copy()

    pre = int(pre_roll_ms * 0.001 * sr)
    post = int(post_roll_ms * 0.001 * sr)
    start = max(0, int(active[0]) - pre)
    end = min(len(data), int(active[-1]) + post)
    trimmed = data[start:end].copy()

    fin = min(int(fade_in_ms * 0.001 * sr), len(trimmed) // 4)
    if fin > 1:
        ramp = 0.5 * (1.0 - np.cos(np.linspace(0.0, math.pi, fin)))
        trimmed[:fin] *= ramp[:, None]

    fout = min(int(fade_out_ms * 0.001 * sr), len(trimmed) // 4)
    if fout > 1:
        ramp = 0.5 * (1.0 + np.cos(np.linspace(0.0, math.pi, fout)))
        trimmed[-fout:] *= ramp[:, None]

    return trimmed


def soft_noise_gate(data: np.ndarray, sr: int, threshold_db: float = -44.0, ratio: float = 2.6) -> np.ndarray:
    mono_abs = np.max(np.abs(data), axis=1)
    win = max(1, int(0.015 * sr))
    env = np.sqrt(np.convolve(mono_abs * mono_abs, np.ones(win) / win, mode="same") + 1e-18)
    env_db = 20.0 * np.log10(env + 1e-12)
    below = np.minimum(0.0, env_db - threshold_db)
    gain_db = np.maximum(-22.0, below * (1.0 - 1.0 / ratio))
    smooth_win = max(1, int(0.032 * sr))
    gain_lin = np.convolve(10.0 ** (gain_db / 20.0), np.ones(smooth_win) / smooth_win, mode="same")
    return data * gain_lin[:, None]


def run_sox(sox_exe: str, inp: Path, out: Path, effects: list[str]) -> None:
    cmd = [sox_exe, "-V1", str(inp), str(out)] + effects
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"SoX failed ({res.returncode}): {res.stderr.strip()}\nCMD: {cmd}")


def delay_stereo(data: np.ndarray, sr: int, delay_l_ms: float, delay_r_ms: float) -> np.ndarray:
    dl = int(round(delay_l_ms * 0.001 * sr))
    dr = int(round(delay_r_ms * 0.001 * sr))
    out = np.zeros_like(data)
    if dl < len(data):
        out[dl:, 0] = data[: len(data) - dl, 0]
    if dr < len(data):
        out[dr:, 1] = data[: len(data) - dr, 1]
    return out


def pad_to_length(arr: np.ndarray, length: int) -> np.ndarray:
    if len(arr) >= length:
        return arr[:length]
    out = np.zeros((length, arr.shape[1]), dtype=np.float64)
    out[: len(arr)] = arr
    return out


def demonic_overdrive(data: np.ndarray, sr: int, drive: float) -> np.ndarray:
    """Asymmetric warm fiery saturation on vocal mids so words stay intelligible while gaining demonic grit."""
    band = butter_sos_filter(data, sr, [220.0, 3400.0], btype="bandpass", order=2)
    # Asymmetric tanh adds both even (warm roar) and odd (gravelly rasp) harmonics; strip DC afterward.
    driven = np.tanh(drive * band + 0.14) - math.tanh(0.14)
    driven = butter_sos_filter(driven, sr, [180.0, 4200.0], btype="bandpass", order=2)
    # Normalize bus back to match input energy
    in_rms = float(np.sqrt(np.mean(band * band)) + 1e-9)
    out_rms = float(np.sqrt(np.mean(driven * driven)) + 1e-9)
    return driven * (in_rms / out_rms)


def demonic_growl_layer(data: np.ndarray, sr: int, growl_hz: float) -> np.ndarray:
    """Low-frequency guttural throat-rasp modulation (stereo phase-offset) for demonic texture."""
    band = butter_sos_filter(data, sr, [140.0, 1800.0], btype="bandpass", order=2)
    t = np.arange(len(band), dtype=np.float64) / sr
    # Dual-harmonic guttural carrier (fundamental + slight octave flutter), stereo offset
    mod_l = 0.65 * np.sin(2.0 * math.pi * growl_hz * t) + 0.35 * np.sin(2.0 * math.pi * (growl_hz * 1.51) * t + 0.7)
    mod_r = 0.65 * np.sin(2.0 * math.pi * (growl_hz * 1.03) * t + 1.4) + 0.35 * np.sin(2.0 * math.pi * (growl_hz * 1.49) * t + 2.1)
    mod = np.stack([mod_l, mod_r], axis=1)
    growl = np.tanh(2.4 * (band * mod))
    return butter_sos_filter(growl, sr, [90.0, 2200.0], btype="bandpass", order=2)


def soft_limit(data: np.ndarray, ceiling_db: float = -1.5) -> np.ndarray:
    ceiling = 10.0 ** (ceiling_db / 20.0)
    knee = ceiling * 0.70
    mag = np.abs(data)
    over = np.maximum(0.0, mag - knee)
    headroom = ceiling - knee
    limited_mag = np.where(
        mag <= knee,
        mag,
        knee + headroom * np.tanh(over / max(headroom, 1e-6)),
    )
    return np.sign(data) * limited_mag


def trim_reverb_tail(data: np.ndarray, sr: int, floor_db: float = -66.0, fade_ms: float = 35.0) -> np.ndarray:
    thresh = 10.0 ** (floor_db / 20.0)
    mono_abs = np.max(np.abs(data), axis=1)
    above = np.flatnonzero(mono_abs >= thresh)
    if above.size == 0:
        return data
    end = min(len(data), int(above[-1]) + int(0.055 * sr))
    out = data[:end].copy()
    fade_n = min(int(fade_ms * 0.001 * sr), len(out) // 4)
    if fade_n > 1:
        ramp = 0.5 * (1.0 + np.cos(np.linspace(0.0, math.pi, fade_n)))
        out[-fade_n:] *= ramp[:, None]
    return out


def process_clip(
    sox_exe: str,
    src_path: Path,
    dst_path: Path,
    profile: DemonicProfile,
    tmp_dir: Path,
    intensity: float = 1.0,
) -> dict[str, float]:
    raw, sr = read_wav_stereo_f64(src_path)

    # 1. Cleanup: DC offset removal, 55 Hz rumble cut, silence trim, soft noise gate
    x = raw - np.mean(raw, axis=0, keepdims=True)
    x = butter_sos_filter(x, sr, 55.0, btype="highpass", order=2)
    x = trim_silence(x, sr)
    x = soft_noise_gate(x, sr, threshold_db=-44.0, ratio=2.6)

    if sr != TARGET_SR:
        g = math.gcd(TARGET_SR, sr)
        x = signal.resample_poly(x, TARGET_SR // g, sr // g, axis=0)
        sr = TARGET_SR

    peak0 = float(np.max(np.abs(x))) + 1e-12
    x = x * (0.50 / peak0)

    clean_wav = tmp_dir / f"{dst_path.stem}_clean.wav"
    core_wav = tmp_dir / f"{dst_path.stem}_core.wav"
    sub_wav = tmp_dir / f"{dst_path.stem}_sub.wav"
    rev_wav = tmp_dir / f"{dst_path.stem}_rev.wav"
    write_wav_stereo_pcm16(clean_wav, x, sr)

    # 2. Deepened core demonic voice
    core_cents = profile.core_pitch_cents * intensity
    run_sox(sox_exe, clean_wav, core_wav, ["pitch", f"{core_cents:.1f}"])
    core, _ = read_wav_stereo_f64(core_wav)
    core = pad_to_length(core, len(x))

    # 3. Heavy abyssal sub-octave rumble double
    sub_cents = profile.sub_pitch_cents * intensity
    run_sox(sox_exe, clean_wav, sub_wav, ["pitch", f"{sub_cents:.1f}"])
    sub, _ = read_wav_stereo_f64(sub_wav)
    sub = pad_to_length(sub, len(x))
    sub = butter_sos_filter(sub, sr, profile.sub_lp_hz, btype="lowpass", order=2)
    sub = delay_stereo(sub, sr, profile.sub_delay_ms, profile.sub_delay_ms + 4.0)

    # 4. Parallel fiery asymmetric overdrive + guttural throat growl
    grit = demonic_overdrive(core, sr, drive=profile.overdrive_gain * intensity)
    growl = demonic_growl_layer(core, sr, growl_hz=profile.growl_hz)

    voice_body = (
        0.74 * core
        + (profile.sub_mix * intensity) * sub
        + (profile.overdrive_mix * intensity) * grit
        + (profile.growl_mix * intensity) * growl
    )

    body_wav = tmp_dir / f"{dst_path.stem}_body.wav"
    padded_len = len(voice_body) + int(profile.tail_pad_s * sr)
    write_wav_stereo_pcm16(body_wav, pad_to_length(voice_body, padded_len), sr)

    # 5. Dark subterranean cavern reverb (100% wet bus, band-limited)
    run_sox(
        sox_exe,
        body_wav,
        rev_wav,
        ["highpass", "180", "lowpass", "3600", "reverb", "-w", *profile.reverb_args],
    )
    rev, _ = read_wav_stereo_f64(rev_wav)
    rev = pad_to_length(rev, padded_len)

    mix = pad_to_length(voice_body, padded_len) + (profile.reverb_mix * intensity) * rev

    # 6. Demonic EQ: chest rumble (+2.5 dB @ 120 Hz), mud scoop (-2.0 dB @ 380 Hz), fiery intelligibility (+2.8 dB @ 2.6 kHz)
    mix = butter_sos_filter(mix, sr, 42.0, btype="highpass", order=2)
    mix = peaking_eq(mix, sr, freq=120.0, gain_db=2.5, q=1.0)
    mix = peaking_eq(mix, sr, freq=380.0, gain_db=-2.0, q=1.2)
    mix = peaking_eq(mix, sr, freq=2600.0, gain_db=2.8, q=1.1)

    # 7. Active-speech RMS normalization
    mono_sq = np.mean(mix * mix, axis=1)
    win = int(0.020 * sr)
    rms_env = np.sqrt(np.convolve(mono_sq, np.ones(win) / win, mode="same") + 1e-18)
    gate_thresh = float(np.max(rms_env)) * (10.0 ** (-20.0 / 20.0))
    active_samples = rms_env[rms_env >= gate_thresh]
    active_rms = float(np.sqrt(np.mean(active_samples * active_samples))) if active_samples.size else 1e-4
    target_rms = 10.0 ** (profile.target_active_rms_db / 20.0)
    mix *= target_rms / max(active_rms, 1e-6)

    # 8. Soft-knee peak limiter (-1.5 dBFS) + clean tail trim + 4 ms click guard
    mix = soft_limit(mix, ceiling_db=-1.5)
    mix = trim_reverb_tail(mix, sr, floor_db=-64.0, fade_ms=35.0)
    guard = min(int(0.004 * sr), len(mix) // 4)
    if guard > 1:
        mix[:guard] *= np.linspace(0.0, 1.0, guard)[:, None]

    write_wav_stereo_pcm16(dst_path, mix, sr)

    peak_db = 20.0 * math.log10(float(np.max(np.abs(mix))) + 1e-12)
    rms_db = 20.0 * math.log10(float(np.sqrt(np.mean(mix * mix))) + 1e-12)
    clipped = int(np.sum(np.abs(mix) >= 0.9999))
    return {
        "duration_s": len(mix) / float(sr),
        "peak_db": peak_db,
        "rms_db": rms_db,
        "clipped": float(clipped),
        "size_kb": dst_path.stat().st_size / 1024.0,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Clean, deepen, and demonically distort Infernal Demon Lord voicelines.")
    parser.add_argument(
        "--input",
        default=str(Path.home() / "Downloads" / "infernal_demon_lord_voicelines"),
        help="Folder containing raw idl_*.wav recordings.",
    )
    parser.add_argument(
        "--output",
        default=None,
        help="Output folder for processed WAVs (defaults to Intermediate/ProcessedAudio/InfernalVoice).",
    )
    parser.add_argument(
        "--intensity",
        type=float,
        default=1.0,
        help="Demonic filter intensity multiplier (e.g. 0.75 for cleaner, 1.25 for heavier demon).",
    )
    args = parser.parse_args()

    sox_exe = shutil.which("sox")
    if not sox_exe:
        raise RuntimeError("SoX (`sox`) was not found on PATH.")

    project_root = Path(__file__).resolve().parent.parent
    in_dir = Path(args.input)
    out_dir = Path(args.output) if args.output else project_root / "Intermediate" / "ProcessedAudio" / "InfernalVoice"
    out_dir.mkdir(parents=True, exist_ok=True)

    print(f"Processing {len(VOICELINE_MANIFEST)} Infernal Demon Lord voicelines (intensity={args.intensity:.2f})")
    print(f"  Input : {in_dir}")
    print(f"  Output: {out_dir}")
    print(f"{'Asset':26s} | {'Cue':18s} | {'Profile':6s} | {'Dur(s)':6s} | {'Peak(dB)':8s} | {'RMS(dB)':7s} | {'Clip':4s} | {'Size(KB)':8s}")
    print("-" * 104)

    total_kb = 0.0
    with tempfile.TemporaryDirectory(prefix="infernal_vo_") as tmp:
        tmp_dir = Path(tmp)
        for src_name, asset_name, cue_name, profile_key in VOICELINE_MANIFEST:
            src_path = in_dir / src_name
            if not src_path.is_file():
                raise FileNotFoundError(f"Missing expected voiceline source: {src_path}")
            dst_path = out_dir / f"{asset_name}.wav"
            stats = process_clip(sox_exe, src_path, dst_path, PROFILES[profile_key], tmp_dir, args.intensity)
            total_kb += stats["size_kb"]
            print(
                f"{asset_name:26s} | {cue_name:18s} | {profile_key:6s} | "
                f"{stats['duration_s']:6.2f} | {stats['peak_db']:8.2f} | {stats['rms_db']:7.2f} | "
                f"{int(stats['clipped']):4d} | {stats['size_kb']:8.1f}"
            )

    print("-" * 104)
    print(f"INFERNAL_VOICELINES_PROCESSED count={len(VOICELINE_MANIFEST)} total_mb={total_kb / 1024.0:.2f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
