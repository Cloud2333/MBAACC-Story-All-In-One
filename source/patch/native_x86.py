"""Optional x86 emulator for native format and playback checks."""
import os
from pathlib import Path
import sys

try:
    import unicorn
except ImportError:
    unicorn_dir = os.environ.get("MBAACC_UNICORN_DIR")
    if not unicorn_dir:
        raise
    path = str(Path(unicorn_dir))
    if path not in sys.path:
        sys.path.insert(0, path)
    import unicorn

__all__ = ["unicorn"]
