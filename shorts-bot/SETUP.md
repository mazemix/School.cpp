# shorts-bot — setup

Faceless "did you know" Shorts, made and posted automatically every day.

```
FREE mode (default): Wikipedia "On this day" + today's most-read articles -> script   (script_free.py)
PAID mode (optional, SCRIPT_MODE=claude): trends -> Claude fact-checks + writes       (script.py)
        -> Edge neural voice with word timings          (voice.py)
        -> Pexels vertical B-roll, one clip per line    (footage.py)
        -> ffmpeg: 1080x1920, word-highlight captions   (render.py)
        -> YouTube / TikTok / Instagram / Facebook      (uploaders/)
        -> history.json + YouTube view counts fed back into the next prompt (analytics.py)
```

Runs on GitHub Actions (`.github/workflows/shorts-bot.yml`), daily at 14:17 UTC. Every run also
saves the video and script as a downloadable artifact, so you can watch from any device in the
Actions tab.

## Cost

Everything runs free by default: GitHub Actions (free minutes), Wikipedia, Edge voice, Pexels,
and the YouTube/TikTok/Meta APIs. Scripts are adapted from Wikipedia (CC BY-SA 4.0, credited in
every description). Optional upgrade: set variable `SCRIPT_MODE=claude` and secret
`ANTHROPIC_API_KEY` (paid API credits, roughly $0.20–0.40 per video) for Claude-written,
web-fact-checked scripts on any trending topic.

## 1. Minimum to get videos (dry run, no posting)

Repo **Settings → Secrets and variables → Actions → New repository secret**
(direct link: https://github.com/mazemix/School.cpp/settings/secrets/actions/new):

| Secret | Where |
|---|---|
| `PEXELS_API_KEY` | pexels.com/api (free). Without it you get plain coloured backgrounds. |

Then **Actions → shorts-bot → Run workflow**, tick *dry run*. Download the artifact and check it.

## 2. YouTube

1. Create the channel (a Brand account is fine).
2. Follow the docstring in `scripts/get_youtube_token.py` (Google Cloud project, enable YouTube Data
   API v3, Desktop OAuth client, **publish** the consent screen so the token doesn't expire in 7 days).
3. Run it on your computer, add `YT_CLIENT_ID`, `YT_CLIENT_SECRET`, `YT_REFRESH_TOKEN` as secrets.
4. Optional variable `YT_PRIVACY` = `unlisted` for the first few days to check quality.

Quota: an upload costs 1,600 of the default 10,000 daily units, so up to ~5 videos/day.

## 3. TikTok (optional)

1. developers.tiktok.com → app with Login Kit + Content Posting API (Direct Post), scopes
   `user.info.basic,video.publish`.
2. Run `scripts/get_tiktok_token.py`, add `TIKTOK_CLIENT_KEY`, `TIKTOK_CLIENT_SECRET`,
   `TIKTOK_REFRESH_TOKEN`.
3. Until TikTok audits your app, posts are **private only** (`TIKTOK_PRIVACY=SELF_ONLY`). Apply for
   the audit in the developer portal; afterwards set variable `TIKTOK_PRIVACY=PUBLIC_TO_EVERYONE`.

## 4. Instagram + Facebook Reels (optional)

1. Instagram account switched to **Professional (Creator/Business)** and linked to a Facebook Page.
2. developers.facebook.com → app → permissions `instagram_basic`, `instagram_content_publish`,
   `pages_show_list`, `pages_read_engagement`, `pages_manage_posts`.
3. Graph API Explorer → get a user token with those → exchange for a long-lived token → `GET /me/accounts`
   → copy the Page's `access_token` (never expires) → secret `META_PAGE_TOKEN`.
4. Variables: `FB_PAGE_ID` (from `/me/accounts`), `IG_USER_ID` (`GET /{page-id}?fields=instagram_business_account`).

## 5. Turn platforms on

Repository **variable** `PLATFORMS`, e.g. `youtube,tiktok,instagram,facebook`.
Platforms without credentials are skipped, not failed. Other variables: `VIDEOS_PER_RUN` (default 1),
`LANGUAGE`, `TTS_VOICE` (any `edge-tts --list-voices` name), `TRENDS_GEO` is in `bot/config.py`.

**Scheduled runs only fire from the default branch** — merge this branch into `main` for the daily cron.

## Run locally

```bash
cd shorts-bot && pip install -r requirements.txt   # plus ffmpeg
ANTHROPIC_API_KEY=... PEXELS_API_KEY=... python -m bot.main --dry-run
```

## Notes / rules of the road

- YouTube monetisation reviews "reused/repetitive content": the scripts are original and
  fact-checked, but watch retention in YouTube Studio and adjust; one good video a day beats five weak ones.
- Uploads are flagged as AI-assisted (`containsSyntheticMedia`, TikTok `is_aigc`).
- Pexels footage is free for commercial use; no attribution needed, sources are listed in the description.

## Roadmap

- [x] Trends → script → voice → footage → render → YouTube
- [x] TikTok Content Posting API, Instagram + Facebook Reels
- [x] Analytics loop (YouTube views → prompt)
- [x] Free, no-AI script mode from Wikipedia
- [ ] Pull TikTok/IG stats into the loop too
- [ ] Background music bed (royalty-free) under the voice
- [ ] A/B two titles per topic
