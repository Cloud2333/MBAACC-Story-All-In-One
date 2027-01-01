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
    for base in dict.fromkeys(steam_roots):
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


def iter_relative_files(root: Path, *folders: str):
    """Yield POSIX paths relative to root, optionally only under the named subtrees."""
    root = Path(root)
    for folder in folders or (".",):
        start = root / folder
        rel_base = start.relative_to(root).as_posix()
        prefix = "" if rel_base == "." else rel_base + "/"
        stack = [(start, prefix)]
        while stack:
            current, cur_prefix = stack.pop()
            try:
                with os.scandir(current) as entries:
                    for entry in entries:
                        if entry.is_dir(follow_symlinks=False):
                            stack.append((entry.path, cur_prefix + entry.name + "/"))
                        elif entry.is_file(follow_symlinks=True):
                            yield cur_prefix + entry.name
            except (FileNotFoundError, NotADirectoryError):
                continue


def relative_files(root: Path, *folders: str) -> set[str]:
    return set(iter_relative_files(root, *folders))


def require_file_set(root: Path, expected, message, *folders: str) -> None:
    """Check an exact inventory after publishing, including missing and unlisted files."""
    require(relative_files(root, *folders) == expected, message)


def load_translations(paths):
    entries = {}
    for file in paths:
        for line in file.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            row = json.loads(line)
            if "zh" in row:
                entries[row["key"]] = row
    return entries
