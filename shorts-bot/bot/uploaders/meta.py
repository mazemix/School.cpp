"""Instagram Reels + Facebook Page Reels via the Graph API resumable upload (no public URL needed)."""
import os
import time

import requests

from .. import config


def _graph(path: str) -> str:
    return f"https://graph.facebook.com/{config.GRAPH_VERSION}/{path}"


def _caption(script) -> str:
    return f"{script.title}\n\n{script.description}\n\n" + " ".join("#" + h.lstrip("#") for h in script.hashtags)


def _rupload(url: str, path) -> None:
    with open(path, "rb") as f:
        requests.post(url, data=f, timeout=600, headers={
            "Authorization": f"OAuth {config.META_PAGE_TOKEN}",
            "offset": "0", "file_size": str(os.path.getsize(path))}).raise_for_status()


def instagram_enabled() -> bool:
    return bool(config.META_PAGE_TOKEN and config.IG_USER_ID)


def facebook_enabled() -> bool:
    return bool(config.META_PAGE_TOKEN and config.FB_PAGE_ID)


def upload_instagram(path, script) -> dict:
    tok = {"access_token": config.META_PAGE_TOKEN}
    r = requests.post(_graph(f"{config.IG_USER_ID}/media"), timeout=30, params={
        **tok, "media_type": "REELS", "upload_type": "resumable",
        "caption": _caption(script)[:2200], "share_to_feed": "true"})
    r.raise_for_status()
    container = r.json()["id"]
    _rupload(r.json()["uri"], path)
    for _ in range(60):  # IG transcodes before it can be published
        s = requests.get(_graph(container), params={**tok, "fields": "status_code"}, timeout=30).json()
        if s.get("status_code") == "FINISHED":
            break
        if s.get("status_code") == "ERROR":
            raise RuntimeError(f"Instagram processing failed: {s}")
        time.sleep(10)
    p = requests.post(_graph(f"{config.IG_USER_ID}/media_publish"), timeout=30,
                      params={**tok, "creation_id": container})
    p.raise_for_status()
    return {"id": p.json()["id"]}


def upload_facebook(path, script) -> dict:
    tok = {"access_token": config.META_PAGE_TOKEN}
    url = _graph(f"{config.FB_PAGE_ID}/video_reels")
    r = requests.post(url, params={**tok, "upload_phase": "start"}, timeout=30)
    r.raise_for_status()
    vid = r.json()["video_id"]
    _rupload(r.json()["upload_url"], path)
    requests.post(url, timeout=60, params={**tok, "upload_phase": "finish", "video_id": vid,
                                           "video_state": "PUBLISHED",
                                           "description": _caption(script)}).raise_for_status()
    return {"id": vid}
