"""YouTube Data API v3 upload + stats (OAuth refresh token from scripts/get_youtube_token.py)."""
from google.oauth2.credentials import Credentials
from googleapiclient.discovery import build
from googleapiclient.http import MediaFileUpload

from .. import config

SCOPES = ["https://www.googleapis.com/auth/youtube.upload",
          "https://www.googleapis.com/auth/youtube.readonly"]


def enabled() -> bool:
    return bool(config.YT_CLIENT_ID and config.YT_CLIENT_SECRET and config.YT_REFRESH_TOKEN)


def _client():
    creds = Credentials(None, refresh_token=config.YT_REFRESH_TOKEN,
                        client_id=config.YT_CLIENT_ID, client_secret=config.YT_CLIENT_SECRET,
                        token_uri="https://oauth2.googleapis.com/token", scopes=SCOPES)
    return build("youtube", "v3", credentials=creds, cache_discovery=False)


def upload(path, script) -> dict:
    tags = [h.lstrip("#") for h in script.hashtags]
    body = {
        "snippet": {
            "title": script.title[:100],
            "description": f"{script.description}\n\n" + " ".join("#" + t for t in tags)
                           + "\n\nSources:\n" + "\n".join(script.sources),
            "tags": tags,
            "categoryId": "27",  # Education
        },
        "status": {"privacyStatus": config.YT_PRIVACY, "selfDeclaredMadeForKids": False,
                   "containsSyntheticMedia": True},
    }
    req = _client().videos().insert(part="snippet,status", body=body,
                                    media_body=MediaFileUpload(str(path), mimetype="video/mp4",
                                                               chunksize=-1, resumable=True))
    resp = None
    while resp is None:
        _, resp = req.next_chunk()
    return {"id": resp["id"], "url": f"https://youtube.com/shorts/{resp['id']}"}


def stats(video_ids: list[str]) -> dict[str, dict]:
    out, yt = {}, _client()
    for i in range(0, len(video_ids), 50):
        r = yt.videos().list(part="statistics", id=",".join(video_ids[i:i + 50])).execute()
        for item in r.get("items", []):
            s = item["statistics"]
            out[item["id"]] = {k: int(s.get(k, 0)) for k in ("viewCount", "likeCount", "commentCount")}
    return out
