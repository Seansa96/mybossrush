"""Clean up and spectrally filter Sevarog's voicelines into UE5-ready 48 kHz WAVs.

Usage:
    python BuildScripts/ProcessSevarogVoicelines.py \
        --input "c:/Users/SeanS/Downloads/sevarog_voicelines" \
        --output "Intermediate/ProcessedAudio/SevarogVoice"

Requires: Python 3, numpy, scipy, and SoX (`sox` on PATH).
"""
import argparse
import math
import os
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
class SpectralProfile:
    name: str
    core_pitch_cents: float
    sub_pitch_cents: float
    sub_mix: float
    sub_delay_ms: float
    sub_lp_hz: float
    wraith_double_mix: float
    pre_echo_mix: float
    pre_echo_ms: float
    reverb_args: tuple[str, ...]
    reverb_mix: float
    tail_pad_s: float
    target_active_rms_db: float


PROFILES: dict[str, SpectralProfile] = {
    # Punchy & crisp for quick grunts and comedic interrupt cutoffs (0 ms pre-echo delay)
    "tight": SpectralProfile(
        name="tight",
        core_pitch_cents=-95.0,
        sub_pitch_cents=-380.0,
        sub_mix=0.20,
        sub_delay_ms=11.0,
        sub_lp_hz=760.0,
        wraith_double_mix=0.14,
        pre_echo_mix=0.0,
        pre_echo_ms=0.0,
        reverb_args=("45", "55", "62", "78", "8", "0"),
        reverb_mix=0.22,
        tail_pad_s=0.60,
        target_active_rms_db=-16.0,
    ),
    # Spooky spectral presence for Soul Bolt & Shadow Laser casts
    "medium": SpectralProfile(
        name="medium",
        core_pitch_cents=-115.0,
        sub_pitch_cents=-430.0,
        sub_mix=0.24,
        sub_delay_ms=14.0,
        sub_lp_hz=820.0,
        wraith_double_mix=0.18,
        pre_echo_mix=0.08,
        pre_echo_ms=110.0,
        reverb_args=("64", "48", "80", "88", "14", "0"),
        reverb_mix=0.28,
        tail_pad_s=1.00,
        target_active_rms_db=-15.2,
    ),
    # Grand, cavernous undead wraith lord for Pull, Cataclysm, Shackles, Death
    "full": SpectralProfile(
        name="full",
        core_pitch_cents=-135.0,
        sub_pitch_cents=-480.0,
        sub_mix=0.27,
        sub_delay_ms=16.0,
        sub_lp_hz=860.0,
        wraith_double_mix=0.20,
        pre_echo_mix=0.11,
        pre_echo_ms=145.0,
        reverb_args=("76", "44", "90", "95", "18", "0"),
        reverb_mix=0.33,
        tail_pad_s=1.40,
        target_active_rms_db=-15.0,
    ),
}

# Explicit mapping from source filename -> (UE Asset Name, Cue Category, Spectral Profile)
VOICELINE_MANIFEST: list[tuple[str, str, str, str]] = [
    ("boss_pull_1.wav", "VO_Sevarog_Pull_01", "Pull", "full"),
    ("boss_pull_2.wav", "VO_Sevarog_Pull_02", "Pull", "full"),
    ("boss_pull_3.wav", "VO_Sevarog_Pull_03", "Pull", "full"),
    ("boss_grunt_1.wav", "VO_Sevarog_Grunt_01", "ConeCleave", "tight"),
    ("boss_grunt_2.wav", "VO_Sevarog_Grunt_02", "ConeCleave", "tight"),
    ("boss_grunt_3.wav", "VO_Sevarog_Grunt_03", "ConeCleave", "tight"),
    ("boss_cast_1.wav", "VO_Sevarog_SoulBolt_01", "SoulBolt", "medium"),
    ("boss_cast_2.wav", "VO_Sevarog_SoulBolt_02", "SoulBolt", "medium"),
    ("boss_cast_3.wav", "VO_Sevarog_SoulBolt_03", "SoulBolt", "medium"),
    ("boss_cataclyms_1.wav", "VO_Sevarog_Cataclysm_01", "GrandCataclysm", "full"),
    ("boss_cataclysm_2.wav", "VO_Sevarog_Cataclysm_02", "GrandCataclysm", "full"),
    ("boss_shackles_1.wav", "VO_Sevarog_Shackles_01", "ShacklesOfNight", "full"),
    ("boss_shackles_2.wav", "VO_Sevarog_Shackles_02", "ShacklesOfNight", "full"),
    ("boss_shacklesbroken_1.wav", "VO_Sevarog_ShacklesBroken_01", "ShacklesBroken", "medium"),
    ("boss_shacklesbroken_2.wav", "VO_Sevarog_ShacklesBroken_02", "ShacklesBroken", "medium"),
    ("boss_shacklesbroken_3.wav", "VO_Sevarog_ShacklesBroken_03", "ShacklesBroken", "medium"),
    ("boss_laserbeam_1.wav", "VO_Sevarog_ShadowLaser_01", "ShadowLaser", "medium"),
    ("boss_laserbeam_2.wav", "VO_Sevarog_ShadowLaser_02", "ShadowLaser", "medium"),
    ("boss_laserbeam_3.wav", "VO_Sevarog_ShadowLaser_03", "ShadowLaser", "medium"),
    ("boss_successful_interrupt_1.wav", "VO_Sevarog_Interrupt_01", "Interrupted", "tight"),
    ("boss_successful_interrupt_2.wav", "VO_Sevarog_Interrupt_02", "Interrupted", "tight"),
    ("boss_successful_interrupt_3.wav", "VO_Sevarog_Interrupt_03", "Interrupted", "tight"),
    ("boss_death_line.wav", "VO_Sevarog_Death_01", "Death", "full"),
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
    """RBJ audio EQ cookbook peaking filter."""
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
    pre_roll_ms: float = 15.0,
    post_roll_ms: float = 45.0,
    fade_in_ms: float = 10.0,
    fade_out_ms: float = 25.0,
) -> np.ndarray:
    mono_sq = np.mean(data * data, axis=1)
    win = max(1, int(0.010 * sr))
    kernel = np.ones(win, dtype=np.float64) / win
    rms = np.sqrt(np.convolve(mono_sq, kernel, mode="same") + 1e-18)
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


def soft_noise_gate(data: np.ndarray, sr: int, threshold_db: float = -46.0, ratio: float = 2.5) -> np.ndarray:
    mono_abs = np.max(np.abs(data), axis=1)
    # Fast RMS-like smoothing
    win = max(1, int(0.015 * sr))
    env = np.sqrt(np.convolve(mono_abs * mono_abs, np.ones(win) / win, mode="same") + 1e-18)
    env_db = 20.0 * np.log10(env + 1e-12)
    below = np.minimum(0.0, env_db - threshold_db)
    gain_db = np.maximum(-18.0, below * (1.0 - 1.0 / ratio))
    # Smooth gain envelope to eliminate chatter
    smooth_win = max(1, int(0.035 * sr))
    gain_lin = np.convolve(10.0 ** (gain_db / 20.0), np.ones(smooth_win) / smooth_win, mode="same")
    return data * gain_lin[:, None]


def run_sox(sox_exe: str, inp: Path, out: Path, effects: list[str]) -> None:
    cmd = [sox_exe, "-V1", str(inp), str(out)] + effects
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"SoX failed ({res.returncode}): {res.stderr.strip()}\nCMD: {cmd}")


def stereo_wraith_chorus(data: np.ndarray, sr: int) -> np.ndarray:
    """Create a spooky, hollow detuned stereo shimmer layer using modulated fractional delays."""
    bp = butter_sos_filter(data, sr, [550.0, 3600.0], btype="bandpass", order=2)
    n = len(bp)
    idx = np.arange(n, dtype=np.float64)
    t = idx / sr

    # Left & Right slow opposing LFO modulation (14..23 ms) for eerie ghostly drift
    delay_l = (0.017 + 0.0045 * np.sin(2.0 * math.pi * 0.63 * t)) * sr
    delay_r = (0.021 + 0.0045 * np.sin(2.0 * math.pi * 0.79 * t + 1.9)) * sr

    pos_l = np.clip(idx - delay_l, 0.0, n - 1.0)
    pos_r = np.clip(idx - delay_r, 0.0, n - 1.0)

    out_l = np.interp(pos_l, idx, bp[:, 1])  # cross-channel swap widens stereo image
    out_r = np.interp(pos_r, idx, bp[:, 0])
    return np.stack([out_l, out_r], axis=1)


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


def soft_limit(data: np.ndarray, ceiling_db: float = -1.5) -> np.ndarray:
    ceiling = 10.0 ** (ceiling_db / 20.0)
    knee = ceiling * 0.72
    mag = np.abs(data)
    over = np.maximum(0.0, mag - knee)
    headroom = ceiling - knee
    limited_mag = np.where(
        mag <= knee,
        mag,
        knee + headroom * np.tanh(over / max(headroom, 1e-6)),
    )
    return np.sign(data) * limited_mag


def trim_reverb_tail(data: np.ndarray, sr: int, floor_db: float = -68.0, fade_ms: float = 35.0) -> np.ndarray:
    thresh = 10.0 ** (floor_db / 20.0)
    mono_abs = np.max(np.abs(data), axis=1)
    above = np.flatnonzero(mono_abs >= thresh)
    if above.size == 0:
        return data
    end = min(len(data), int(above[-1]) + int(0.060 * sr))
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
    profile: SpectralProfile,
    tmp_dir: Path,
    intensity: float = 1.0,
) -> dict[str, float]:
    raw, sr = read_wav_stereo_f64(src_path)

    # 1. Cleanup: DC offset removal, high-pass 65 Hz, soft headroom, silence trim, gentle noise gate
    x = raw - np.mean(raw, axis=0, keepdims=True)
    x = butter_sos_filter(x, sr, 65.0, btype="highpass", order=2)
    x = trim_silence(x, sr)
    x = soft_noise_gate(x, sr, threshold_db=-46.0, ratio=2.4)

    # Resample cleanly to 48 kHz
    if sr != TARGET_SR:
        g = math.gcd(TARGET_SR, sr)
        x = signal.resample_poly(x, TARGET_SR // g, sr // g, axis=0)
        sr = TARGET_SR

    # Gain-stage to -6 dBFS peak before SoX pitch/reverb so nothing clips internally
    peak0 = float(np.max(np.abs(x))) + 1e-12
    x = x * (0.50 / peak0)

    clean_wav = tmp_dir / f"{dst_path.stem}_clean.wav"
    core_wav = tmp_dir / f"{dst_path.stem}_core.wav"
    sub_wav = tmp_dir / f"{dst_path.stem}_sub.wav"
    rev_wav = tmp_dir / f"{dst_path.stem}_rev.wav"
    write_wav_stereo_pcm16(clean_wav, x, sr)

    # 2. Core slightly darkened phantom voice
    core_cents = profile.core_pitch_cents * intensity
    run_sox(sox_exe, clean_wav, core_wav, ["pitch", f"{core_cents:.1f}"])
    core, _ = read_wav_stereo_f64(core_wav)
    # Trim any tiny SoX padding mismatch
    core = pad_to_length(core, len(x))

    # 3. Deep sub-spectral shadow double
    sub_cents = profile.sub_pitch_cents * intensity
    run_sox(sox_exe, clean_wav, sub_wav, ["pitch", f"{sub_cents:.1f}"])
    sub, _ = read_wav_stereo_f64(sub_wav)
    sub = pad_to_length(sub, len(x))
    sub = butter_sos_filter(sub, sr, profile.sub_lp_hz, btype="lowpass", order=2)
    sub = delay_stereo(sub, sr, profile.sub_delay_ms, profile.sub_delay_ms + 3.5)

    # 4. Eerie hollow wraith stereo double
    wraith = stereo_wraith_chorus(core, sr)

    # Combine dry spectral voice body before reverb
    voice_body = (
        0.78 * core
        + (profile.sub_mix * intensity) * sub
        + (profile.wraith_double_mix * intensity) * wraith
    )
    body_wav = tmp_dir / f"{dst_path.stem}_body.wav"
    # Pad tail so SoX reverb decays naturally
    padded_len = len(voice_body) + int(profile.tail_pad_s * sr)
    write_wav_stereo_pcm16(body_wav, pad_to_length(voice_body, padded_len), sr)

    # 5. Haunted spectral stereo cavern reverb (100% wet bus, band-limited so it stays eerie, not muddy)
    run_sox(
        sox_exe,
        body_wav,
        rev_wav,
        ["highpass", "240", "lowpass", "4600", "reverb", "-w", *profile.reverb_args],
    )
    rev, _ = read_wav_stereo_f64(rev_wav)
    rev = pad_to_length(rev, padded_len)
    # Add subtle ghostly stereo drift to the reverb tail
    rev = 0.72 * rev + 0.28 * stereo_wraith_chorus(rev, sr)

    # 6. Optional subtle ghostly reverse-reverb pre-echo halo (zero onset delay — aligned under onset)
    mix = pad_to_length(voice_body, padded_len) + (profile.reverb_mix * intensity) * rev
    if profile.pre_echo_mix > 0.0 and profile.pre_echo_ms > 0.0:
        rev_in = tmp_dir / f"{dst_path.stem}_revpre_in.wav"
        rev_out = tmp_dir / f"{dst_path.stem}_revpre_out.wav"
        reversed_core = core[::-1].copy()
        pre_pad = int(0.35 * sr)
        write_wav_stereo_pcm16(rev_in, pad_to_length(reversed_core, len(reversed_core) + pre_pad), sr)
        run_sox(
            sox_exe,
            rev_in,
            rev_out,
            ["highpass", "450", "lowpass", "3800", "reverb", "-w", "55", "50", "70", "85", "5", "0"],
        )
        pre_wet, _ = read_wav_stereo_f64(rev_out)
        # Reverse back so reverb swells INTO consonants; align so only a tight ghostly halo precedes speech
        pre_wet = pre_wet[::-1]
        shift = max(0, pre_pad - int(profile.pre_echo_ms * 0.001 * sr))
        pre_aligned = pre_wet[shift : shift + padded_len]
        pre_aligned = pad_to_length(pre_aligned, padded_len)
        # Gentle 35 ms fade-in at the very start so halo swells smoothly
        fin = min(int(0.035 * sr), len(pre_aligned) // 4)
        if fin > 1:
            pre_aligned[:fin] *= (0.5 * (1.0 - np.cos(np.linspace(0.0, math.pi, fin))))[:, None]
        mix += (profile.pre_echo_mix * intensity) * pre_aligned

    # 7. Combat presence EQ (+2.2 dB at 2.7 kHz) + tight low-cut guard at 55 Hz
    mix = butter_sos_filter(mix, sr, 55.0, btype="highpass", order=2)
    mix = peaking_eq(mix, sr, freq=2700.0, gain_db=2.2, q=1.1)

    # 8. Active-speech RMS loudness normalization so all 20 lines sit evenly in combat
    mono_sq = np.mean(mix * mix, axis=1)
    win = int(0.020 * sr)
    rms_env = np.sqrt(np.convolve(mono_sq, np.ones(win) / win, mode="same") + 1e-18)
    gate_thresh = float(np.max(rms_env)) * (10.0 ** (-20.0 / 20.0))
    active_samples = rms_env[rms_env >= gate_thresh]
    active_rms = float(np.sqrt(np.mean(active_samples * active_samples))) if active_samples.size else 1e-4
    target_rms = 10.0 ** (profile.target_active_rms_db / 20.0)
    mix *= target_rms / max(active_rms, 1e-6)

    # 9. Smooth soft-knee peak limiter at -1.5 dBFS (0 clipped samples) & trim silent end
    mix = soft_limit(mix, ceiling_db=-1.5)
    mix = trim_reverb_tail(mix, sr, floor_db=-66.0, fade_ms=35.0)

    # Tiny 4 ms start fade guard to ensure zero DC/click at sample 0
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
    parser = argparse.ArgumentParser(description="Clean and spectrally filter Sevarog voicelines.")
    parser.add_argument(
        "--input",
        default=r"c:\Users\SeanS\Downloads\sevarog_voicelines",
        help="Folder containing raw boss_*.wav voicelines.",
    )
    parser.add_argument(
        "--output",
        default=None,
        help="Output folder for processed VO_Sevarog_*.wav files (defaults to Intermediate/ProcessedAudio/SevarogVoice).",
    )
    parser.add_argument(
        "--intensity",
        type=float,
        default=1.0,
        help="Spectral filter intensity multiplier (e.g. 0.7 for subtler, 1.25 for heavier wraith).",
    )
    args = parser.parse_args()

    sox_exe = shutil.which("sox")
    if not sox_exe:
        raise RuntimeError("SoX (`sox`) was not found on PATH.")

    project_root = Path(__file__).resolve().parent.parent
    in_dir = Path(args.input)
    out_dir = Path(args.output) if args.output else project_root / "Intermediate" / "ProcessedAudio" / "SevarogVoice"
    out_dir.mkdir(parents=True, exist_ok=True)

    print(f"Processing {len(VOICELINE_MANIFEST)} Sevarog voicelines (intensity={args.intensity:.2f})")
    print(f"  Input : {in_dir}")
    print(f"  Output: {out_dir}")
    print(f"{'Asset':28s} | {'Cue':15s} | {'Profile':6s} | {'Dur(s)':6s} | {'Peak(dB)':8s} | {'RMS(dB)':7s} | {'Clip':4s} | {'Size(KB)':8s}")
    print("-" * 102)

    total_kb = 0.0
    with tempfile.TemporaryDirectory(prefix="sevarog_vo_") as tmp:
        tmp_dir = Path(tmp)
        for src_name, asset_name, cue_name, profile_key in VOICELINE_MANIFEST:
            src_path = in_dir / src_name
            if not src_path.is_file():
                raise FileNotFoundError(f"Missing expected voiceline source: {src_path}")
            dst_path = out_dir / f"{asset_name}.wav"
            stats = process_clip(sox_exe, src_path, dst_path, PROFILES[profile_key], tmp_dir, args.intensity)
            total_kb += stats["size_kb"]
            print(
                f"{asset_name:28s} | {cue_name:15s} | {profile_key:6s} | "
                f"{stats['duration_s']:6.2f} | {stats['peak_db']:8.2f} | {stats['rms_db']:7.2f} | "
                f"{int(stats['clipped']):4d} | {stats['size_kb']:8.1f}"
            )

    print("-" * 102)
    print(f"SEVAROG_VOICELINES_PROCESSED count={len(VOICELINE_MANIFEST)} total_mb={total_kb / 1024.0:.2f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
