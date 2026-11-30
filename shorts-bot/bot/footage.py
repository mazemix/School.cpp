"""Royalty-free vertical B-roll from Pexels (free API key: https://www.pexels.com/api/)."""
from pathlib import Path

import requests

from . import config


def _best_file(video: dict) -> str | None:
    files = [f for f in video.get("video_files", []) if f.get("file_type") == "video/mp4"]
    # prefer portrait, around 1080 wide, avoid huge 4K downloads
    files.sort(key=lambda f: (f["height"] < f["width"], abs((f.get("width") or 0) - 1080)))
    return files[0]["link"] if files else None


def search(query: str, used_ids: set, min_duration: float) -> str | None:
    if not config.PEXELS_API_KEY:
        return None
    r = requests.get("https://api.pexels.com/videos/search",
                     headers={"Authorization": config.PEXELS_API_KEY},
                     params={"query": query, "orientation": "portrait", "per_page": 15, "size": "medium"},
                     timeout=20)
    r.raise_for_status()
    for v in r.json().get("videos", []):
        if v["id"] in used_ids or v.get("duration", 0) < min_duration:
            continue
        link = _best_file(v)
        if link:
            used_ids.add(v["id"])
            return link
    return None


def fetch(queries: list[str], durations: list[float], workdir: Path) -> list[Path | None]:
    """One clip per narration line; None where nothing suitable was found."""
    used: set = set()
    paths: list[Path | None] = []
    for i, (q, d) in enumerate(zip(queries, durations)):
        link = None
        for attempt in (q, " ".join(q.split()[:2]), q.split()[0] if q else "nature"):
            try:
                link = search(attempt, used, d)
            except Exception as e:
                print(f"[footage] search '{attempt}' failed: {e}")
            if link:
                break
        if not link:
            paths.append(None)
            continue
        p = workdir / f"raw_{i:02d}.mp4"
        with requests.get(link, stream=True, timeout=60) as r:
            r.raise_for_status()
            with open(p, "wb") as f:
                for chunk in r.iter_content(1 << 20):
                    f.write(chunk)
        paths.append(p)
    return paths
