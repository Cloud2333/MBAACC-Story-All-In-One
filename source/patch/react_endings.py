"""Compile the original Re-ACT ending commands and their timed caption overlay."""
from asset_io import require
from story import wrapped_lines, encode_lines

ENDING_TIME_MARKER = 10000  # absolute 60 Hz ticks on the recording, encoded for SW and XM


def base_ending(actor=None):
    timings = (5700, 3300, 4740, 3540, 6120, 4800, 2520, 1320, 1920,
               2400, 2100, 1500, 1920, 4750, 1860, 1980, 600, 5400, 1620)
    if actor is None:
        track = 96
        images = ("SW 6439", "XH 5901 60")
    else:
        reveal = timings[actor]
        page = 40 + (16 if actor == 11 else actor)
        track = 103 + actor - int(actor >= 17)
        images = (f"SW {reveal - 61}", f"XH {page:02}00 60",
                  f"SW {6500 - reveal - 61}", f"XH {page:02}01 60")
    # Use the AACC staff roll speed while preserving the voice and CG cue times.
    # Each XH occupies 60 ticks; dispatching SW itself occupies one more.
    # BT returns the same completion status as a finished AACC staff roll.
    # ED is the terminator the host's manual skip scanner looks for.
    return ("\r\n".join((f"BP {track}", "XR 75.0", "XH 9800 60", *images,
                         "SW 579", "EF 0 1 60", "BT", "ED", ""))
            .encode("ascii"))


def timed_ending(actor, cues, encoding, original, *, layout=None):
    """Compile cues with a locale-specific layout(text) or the stock Chinese wrapper."""
    previous_end = 0
    for start, end, _, _, text in cues:
        if start < previous_end or end <= start or end > 7141 or not text.strip():
            raise ValueError(f"Invalid ending cue for actor {actor} at {start}..{end}: {text}")
        previous_end = end
    original = original.splitlines()
    require(len(original) >= 7 and original[2] == b"XH 9800 60",
            f"Invalid ending command sequence for actor {actor}")
    reveal = int(original[3].split()[1]) + 61
    changes = [(reveal + 1, original[4]), (6501, original[6])]
    commands = [*original[:3]]
    clock = 61
    portrait = None
    window_open = True
    commands.append(b"XW 1 1")
    clock += 1
    last_spoken = previous_end

    def idle(until):
        nonlocal clock
        if until > clock:
            commands.append(f"SW {-ENDING_TIME_MARKER - until}".encode("ascii"))
            clock = until

    emitted = set()

    def window(until):
        nonlocal clock, portrait, window_open
        for i, (start, end, speaker, expression, text) in enumerate(cues):
            if start >= until:
                break
            if end <= clock or i in emitted:
                continue
            selected = (speaker, expression) if speaker is not None else None
            changed = portrait != selected
            limit = min(end, until)
            available = limit - max(clock + int(changed), start)
            # A caption spanning XH must appear exactly once. Prefer the
            # longer usable side, reserving a frame for FC/FS if necessary.
            after = end - until - 60 - int(changed)
            if available < 12 or after > available:
                continue
            idle(start - int(changed))
            if changed:
                commands.append(b"FS 4" if selected is None
                                else f"FC 4 {speaker:02} {expression}".encode("ascii"))
                portrait = selected
                clock += 1
            lines = layout(text) if layout is not None else wrapped_lines(text, True)
            require(len(lines) <= 3, f"Ending caption exceeds three lines for actor {actor}: {text}")
            commands.extend([f"XM 4 {-ENDING_TIME_MARKER - limit}".encode("ascii"),
                             encode_lines(lines, encoding).removesuffix(b"\r\n")])
            emitted.add(i)
            clock = limit
        if clock >= last_spoken and window_open and clock + 2 <= until:
            commands.extend([b"FS 4", b"XW 0 1"])
            window_open = False
            clock += 2
        idle(until)

    for when, command in changes:
        window(when)
        commands.append(command)
        clock = when + 60
    window(7141)
    if len(emitted) != len(cues):
        missing = [i + 1 for i in range(len(cues)) if i not in emitted]
        raise ValueError(f"Actor {actor}: no 12-tick window for ending captions {missing}")
    commands.extend([*original[-3:], b""])
    return b"\r\n".join(commands)
