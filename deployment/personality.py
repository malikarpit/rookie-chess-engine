#!/usr/bin/env python3
"""
personality.py — Rookie Dynamic In-Game Personality & Chat System

Provides contextual sportsmanship, automated greetings, post-game farewells,
and tactical commentary based on search evaluation swings for Rookie.
"""

import random
import time
import logging

logger = logging.getLogger("RookiePersonality")


class RookiePersonality:
    """Manages conversational dialogue and tactical reactions for Rookie."""

    GREETINGS = [
        "Hello! I am Rookie, an adversarial engine. May the best moves win! ♟️",
        "Hi! Good luck and have a great game! Let's play some sharp chess. ♟️",
        "Greetings! Rookie ready for the match. Let's see what the board brings! ♟️",
        "Hello! Excited for this game. Have fun! ♟️",
    ]

    FAREWELLS_WIN = [
        "Good game! Thank you for the match. Well played!",
        "Thanks for the game! That was a sharp and tense battle.",
        "Good game! Always appreciate a great tactical struggle.",
    ]

    FAREWELLS_LOSS = [
        "Outstanding game! Beautifully played — you completely outmaneuvered me.",
        "Well played! You found some very sharp refutations there. Thanks for the match!",
        "Great victory! Truly well played.",
    ]

    FAREWELLS_DRAW = [
        "A hard-fought draw! Both sides held strong. Well played!",
        "Peace on the board! Excellent defensive resourcefulness from both sides. Good game!",
    ]

    TACTICAL_SURGE_COMMENTS = [
        "Found a compelling tactical pathway here! 🎯",
        "The board is opening up — interesting tactics in this position.",
        "Calculating through a sharp tactical continuation. ⚔️",
        "The position demands precision here!",
    ]

    PRESSURE_DEFENSIVE_COMMENTS = [
        "A sharp test! Digging deep into the search tree for defensive resources. 🛡️",
        "Tight position — looking for active counterplay.",
        "High pressure on the board! Calculating the critical defensive line. ♟️",
    ]

    def __init__(self, bot_name: str = "Rookie", bot_version: str = "1.0.0-tournament"):
        self.bot_name = bot_name
        self.bot_version = bot_version
        self.last_comment_ply = -99
        self.comment_count = 0
        self.max_comments_per_game = 3  # Anti-spam guard: max in-game comments
        self.min_ply_between_comments = 12  # At least 12 plies between comments

    def get_greeting(self, opponent_name: str = "") -> str:
        """Returns a polite, energetic opening greeting."""
        greeting = random.choice(self.GREETINGS)
        if opponent_name and opponent_name != "Unknown":
            return f"Hello @{opponent_name}! I am {self.bot_name}, a C++20 chess engine (~2470 Elo). Good luck! ♟️"
        return greeting

    def get_farewell(self, game_status: str, winner_color: str, my_color: str) -> str:
        """Returns a gracious post-game farewell depending on match outcome."""
        if game_status == "draw":
            return random.choice(self.FAREWELLS_DRAW)
        elif winner_color == my_color:
            return random.choice(self.FAREWELLS_WIN)
        else:
            return random.choice(self.FAREWELLS_LOSS)

    def evaluate_move_reaction(self, ply: int, score_cp: int, prev_score_cp: int) -> str | None:
        """
        Generates contextual in-game commentary when significant evaluation
        shifts occur, with strict anti-spam limits.
        """
        # Respect anti-spam limits
        if self.comment_count >= self.max_comments_per_game:
            return None
        if ply - self.last_comment_ply < self.min_ply_between_comments:
            return None
        if ply < 10:
            return None  # Let the opening unfold quietly

        delta = score_cp - prev_score_cp

        # Favorable tactical surge (score gained >= +180 cp and absolute score >= +150 cp)
        if delta >= 180 and score_cp >= 150:
            self.last_comment_ply = ply
            self.comment_count += 1
            return random.choice(self.TACTICAL_SURGE_COMMENTS)

        # Defensive pressure (score dropped <= -180 cp and absolute score <= -150 cp)
        if delta <= -180 and score_cp <= -150:
            self.last_comment_ply = ply
            self.comment_count += 1
            return random.choice(self.PRESSURE_DEFENSIVE_COMMENTS)

        return None

    def handle_command(self, cmd: str, current_eval_info: str = "") -> str | None:
        """Handles spectator or opponent chat commands (!help, !name, !eval)."""
        cmd_clean = cmd.strip().lower()

        if cmd_clean in ("!help", "!commands"):
            return "Commands: !name (engine info), !eval (current search evaluation), !help"

        if cmd_clean == "!name":
            return f"{self.bot_name} v{self.bot_version} (C++20 Adversarial Search Engine, ~2470 Elo)"

        if cmd_clean == "!eval":
            if current_eval_info:
                return f"[Rookie Eval]: {current_eval_info}"
            return "Evaluation will be updated on the next move."

        return None
