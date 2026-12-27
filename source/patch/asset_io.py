"""Project paths and file readers shared by builders and offline checks."""
import json
import os
import re
from pathlib import Path
from hashlib import sha256


SOURCE = Path(__file__).resolve().parents[1]
DATA = SOURCE / "data"
MOD = SOURCE.parent
STOCK_EXE = "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46"
_GAME_LEAF = Path("steamapps/common/MELTY BLOOD Actress Again Current Code")


def default_game_dir():
    """Locate the Steam MBAACC install via env var or Steam libraryfolders.vdf."""
    env = os.environ.get("MBAACC_GAME_DIR")
    if env:
        return Path(env)
    steam_roots = []
    try:
        import winreg
        for hive, subkey, name in (
            (winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"),
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"),
            (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Valve\Steam", "InstallPath"),
        ):
            try:
                with winreg.OpenKey(hive, subkey) as key:
                    val, _ = winreg.QueryValueEx(key, name)
                    if val:
                        steam_roots.append(Path(val))
            except OSError:
                pass
    except ImportError:
        pass
    default_steam = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Steam"
    steam_roots.append(default_steam)
    seen = set()
    for root in steam_roots:
        for base in [root]:
            vdf = base / "steamapps/libraryfolders.vdf"
            libs = [base]
            if vdf.is_file():
                try:
                    text = vdf.read_text(encoding="utf-8", errors="ignore")
                    for m in re.finditer(r'"path"\s+"([^"]+)"', text):
                        libs.append(Path(m.group(1).replace("\\\\", "\\")))
                except OSError:
                    pass
            for lib in libs:
                cand = lib / _GAME_LEAF
                key = str(cand).lower()
                if key in seen:
                    continue
                seen.add(key)
                if (cand / "MBAA.exe").is_file():
                    return cand
    return default_steam / _GAME_LEAF


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate key {key}")
        result[key] = value
    return result


def read_unique_json(path, encoding="utf-8", *, hashes=None):
    raw = path.read_bytes()
    if hashes is not None:
        hashes[path] = sha256_bytes(raw)
    try:
        return json.loads(raw.decode(encoding), object_pairs_hook=unique_pairs)
    except ValueError as exc:
        raise ValueError(f"{path}: {exc}") from exc


def sha256_bytes(raw):
    return sha256(raw).hexdigest()


def sha256_file(path):
    result = sha256()
    with path.open("rb") as stream:
        while block := stream.read(1024 * 1024):
            result.update(block)
    return result.hexdigest()


digest = sha256_file


def starts_with(path, signature):
    with path.open("rb") as stream:
        return stream.read(len(signature)) == signature


def load_translations(paths):
    entries = {}
    for file in paths:
        for line in file.read_text(encoding="utf-8").splitlines():
            row = json.loads(line)
            if "zh" in row:
                entries[row["key"]] = row
    return entries
