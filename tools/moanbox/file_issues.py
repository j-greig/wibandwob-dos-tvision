#!/usr/bin/env python3
"""Turn the moan box's public moans into GitHub issues, and tell the box which are closed (docs/moan-box.md).

Run by .github/workflows/moan-box.yml. It holds the job's own token, which can write issues here and nothing else, and
shows the box a token that GitHub signs for this job. Nothing in a moan is run, opened or given to a model here.
"""
import json
import os
import re
import urllib.error
import urllib.parse
import urllib.request

SITE = os.environ.get("MOAN_BOX", "https://moans.wibandwob.com")
API = os.environ.get("GITHUB_API_URL", "https://api.github.com")
REPO = os.environ["GITHUB_REPOSITORY"]
LABEL = "moan box"
MARK = re.compile(r"<!-- moan-box (M-[A-Z0-9]{5}) -->\s*$")


def call(url, token, body=None, method=None):
    req = urllib.request.Request(url, method=method, data=None if body is None else json.dumps(body).encode(), headers={
        "authorization": f"Bearer {token}", "content-type": "application/json", "accept": "application/json", "user-agent": "wibwob-moan-box"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def main():
    signed = call(os.environ["ACTIONS_ID_TOKEN_REQUEST_URL"] + "&audience=" + urllib.parse.quote(SITE, safe=""),
                  os.environ["ACTIONS_ID_TOKEN_REQUEST_TOKEN"])["value"]
    gh = os.environ["GITHUB_TOKEN"]
    issues = f"{API}/repos/{REPO}/issues"
    out = call(f"{SITE}/api/desk/outbox", signed)

    there, page = [], 1
    while True:
        got = call(f"{issues}?state=all&labels={urllib.parse.quote(LABEL)}&per_page=100&page={page}", gh)
        there += got
        if len(got) < 100:
            break
        page += 1
    # Only issues this job wrote: anybody may type the mark into an issue of their own.
    ours = {m[1]: i for i in there if i["user"]["login"] == "github-actions[bot]" and (m := MARK.search(i.get("body") or ""))}

    filed, dropped = [], []
    for moan in out["file"]:
        issue = ours.get(moan["ref"]) or call(issues, gh, {k: moan[k] for k in ("title", "body", "labels")})
        ours[moan["ref"]] = issue
        filed.append({"ref": moan["ref"], "issue": issue["number"]})
        # Told one by one, so a later failure does not make a second issue.
        call(f"{SITE}/api/desk/filed", signed, {"filed": filed[-1:]})
    for moan in out["drop"]:
        try:
            call(f"{issues}/{moan['issue']}", gh, {"title": "Taken back by whoever left it", "state": "closed", "state_reason": "not_planned",
                                                  "body": "Whoever left this in the moan box took it back."}, "PATCH")
        except urllib.error.HTTPError as e:
            if e.code not in (404, 410):        # somebody deleted the issue: nothing is left to empty
                raise
        dropped.append(moan["ref"])
    states = [{"issue": i["number"], "state": i["state"], "reason": i.get("state_reason")} for i in ours.values()]
    call(f"{SITE}/api/desk/filed", signed, {"dropped": dropped, "states": states})
    print(f"{len(filed)} filed, {len(dropped)} taken back, {len(states)} known")


if __name__ == "__main__":
    main()
