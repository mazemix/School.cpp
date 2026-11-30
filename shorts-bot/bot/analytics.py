"""Feedback loop: refresh YouTube stats and summarise what works, for the next script prompt."""
from .uploaders import youtube


def refresh(state: dict) -> None:
    if not youtube.enabled():
        return
    ids = {v["uploads"]["youtube"]["id"]: v for v in state["videos"]
           if v.get("uploads", {}).get("youtube", {}).get("id")}
    if not ids:
        return
    try:
        for vid, s in youtube.stats(list(ids)).items():
            ids[vid]["stats"]["youtube"] = s
    except Exception as e:
        print(f"[analytics] stats refresh failed: {e}")


def insights(state: dict, k: int = 5) -> str:
    rated = [v for v in state["videos"] if v.get("stats", {}).get("youtube")]
    if len(rated) < 4:
        return ""
    rated.sort(key=lambda v: v["stats"]["youtube"]["viewCount"], reverse=True)
    fmt = lambda v: f'- "{v["title"]}" ({v["source"]}): {v["stats"]["youtube"]["viewCount"]} views'
    return ("Best performers:\n" + "\n".join(fmt(v) for v in rated[:k]) +
            "\nWorst performers:\n" + "\n".join(fmt(v) for v in rated[-k:]) +
            "\nLean toward the topic types and title styles of the best performers.")
