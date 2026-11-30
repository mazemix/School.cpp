"""Text-to-speech with word timings (free Microsoft Edge voices)."""
import asyncio
from pathlib import Path

import edge_tts


async def _synth(text: str, voice: str, rate: str, mp3: Path) -> list[dict]:
    words = []
    comm = edge_tts.Communicate(text, voice, rate=rate, boundary="WordBoundary")
    with open(mp3, "wb") as f:
        async for chunk in comm.stream():
            if chunk["type"] == "audio":
                f.write(chunk["data"])
            elif chunk["type"] == "WordBoundary":
                start = chunk["offset"] / 1e7  # 100-ns units -> seconds
                words.append({"word": chunk["text"], "start": start,
                              "end": start + chunk["duration"] / 1e7})
    return words


def synthesize(text: str, voice: str, rate: str, mp3: Path) -> list[dict]:
    return asyncio.run(_synth(text, voice, rate, mp3))
