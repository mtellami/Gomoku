#!/usr/bin/env python3
"""Run the N-puzzle solver from the command line."""

import sys

from src.cli import main


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print("\nInterrupted.", file=sys.stderr)
        raise SystemExit(130)
