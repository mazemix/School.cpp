"""TikTok Content Posting API (direct post). Needs an app with the video.publish scope.

Until TikTok audits the app, posts can only be private (SELF_ONLY)."""
import os

import requests

from .. import config

API = "https://open.tiktokapis.com/v2"


def enabled() -> bool:
    return bool(config.TIKTOK_CLIENT_KEY and config.TIKTOK_CLIENT_SECRET and config.TIKTOK_REFRESH_TOKEN)


def _access_token() -> str:
    r = requests.post(f"{API}/oauth/token/", timeout=30, data={
        "client_key": config.TIKTOK_CLIENT_KEY, "client_secret": config.TIKTOK_CLIENT_SECRET,
        "grant_type": "refresh_token", "refresh_token": config.TIKTOK_REFRESH_TOKEN})
    r.raise_for_status()
    data = r.json()
    if data.get("refresh_token") and data["refresh_token"] != config.TIKTOK_REFRESH_TOKEN:
        print("[tiktok] NOTE: TikTok issued a new refresh token; update the TIKTOK_REFRESH_TOKEN secret "
              "(run scripts/get_tiktok_token.py again) before the old one expires.")
    return data["access_token"]


def upload(path, script) -> dict:
    token = _access_token()
    size = os.path.getsize(path)
    chunk = size if size <= 64 * 1024 * 1024 else 10 * 1024 * 1024
    count = max(1, size // chunk)
    caption = f"{script.title} " + " ".join("#" + h.lstrip("#") for h in script.hashtags)
    r = requests.post(f"{API}/post/publish/video/init/", timeout=30,
                      headers={"Authorization": f"Bearer {token}",
                               "Content-Type": "application/json; charset=UTF-8"},
                      json={"post_info": {"title": caption[:2200], "privacy_level": config.TIKTOK_PRIVACY,
                                          "is_aigc": True},
                            "source_info": {"source": "FILE_UPLOAD", "video_size": size,
                                            "chunk_size": chunk, "total_chunk_count": count}})
    r.raise_for_status()
    data = r.json()["data"]
    with open(path, "rb") as f:
        for i in range(count):
            start = i * chunk
            end = size - 1 if i == count - 1 else start + chunk - 1  # last chunk takes the remainder
            f.seek(start)
            body = f.read(end - start + 1)
            requests.put(data["upload_url"], data=body, timeout=300, headers={
                "Content-Type": "video/mp4", "Content-Range": f"bytes {start}-{end}/{size}"}
            ).raise_for_status()
    return {"publish_id": data["publish_id"]}
