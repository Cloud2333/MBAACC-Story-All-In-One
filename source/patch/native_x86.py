"""Optional x86 emulator for native format and playback checks."""
import os
from pathlib import Path
import sys

try:
    import unicorn
except ImportError:
    sys.path.insert(0, str(Path(os.environ["TEMP"]) / "MBAACC-CN-dev/unicorn-packages"))
    import unicorn

__all__ = ["unicorn"]
