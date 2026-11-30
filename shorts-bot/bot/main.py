"""Daily run: trends -> script -> voice -> footage -> render -> upload -> record."""
import argparse
import re
import shutil
import traceback
from datetime import datetime

from . import analytics, config, footage, history, render, script_free, trends, voice
from .uploaders import meta, tiktok, youtube

UPLOADERS = {
    "youtube": (youtube.enabled, youtube.upload),
    "tiktok": (tiktok.enabled, tiktok.upload),
    "instagram": (meta.instagram_enabled, meta.upload_instagram),
    "facebook": (meta.facebook_enabled, meta.upload_facebook),
}


def make_one(state: dict, dry_run: bool) -> None:
    if config.SCRIPT_MODE == "claude":
        from . import script as scriptgen  # needs ANTHROPIC_API_KEY (paid)
        candidates = trends.collect(config.TRENDS_GEO)
        if not candidates:
            raise RuntimeError("No trend sources responded")
        sc = scriptgen.write(candidates, history.used_topics(state), analytics.insights(state))
    else:
        sc = script_free.write(history.used_topics(state))
    print(f"[script] {sc.topic!r} -> {sc.title!r}")

    slug = re.sub(r"[^a-z0-9]+", "-", sc.topic.lower()).strip("-")[:40]
    work = config.OUT_DIR / f"{datetime.now():%Y%m%d-%H%M%S}-{slug}"
    work.mkdir(parents=True, exist_ok=True)
    (work / "script.json").write_text(sc.model_dump_json(indent=2))

    audio = work / "voice.mp3"
    words = voice.synthesize(sc.narration, config.VOICE, config.TTS_RATE, audio)
    total = render.probe_duration(audio)
    durs = render.line_durations([l.text for l in sc.lines], words, total)
    clips = footage.fetch([l.broll for l in sc.lines], durs, work)
    video = render.build(clips, durs, audio, words, work, work / "short.mp4")
    print(f"[render] {video} ({total:.1f}s)")

    uploads = {}
    for name in config.PLATFORMS:
        is_on, upload = UPLOADERS[name]
        if dry_run or not is_on():
            print(f"[upload] {name}: skipped ({'dry run' if dry_run else 'no credentials'})")
            continue
        try:
            uploads[name] = upload(video, sc)
            print(f"[upload] {name}: {uploads[name]}")
        except Exception:
            print(f"[upload] {name}: FAILED")
            traceback.print_exc()
    if not dry_run:
        history.record(state, sc, uploads)
    for f in [*work.glob("*_[0-9][0-9].mp4"), work / "joined.mp4"]:  # keep only the final video
        f.unlink(missing_ok=True)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry-run", action="store_true", help="render only, no uploads, no history")
    ap.add_argument("-n", type=int, default=config.VIDEOS_PER_RUN)
    args = ap.parse_args()
    if not shutil.which("ffmpeg"):
        raise SystemExit("ffmpeg is required")

    state = history.load()
    analytics.refresh(state)
    failures = 0
    for _ in range(args.n):
        try:
            make_one(state, args.dry_run)
        except Exception:
            failures += 1
            traceback.print_exc()
        history.save(state)  # save after each video so partial progress survives
    if failures == args.n:
        raise SystemExit("every video failed")


if __name__ == "__main__":
    main()
