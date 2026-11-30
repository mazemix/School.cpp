"""Run ONCE on your own computer to get TIKTOK_REFRESH_TOKEN (valid ~365 days).

1. developers.tiktok.com -> create an app -> add products "Login Kit" and "Content Posting API"
   (enable Direct Post) -> scopes user.info.basic, video.publish -> add redirect URI
   http://localhost:8765/callback.
2. TIKTOK_CLIENT_KEY=... TIKTOK_CLIENT_SECRET=... python get_tiktok_token.py
3. Log in with the TikTok account, approve, copy the printed refresh token into GitHub secrets.
"""
import http.server
import os
import secrets
import urllib.parse
import webbrowser

import requests

KEY, SECRET = os.environ["TIKTOK_CLIENT_KEY"], os.environ["TIKTOK_CLIENT_SECRET"]
REDIRECT = "http://localhost:8765/callback"
state = secrets.token_urlsafe(16)
url = "https://www.tiktok.com/v2/auth/authorize/?" + urllib.parse.urlencode({
    "client_key": KEY, "scope": "user.info.basic,video.publish", "response_type": "code",
    "redirect_uri": REDIRECT, "state": state})
code = {}


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
        if q.get("state", [""])[0] == state:
            code["v"] = q.get("code", [""])[0]
        self.send_response(200); self.end_headers()
        self.wfile.write(b"Done - you can close this tab.")


print("Opening:", url)
webbrowser.open(url)
http.server.HTTPServer(("localhost", 8765), Handler).handle_request()
r = requests.post("https://open.tiktokapis.com/v2/oauth/token/", data={
    "client_key": KEY, "client_secret": SECRET, "code": code["v"],
    "grant_type": "authorization_code", "redirect_uri": REDIRECT})
r.raise_for_status()
print("TIKTOK_REFRESH_TOKEN =", r.json()["refresh_token"])
