"""All settings come from environment variables (GitHub Actions secrets/vars)."""
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "out"
STATE_FILE = ROOT / "state" / "history.json"


def env(name: str, default: str = "") -> str:
    return (os.environ.get(name) or "").strip() or default  # unset or empty -> default


# "free" = Wikipedia facts, no AI, costs nothing. "claude" = Claude writes + fact-checks (paid API).
SCRIPT_MODE = env("SCRIPT_MODE", "free")
MODEL = env("CLAUDE_MODEL", "claude-opus-5-5")
VIDEOS_PER_RUN = int(env("VIDEOS_PER_RUN", "1"))
LANGUAGE = env("LANGUAGE", "English")
TRENDS_GEO = env("TRENDS_GEO", "US")
VOICE = env("TTS_VOICE", "en-US-AndrewMultilingualNeural")
TTS_RATE = env("TTS_RATE", "+8%")
# Comma-separated list: youtube,tiktok,instagram,facebook
PLATFORMS = [p.strip() for p in env("PLATFORMS", "youtube").split(",") if p.strip()]
# YouTube privacy for new uploads: public | unlisted | private
YT_PRIVACY = env("YT_PRIVACY", "public")

PEXELS_API_KEY = env("PEXELS_API_KEY")
YT_CLIENT_ID = env("YT_CLIENT_ID")
YT_CLIENT_SECRET = env("YT_CLIENT_SECRET")
YT_REFRESH_TOKEN = env("YT_REFRESH_TOKEN")
TIKTOK_CLIENT_KEY = env("TIKTOK_CLIENT_KEY")
TIKTOK_CLIENT_SECRET = env("TIKTOK_CLIENT_SECRET")
TIKTOK_REFRESH_TOKEN = env("TIKTOK_REFRESH_TOKEN")
TIKTOK_PRIVACY = env("TIKTOK_PRIVACY", "SELF_ONLY")  # unaudited apps may only post SELF_ONLY
META_PAGE_TOKEN = env("META_PAGE_TOKEN")  # long-lived Page token; also works for the linked IG account
GRAPH_VERSION = env("GRAPH_VERSION", "v21.0")
IG_USER_ID = env("IG_USER_ID")
FB_PAGE_ID = env("FB_PAGE_ID")

WIDTH, HEIGHT, FPS = 1080, 1920, 30
