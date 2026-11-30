"""Free script writer: no AI, no API key. Facts come from Wikipedia's daily featured feed.

Candidates are "On this day" events (timely) and today's most-read articles (trending).
Text is adapted from Wikipedia under CC BY-SA 4.0, so every description carries attribution."""
import random
import re
from datetime import date

import requests

from .script import Line, Script

UA = {"User-Agent": "shorts-bot/1.0 (facts channel automation)"}
DARK = re.compile(r"\b(kill\w*|murder\w*|shoot\w*|shot|massacre|died|death|dead|suicide|rape\w*|"
                  r"assault\w*|terror\w*|bomb\w*|war|wars|attack\w*|crash\w*|disaster|genocide|"
                  r"abuse\w*|executed|execution|victims?|porn\w*|sex\w*)\b", re.I)
STOP = set("""a an the and or but of in on at to for from by with as is was were are be been being this that
these those it its into than then there their they he she his her him we you your our over under about after
before during between also which who whom whose what when where why how not no only one two three first new
most more many some such can could would should has have had do did does known called became become made
""".split())
CLOSERS = ["Now you know.", "Remember that one.", "Wild, right?", "History is stranger than fiction."]


def _feed() -> dict:
    d = date.today()
    r = requests.get(f"https://en.wikipedia.org/api/rest_v1/feed/featured/{d:%Y/%m/%d}", headers=UA, timeout=20)
    r.raise_for_status()
    return r.json()


def _sentences(text: str) -> list[str]:
    text = re.sub(r"\s*\([^)]*\)", "", text)  # drop parentheticals: pronunciations, dates of birth
    parts = re.split(r"(?<=[.!?])\s+(?=[A-Z])", text.strip())
    return [p.strip() for p in parts if len(p.split()) >= 4]


GENERIC = set("because everyone looking people know today here what thing things time times part used using "
              "include includes including several various other another known later early year years".split())


def _broll(sentence: str, topic: str) -> str:
    """Stock-footage query: the topic plus the most specific word of the sentence."""
    base = re.sub(r"\s*\(.*?\)", "", topic).lower()
    words = [w.lower() for w in re.findall(r"[A-Za-z]+", sentence)
             if w.lower() not in STOP | GENERIC and len(w) > 4 and w.lower() not in base]
    words.sort(key=len, reverse=True)
    return f"{base} {words[0]}" if words else base


def candidates(feed: dict) -> list[dict]:
    out = []
    for ev in feed.get("onthisday", []):
        pages = [p for p in ev.get("pages", []) if p.get("extract")]
        if not pages or DARK.search(ev.get("text", "")):
            continue
        page = max(pages, key=lambda p: len(p["extract"]))
        out.append({"kind": "onthisday", "year": ev.get("year"), "event": ev["text"], "page": page})
    for p in feed.get("mostread", {}).get("articles", [])[:25]:
        if p.get("extract") and not p["title"].startswith(("Main_Page", "Special:", "Wikipedia:")):
            out.append({"kind": "mostread", "page": p})
    good = []
    for c in out:
        ex = c["page"]["extract"]
        if DARK.search(ex) or len(_sentences(ex)) < 2:
            continue
        good.append(c)
    return good


def _build(c: dict) -> Script:
    page = c["page"]
    title = page.get("normalizedtitle") or page["titles"]["normalized"]
    url = page.get("content_urls", {}).get("desktop", {}).get("page",
          f"https://en.wikipedia.org/wiki/{page['title']}")
    facts = _sentences(page["extract"])
    nice = re.sub(r"\s*\(.*?\)", "", title)  # "Monopoly (game)" -> "Monopoly"
    if c["kind"] == "onthisday":
        event = c["event"].rstrip(".")
        hook = f"On this day in {c['year']}, {event[0].lower() + event[1:]}."
        yt_title = f"On this day in {c['year']}: {nice}"
        tag = "onthisday"
    else:
        hook = f"Everyone is looking up {nice} today. Here's what most people don't know."
        yt_title = f"Why everyone is talking about {nice}"
        tag = "trending"
    body, words = [], len(hook.split())
    for s in facts:
        if words + len(s.split()) > 140:
            break
        body.append(s)
        words += len(s.split())
    texts = [hook, *body, random.choice(CLOSERS)]
    lines = [Line(text=t, broll=_broll(t, title) if 0 < i < len(texts) - 1 else re.sub(r"\s*\(.*?\)", "", title).lower())
             for i, t in enumerate(texts)]
    name_tag = re.sub(r"[^A-Za-z0-9]", "", title)[:30]
    return Script(
        topic=title, source=f"wikipedia_{c['kind']}", title=yt_title[:95], lines=lines,
        description=(f"{hook}\n\nText adapted from the Wikipedia article \"{title}\" ({url}), "
                     "licensed CC BY-SA 4.0."),
        hashtags=["shorts", "facts", "didyouknow", tag] + ([name_tag] if name_tag else []),
        sources=[url],
    )


def write(used: list[str]) -> Script:
    used_l = {u.lower() for u in used}
    cands = [c for c in candidates(_feed())
             if (c["page"].get("normalizedtitle") or c["page"]["titles"]["normalized"]).lower() not in used_l]
    if not cands:
        raise RuntimeError("No fresh Wikipedia topic today")
    # favour On-this-day (dated, evergreen) and long, fact-rich extracts
    cands.sort(key=lambda c: (c["kind"] != "onthisday", -len(c["page"]["extract"])))
    return _build(random.choice(cands[:5]))
