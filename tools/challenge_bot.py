#!/usr/bin/env python3
"""
Challenge any Bot or Player on Lichess from your Bot Account.
Usage:
  python3 tools/challenge_bot.py --opponent maia1 --clock 180+2
  python3 tools/challenge_bot.py --opponent maia5 --clock 60+1 --rated
"""

import os
import sys
import json
import argparse
from urllib import request, error


def main():
    parser = argparse.ArgumentParser(description="Challenge another bot or player on Lichess")
    parser.add_argument("--opponent", default="maia1",
                        help="Username of opponent to challenge (e.g. maia1, maia5, maia9)")
    parser.add_argument("--clock", default="180+2",
                        help="Time control: <limit_seconds>+<increment_seconds> (e.g. 180+2, 60+1, 300+3)")
    parser.add_argument("--rated", action="store_true", default=False,
                        help="Rated game (default: False/Casual for maximum bot acceptance; pass --rated for rated)")
    parser.add_argument("--token", default="",
                        help="Lichess token (or use LICHESS_TOKEN env var)")
    args = parser.parse_args()

    token = args.token or os.environ.get("LICHESS_TOKEN", "")
    if not token:
        print("Error: Missing Lichess token. Please export LICHESS_TOKEN or provide via --token.")
        sys.exit(1)

    parts = args.clock.split("+")
    limit = int(parts[0]) if len(parts) >= 1 else 180
    inc = int(parts[1]) if len(parts) >= 2 else 2

    url = f"https://lichess.org/api/challenge/{args.opponent}"
    from urllib import parse
    form_data = {
        "rated": "true" if args.rated else "false",
        "clock.limit": limit,
        "clock.increment": inc,
        "color": "random"
    }
    payload = parse.urlencode(form_data).encode("utf-8")

    headers = {
        "Authorization": f"Bearer {token}",
        "Content-Type": "application/x-www-form-urlencoded",
        "User-Agent": "ChessBot-ChallengeTool/1.0.0"
    }

    req = request.Request(url, data=payload, headers=headers, method="POST")

    try:
        with request.urlopen(req, timeout=10) as resp:
            data = json.loads(resp.read().decode("utf-8"))
            challenge = data.get("challenge", data)
            cid = challenge.get("id") or data.get("id")
            curl = challenge.get("url") or data.get("url")
            print("=" * 60)
            print(f"Challenge sent successfully to @{args.opponent}!")
            print(f"Challenge ID: {cid}")
            print(f"Game URL    : {curl}")
            print("=" * 60)
            print("Your running ./deployment/launch.sh will automatically start playing once the opponent accepts!")
    except error.HTTPError as e:
        err_msg = e.read().decode("utf-8", errors="ignore")
        print(f"Error sending challenge (HTTP {e.code}): {err_msg}")


if __name__ == "__main__":
    main()
