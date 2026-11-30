"""Collect trending candidate topics from free, key-less sources."""
import xml.etree.ElementTree as ET
from datetime import date, timedelta

import requests

UA = {"User-Agent": "shorts-bot/1.0 (facts channel automation)"}


def google_trends(geo: str) -> list[dict]:
    r = requests.get(f"https://trends.google.com/trending/rss?geo={geo}", headers=UA, timeout=20)
    r.raise_for_status()
    root = ET.fromstring(r.content)
    ns = {"ht": "https://trends.google.com/trending/rss"}
    out = []
    for item in root.iter("item"):
        title = item.findtext("title") or ""
        news = [n.findtext("ht:news_item_title", default="", namespaces=ns)
                for n in item.findall("ht:news_item", ns)]
        out.append({"source": "google_trends", "topic": title,
                    "context": " | ".join(n for n in news if n)[:400]})
    return out


def wikipedia_most_read() -> list[dict]:
    d = date.today() - timedelta(days=1)
    url = f"https://en.wikipedia.org/api/rest_v1/feed/featured/{d:%Y/%m/%d}"
    r = requests.get(url, headers=UA, timeout=20)
    r.raise_for_status()
    arts = r.json().get("mostread", {}).get("articles", [])
    skip = ("Main_Page", "Special:", "Wikipedia:", "Portal:")
    return [{"source": "wikipedia", "topic": a.get("normalizedtitle", a["title"]),
             "context": a.get("extract", "")[:400]}
            for a in arts[:30] if not a["title"].startswith(skip)]


def reddit_til() -> list[dict]:
    r = requests.get("https://www.reddit.com/r/todayilearned/top.json?t=day&limit=25",
                     headers=UA, timeout=20)
    r.raise_for_status()
    return [{"source": "reddit_til", "topic": c["data"]["title"].removeprefix("TIL").strip(" :-"),
             "context": c["data"].get("url", "")}
            for c in r.json()["data"]["children"]]


def collect(geo: str) -> list[dict]:
    candidates = []
    for fn in (lambda: google_trends(geo), wikipedia_most_read, reddit_til):
        try:
            candidates += fn()
        except Exception as e:  # one dead source must not kill the run
            print(f"[trends] source failed: {e}")
    print(f"[trends] {len(candidates)} candidates")
    return candidates
