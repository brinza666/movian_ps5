#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared test-title contract for CI, the native build and deploy checks."""
import json
from pathlib import Path
import re
import sys


def validate(meta):
    if (not isinstance(meta, dict) or meta.get("titleId") != "PPSA99456" or
            not isinstance(meta.get("contentId"), str) or
            not re.fullmatch(r"[A-Z]{2}\d{4}-PPSA99456_00-[A-Z0-9]{16}", meta.get("contentId", ""))):
        raise ValueError("Expected PPSA99456 and its matching content ID")
    pair = meta.get("applicationCategoryType"), meta.get("contentBadgeType")
    if pair != (0, 1) or any(type(value) is not int for value in pair):
        raise ValueError("PPSA99456 requires game category 0 and badge 1")
    game = meta.get("gameIntent")
    intents = game.get("permittedIntents") if isinstance(game, dict) else None
    if not isinstance(intents, list) or not any(
            isinstance(item, dict) and item.get("intentType") == "launchActivity" for item in intents):
        raise ValueError("PPSA99456 requires launchActivity")
    version = meta.get("contentVersion")
    if not isinstance(version, str) or not re.fullmatch(r"[0-9]{2}\.[0-9]{3}\.[0-9]{3}", version):
        raise ValueError("Invalid contentVersion")
    return meta["titleId"], meta["contentVersion"]


if __name__ == "__main__":
    try:
        print(*validate(json.loads(Path(sys.argv[1]).read_text())))
    except (ValueError, KeyError, TypeError, AttributeError) as exc:
        sys.exit(f"Invalid game metadata. {exc}")
