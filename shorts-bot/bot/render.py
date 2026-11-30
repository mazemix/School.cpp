"""Assemble the vertical video: B-roll per line + voice-over + word-synced captions."""
import subprocess
from pathlib import Path

from . import config

W, H, FPS = config.WIDTH, config.HEIGHT, config.FPS
PALETTE = ["0x1d3557", "0x3a0ca3", "0x264653", "0x6a040f", "0x14213d"]


def run(cmd: list[str]) -> None:
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)


def probe_duration(path: Path) -> float:
    out = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration",
                          "-of", "default=nw=1:nk=1", str(path)], capture_output=True, text=True, check=True)
    return float(out.stdout.strip())


def line_durations(lines: list[str], words: list[dict], total: float) -> list[float]:
    """Split the audio into per-line spans using the TTS word timings."""
    counts = [len(l.split()) for l in lines]
    bounds, idx = [0.0], 0
    for c in counts[:-1]:
        idx = min(idx + c, len(words) - 1)
        bounds.append(words[idx]["start"] if words else total * idx / max(sum(counts), 1))
    bounds.append(total)
    return [max(b - a, 0.5) for a, b in zip(bounds, bounds[1:])]


def _segment(src: Path | None, dur: float, out: Path, i: int) -> None:
    vf = (f"scale={W}:{H}:force_original_aspect_ratio=increase,crop={W}:{H},"
          f"fps={FPS},setsar=1,format=yuv420p")
    if src is None:  # no footage: animated colour background
        color = PALETTE[i % len(PALETTE)]
        run(["ffmpeg", "-y", "-f", "lavfi", "-i", f"color=c={color}:s={W}x{H}:r={FPS}:d={dur:.3f}",
             "-vf", "noise=alls=12:allf=t,format=yuv420p", "-c:v", "libx264", "-preset", "veryfast",
             "-t", f"{dur:.3f}", str(out)])
        return
    run(["ffmpeg", "-y", "-stream_loop", "-1", "-i", str(src), "-t", f"{dur:.3f}", "-an",
         "-vf", vf, "-c:v", "libx264", "-preset", "veryfast", "-crf", "21", str(out)])


def _ass_time(t: float) -> str:
    h, rem = divmod(max(t, 0), 3600)
    m, s = divmod(rem, 60)
    return f"{int(h)}:{int(m):02d}:{s:05.2f}"


def write_captions(words: list[dict], path: Path, per_chunk: int = 3) -> None:
    header = f"""[Script Info]
ScriptType: v4.00+
PlayResX: {W}
PlayResY: {H}

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Cap,DejaVu Sans,92,&H00FFFFFF,&H0000FFFF,&H00000000,&H64000000,-1,0,0,0,100,100,0,0,1,7,3,5,80,80,0,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
    events = []
    for i in range(0, len(words), per_chunk):
        chunk = words[i:i + per_chunk]
        end = words[i + per_chunk]["start"] if i + per_chunk < len(words) else chunk[-1]["end"] + 0.3
        for j, w in enumerate(chunk):  # highlight the word being spoken in yellow
            w_end = chunk[j + 1]["start"] if j + 1 < len(chunk) else end
            text = " ".join(("{\\c&H00E5FF&}" + x["word"].upper() + "{\\c&HFFFFFF&}") if k == j
                            else x["word"].upper() for k, x in enumerate(chunk))
            events.append(f"Dialogue: 0,{_ass_time(w['start'])},{_ass_time(w_end)},Cap,,0,0,0,,{text}")
    path.write_text(header + "\n".join(events) + "\n")


def build(clips: list[Path | None], durations: list[float], audio: Path, words: list[dict],
          workdir: Path, out: Path) -> Path:
    segs = []
    for i, (c, d) in enumerate(zip(clips, durations)):
        seg = workdir / f"seg_{i:02d}.mp4"
        _segment(c, d, seg, i)
        segs.append(seg)
    concat = workdir / "concat.txt"
    concat.write_text("".join(f"file '{s.name}'\n" for s in segs))
    joined = workdir / "joined.mp4"
    run(["ffmpeg", "-y", "-f", "concat", "-safe", "0", "-i", str(concat), "-c", "copy", str(joined)])
    subs = workdir / "captions.ass"
    write_captions(words, subs)
    # run in workdir so the ass filter gets a plain relative path (no escaping issues)
    subprocess.run(
        ["ffmpeg", "-y", "-i", joined.name, "-i", str(audio.resolve()),
         "-vf", f"ass={subs.name}", "-c:v", "libx264", "-preset", "medium", "-crf", "20",
         "-c:a", "aac", "-b:a", "160k", "-shortest", "-movflags", "+faststart", str(out.resolve())],
        check=True, cwd=workdir, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    return out
