"""Run ONCE on your own computer to get YT_REFRESH_TOKEN.

1. Google Cloud Console -> enable "YouTube Data API v3" -> OAuth consent screen (External, add yourself
   as test user, then Publish so the token does not expire after 7 days) -> Credentials ->
   Create OAuth client ID -> "Desktop app" -> download JSON as client_secret.json next to this file.
2. pip install google-auth-oauthlib && python get_youtube_token.py
3. Log in with the Google account that owns the channel. Copy the three printed values into GitHub secrets.
"""
from google_auth_oauthlib.flow import InstalledAppFlow

SCOPES = ["https://www.googleapis.com/auth/youtube.upload",
          "https://www.googleapis.com/auth/youtube.readonly"]

flow = InstalledAppFlow.from_client_secrets_file("client_secret.json", SCOPES)
creds = flow.run_local_server(port=0, access_type="offline", prompt="consent")
print("YT_CLIENT_ID     =", creds.client_id)
print("YT_CLIENT_SECRET =", creds.client_secret)
print("YT_REFRESH_TOKEN =", creds.refresh_token)
