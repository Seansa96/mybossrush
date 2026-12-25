"""Clean up and loudness-normalize the merchant's voicelines into UE5-ready 48 kHz WAVs.

Usage:
    python BuildScripts/ProcessMerchantVoicelines.py \
        --input "c:/Users/SeanS/Downloads/merchant_voicelines" \
        --output "Intermediate/ProcessedAudio/MerchantVoice"

Requires: Python 3, numpy, scipy.
"""
import argparse
import math
import wave
from pathlib import Path

import numpy as np
from scipy import signal

TARGET_SR = 48000

# Explicit mapping from source filename -> (UE Asset Name, Cue Category)
VOICELINE_MANIFEST: list[tuple[str, str, str]] = [
    ("merchant_greeting_1.wav", "VO_Merchant_Greeting_01", "Greeting"),
    ("merchant_greeting_2.wav", "VO_Merchant_Greeting_02", "Greeting"),
    ("merchant-greeting_3.wav", "VO_Merchant_Greeting_03", "Greeting"),
    ("merchant_greeting_4.wav", "VO_Merchant_Greeting_04", "Greeting"),
    ("merchant_greeting_5.wav", "VO_Merchant_Greeting_05", "Greeting"),
    ("merchant-greeting_6.wav", "VO_Merchant_Greeting_06", "Greeting"),
    ("merchant_greeting_7.wav", "VO_Merchant_Greeting_07", "Greeting"),
    ("merchant_greeting_8.wav", "VO_Merchant_Greeting_08", "Greeting"),
    ("merchant_greeting_9.wav", "VO_Merchant_Greeting_09", "Greeting"),
    ("merchant_bye_1.wav", "VO_Merchant_Bye_01", "Farewell"),
    ("merchant_bye_2.wav", "VO_Merchant_Bye_02", "Farewell"),
    ("merchant_bye_3.wav", "VO_Merchant_Bye_03", "Farewell"),
    ("merchant_bye_4.wav", "VO_Merchant_Bye_04", "Farewell"),
    ("merchant_bye_5.wav", "VO_Merchant_Bye_05", "Farewell"),
    ("merchant_bye_6.wav", "VO_Merchant_Bye_06", "Farewell"),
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


def butter_highpass(data: np.ndarray, sr: int, cutoff_hz: float = 65.0, order: int = 2) -> np.ndarray:
    sos = signal.butter(order, cutoff_hz, btype="highpass", fs=sr, output="sos")
    return signal.sosfiltfilt(sos, data, axis=0)


def trim_silence(
    data: np.ndarray,
    sr: int,
    threshold_db: float = -36.0,
    pre_roll_ms: float = 15.0,
    post_roll_ms: float = 55.0,
    fade_in_ms: float = 10.0,
    fade_out_ms: float = 30.0,
) -> np.ndarray:
    mono_sq = np.mean(data * data, axis=1)
    win = max(1, int(0.010 * sr))
    rms = np.sqrt(np.convolve(mono_sq, np.ones(win) / win, mode="same") + 1e-18)
    peak_rms = float(np.max(rms))
    thresh = max(10.0 ** (threshold_db / 20.0), peak_rms * (10.0 ** (-34.0 / 20.0)))
    active = np.flatnonzero(rms >= thresh)
    if active.size == 0:
        return data.copy()

    start = max(0, int(active[0]) - int(pre_roll_ms * 0.001 * sr))
    end = min(len(data), int(active[-1]) + int(post_roll_ms * 0.001 * sr))
    trimmed = data[start:end].copy()

    fin = min(int(fade_in_ms * 0.001 * sr), len(trimmed) // 4)
    if fin > 1:
        trimmed[:fin] *= (0.5 * (1.0 - np.cos(np.linspace(0.0, math.pi, fin))))[:, None]

    fout = min(int(fade_out_ms * 0.001 * sr), len(trimmed) // 4)
    if fout > 1:
        trimmed[-fout:] *= (0.5 * (1.0 + np.cos(np.linspace(0.0, math.pi, fout))))[:, None]

    return trimmed


def soft_noise_gate(data: np.ndarray, sr: int, threshold_db: float = -48.0, ratio: float = 2.2) -> np.ndarray:
    mono_abs = np.max(np.abs(data), axis=1)
    win = max(1, int(0.015 * sr))
    env = np.sqrt(np.convolve(mono_abs * mono_abs, np.ones(win) / win, mode="same") + 1e-18)
    env_db = 20.0 * np.log10(env + 1e-12)
    below = np.minimum(0.0, env_db - threshold_db)
    gain_db = np.maximum(-15.0, below * (1.0 - 1.0 / ratio))
    smooth_win = max(1, int(0.035 * sr))
    gain_lin = np.convolve(10.0 ** (gain_db / 20.0), np.ones(smooth_win) / smooth_win, mode="same")
    return data * gain_lin[:, None]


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


def process_clip(src_path: Path, dst_path: Path, target_active_rms_db: float = -16.0) -> dict[str, float]:
    raw, sr = read_wav_stereo_f64(src_path)

    # Cleanup: DC removal, 65 Hz high-pass, trim leading/trailing silence, gentle noise gate
    x = raw - np.mean(raw, axis=0, keepdims=True)
    x = butter_highpass(x, sr, 65.0, order=2)
    x = trim_silence(x, sr)
    x = soft_noise_gate(x, sr, threshold_db=-48.0, ratio=2.2)

    # High-quality resample to 48 kHz
    if sr != TARGET_SR:
        g = math.gcd(TARGET_SR, sr)
        x = signal.resample_poly(x, TARGET_SR // g, sr // g, axis=0)
        sr = TARGET_SR

    # Active-speech RMS normalization so all greetings & farewells sit at an even volume
    mono_sq = np.mean(x * x, axis=1)
    win = int(0.020 * sr)
    rms_env = np.sqrt(np.convolve(mono_sq, np.ones(win) / win, mode="same") + 1e-18)
    gate_thresh = float(np.max(rms_env)) * (10.0 ** (-20.0 / 20.0))
    active_samples = rms_env[rms_env >= gate_thresh]
    active_rms = float(np.sqrt(np.mean(active_samples * active_samples))) if active_samples.size else 1e-4
    x *= (10.0 ** (target_active_rms_db / 20.0)) / max(active_rms, 1e-6)

    # Smooth peak ceiling at -1.5 dBFS (0 clipped samples)
    x = soft_limit(x, ceiling_db=-1.5)

    guard = min(int(0.004 * sr), len(x) // 4)
    if guard > 1:
        x[:guard] *= np.linspace(0.0, 1.0, guard)[:, None]

    write_wav_stereo_pcm16(dst_path, x, sr)

    peak_db = 20.0 * math.log10(float(np.max(np.abs(x))) + 1e-12)
    rms_db = 20.0 * math.log10(float(np.sqrt(np.mean(x * x))) + 1e-12)
    clipped = int(np.sum(np.abs(x) >= 0.9999))
    return {
        "duration_s": len(x) / float(sr),
        "peak_db": peak_db,
        "rms_db": rms_db,
        "clipped": float(clipped),
        "size_kb": dst_path.stat().st_size / 1024.0,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Clean and normalize merchant voicelines.")
    parser.add_argument(
        "--input",
        default=r"c:\Users\SeanS\Downloads\merchant_voicelines",
        help="Folder containing raw merchant_*.wav voicelines.",
    )
    parser.add_argument(
        "--output",
        default=None,
        help="Output folder for processed VO_Merchant_*.wav files.",
    )
    args = parser.parse_args()

    project_root = Path(__file__).resolve().parent.parent
    in_dir = Path(args.input)
    out_dir = Path(args.output) if args.output else project_root / "Intermediate" / "ProcessedAudio" / "MerchantVoice"
    out_dir.mkdir(parents=True, exist_ok=True)

    print(f"Processing {len(VOICELINE_MANIFEST)} Merchant voicelines")
    print(f"  Input : {in_dir}")
    print(f"  Output: {out_dir}")
    print(f"{'Asset':26s} | {'Cue':10s} | {'Dur(s)':6s} | {'Peak(dB)':8s} | {'RMS(dB)':7s} | {'Clip':4s} | {'Size(KB)':8s}")
    print("-" * 88)

    total_kb = 0.0
    for src_name, asset_name, cue_name in VOICELINE_MANIFEST:
        src_path = in_dir / src_name
        if not src_path.is_file():
            raise FileNotFoundError(f"Missing expected merchant voiceline source: {src_path}")
        dst_path = out_dir / f"{asset_name}.wav"
        stats = process_clip(src_path, dst_path)
        total_kb += stats["size_kb"]
        print(
            f"{asset_name:26s} | {cue_name:10s} | "
            f"{stats['duration_s']:6.2f} | {stats['peak_db']:8.2f} | {stats['rms_db']:7.2f} | "
            f"{int(stats['clipped']):4d} | {stats['size_kb']:8.1f}"
        )

    print("-" * 88)
    print(f"MERCHANT_VOICELINES_PROCESSED count={len(VOICELINE_MANIFEST)} total_mb={total_kb / 1024.0:.2f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
