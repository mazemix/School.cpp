"""Tiny JSON store of everything posted, used for de-duplication and the analytics loop."""
import json
from datetime import datetime, timezone

from .config import STATE_FILE


def load() -> dict:
    if STATE_FILE.exists():
        return json.loads(STATE_FILE.read_text())
    return {"videos": []}


def save(state: dict) -> None:
    STATE_FILE.parent.mkdir(parents=True, exist_ok=True)
    STATE_FILE.write_text(json.dumps(state, indent=2, ensure_ascii=False) + "\n")


def used_topics(state: dict, last_n: int = 300) -> list[str]:
    return [v["topic"] for v in state["videos"][-last_n:]]


def record(state: dict, script, uploads: dict) -> None:
    state["videos"].append({
        "date": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "topic": script.topic,
        "title": script.title,
        "source": script.source,
        "uploads": uploads,  # {"youtube": {"id": ...}, "tiktok": {...}, ...}
        "stats": {},
    })
