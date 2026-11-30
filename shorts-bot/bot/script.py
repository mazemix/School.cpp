"""Ask Claude to pick a trending topic, fact-check it on the web, and write the Short."""
import json

import anthropic
from pydantic import BaseModel, Field

from . import config


class Line(BaseModel):
    text: str = Field(description="One spoken sentence of narration.")
    broll: str = Field(description="2-4 word English stock-footage search query that fits this sentence visually.")


class Script(BaseModel):
    topic: str
    source: str = Field(description="Which candidate source the topic came from, e.g. google_trends.")
    title: str = Field(description="Under 70 characters, curiosity-driven, no clickbait lies.")
    lines: list[Line] = Field(description="Hook first. 6-10 lines, 110-150 words total (~40-55 s).")
    description: str
    hashtags: list[str] = Field(description="3-6 hashtags without '#'. Include 'shorts'.")
    sources: list[str] = Field(description="URLs used to verify the facts.")

    @property
    def narration(self) -> str:
        return " ".join(l.text for l in self.lines)


SYSTEM = """You write scripts for a faceless YouTube Shorts / TikTok / Reels channel about surprising facts ("did you know").

Pick ONE candidate topic that (a) is trending now, (b) has a genuinely surprising, verifiable fact angle, \
(c) is safe for advertisers and not about a tragedy, a death, a crime or a living private person, \
(d) is not on the list of topics already covered. Use web search to verify every fact you state; \
leave out anything you cannot confirm. Write for the ear: short sentences, concrete numbers, no filler. \
Line 1 is the hook and must make the viewer need the answer in under 2 seconds. \
End with a punchy last line that loops back to the hook. No calls to like or subscribe."""


def write(candidates: list[dict], used: list[str], insights: str) -> Script:
    client = anthropic.Anthropic()
    prompt = (
        f"Language of narration: {config.LANGUAGE}\n\n"
        f"Candidates (JSON):\n{json.dumps(candidates[:80], ensure_ascii=False)}\n\n"
        f"Already covered, do not repeat:\n{json.dumps(used, ensure_ascii=False)}\n\n"
        f"What has performed well on this channel so far:\n{insights or 'No data yet.'}"
    )
    messages = [{"role": "user", "content": prompt}]
    for _ in range(5):  # server-side web search may pause a long turn
        resp = client.beta.messages.parse(
            model=config.MODEL,
            max_tokens=16000,
            system=SYSTEM,
            messages=messages,
            tools=[{"type": "web_search_20260209", "name": "web_search", "max_uses": 6}],
            output_config={"effort": "medium"},
            output_format=Script,
            betas=["server-side-fallback-2026-07-01"],
            fallbacks="default",
        )
        if resp.stop_reason == "pause_turn":
            messages.append({"role": "assistant", "content": resp.content})
            continue
        if resp.stop_reason == "refusal":
            raise RuntimeError(f"Claude declined: {resp.stop_details}")
        if resp.parsed_output is None:
            raise RuntimeError(f"No script returned (stop_reason={resp.stop_reason})")
        return resp.parsed_output
    raise RuntimeError("Script generation did not finish")
