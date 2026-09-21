#!/usr/bin/env python3
"""
Rookie Analytics Engine — Zero-Strain Telemetry & Statistical Analytics.

Public API surface. Import AnalyticsEngine from this package:

    from analytics import AnalyticsEngine

    engine = AnalyticsEngine(config)
    engine.start()
    engine.record_move(...)
    engine.record_game_end(...)
    engine.stop()
"""

from analytics.telemetry import AnalyticsEngine

__all__ = ["AnalyticsEngine"]
