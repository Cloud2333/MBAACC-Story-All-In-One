"""Offline legacy arcade import. --extract writes only recovered Japanese
fixtures outside source/content. --verify rereads archives and validates the curated text files.
Ending captions are editorial transcriptions, never regenerated from Chinese.
"""
import argparse
from collections import Counter
import io
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path[:0] = [str(ROOT / p) for p in ('source/patch', 'vn_ingame/research')]
from asset_io import read_unique_json, require, sha256_bytes
from catalog import canonical
from story import scan
from mb2002_catalog import Pack
from unpack_mb2002 import decode_llif

DATA = ROOT / 'source/data'
CONTENT = ROOT / 'source/content'
AUDIT = ROOT / '.build/work/legacy_arcades_audit.json'
FIXTURES = ROOT / '.build/fixtures/legacy-arcades'
# Freeze both sides of each approved text edit, keyed by script page or WMT ordinal.
# Independent original pins also protect unchanged rows against coordinated drift.
JP_PINS = {
    'mbac': ('98af9611345d37409b6e476fce7681dccd9460530c2e8e86d09c20307e84b1de',
             '9c98cf9aa0f24586f46ff445cfd2d99c47ea2c76ff29bcf221012849ae1952cc'),
    'react': ('9de9ba207d1119ce56540fc60a2525a82207621dca9e5793978b41daa650d84c',
              '651814c1d25d79cc1dd65ad25fa00c094cd207f2dffb3465374131cf8a70b26b'),
    'react_wins': ('5cee6e21e8cb8b42fbf15fae428bf47c25e34e0661aca4a030607455c69bb724',
                   '9a0e125a05f3fbd929fc5ccfcf1c90fb17014574addbf12ba9de073620939f7c'),
}
ARCHIVES = ROOT / '.build/react_iso/extracted'
SIZES = {'mbac': 1020, 'react': 624, 'react_wins': 302, 'react_ending': 164}
ACTORS = 'sion arc ciel akiha hisui_and_kohaku hisui kohaku shiki miyako warakia nero v_sion warc akaakiha m_hisui nanaya - satsuki - - - - aoko wlen'.split()
ACTOR_INDEX = {a: i for i, a in enumerate(ACTORS) if a != '-'}
ALIASES = {'F_CIEL': 'p_ciel', 'HISUI&KOHAKU': 'hisui_and_kohaku'}
_BLANK_GUARD_SCRIPTS = frozenset({'AOKO04.TXT', 'KISHIMA04.TXT', 'SION03.EX3'})
_MD_PAGE_RE = re.compile(r'(?m)^MD [12]\r\n(?:[^\r\n\\]*\r\n)*?[^\r\n\\]*\\')
_SPEAKER_RE = re.compile(r'[①-⑤]')
_NON_ASCII_RE = re.compile(r'[^ -~\n]')
_ENGINE_TOKEN_RE = re.compile(r'[\\<>#]')


# Steam 0004.p/fontl_eng.fnt, FNT MAKE EX + 24, indexed by the fullwidth
# CP932 character code minus 0x8100. Charge a whole cell (24) for
# unmapped punctuation, including quotes. Advisory, not a render test.
FONT_SHA256 = "0d90114f524b8fcc52aa021292fbedea0d351daa165c025f21e1a00294443287"
EN_ADVANCES = (
    16, 24, 24, 24, 24, 24, 24, 24, 12, 12, 24, 24, 16, 24, 16, 24,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 12, 12, 24, 24, 24, 24,
    24, 17, 18, 17, 18, 17, 15, 18, 18, 6, 14, 18, 15, 22, 18, 19,
    17, 19, 18, 17, 14, 18, 17, 23, 15, 15, 15, 12, 24, 12, 12, 24,
    12, 13, 14, 13, 14, 13, 7, 14, 15, 6, 6, 14, 6, 22, 15, 14,
    14, 14, 9, 13, 8, 15, 12, 18, 12, 12, 12, 12, 24, 12, 24,
)


def read(path):
    return read_unique_json(path, encoding='utf-8-sig')


def write(path, value):
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')


def location(group, lang):
    if lang == 'zh':
        return DATA / (group + ('' if group == 'react_wins' else '_zh') + '.json')
    return CONTENT / {'jp': 'jpn', 'en': 'eng'}[lang] / group.split('_')[0] / f'{group}_{lang}.json'


def extract_scripts(group, templates, report):
    scripts = dict(templates)
    if group == 'react':
        pack = Pack(ARCHIVES / '05.p')
        names = {k for k in pack.entries if k.endswith('.EX3') and not k[0].isdigit()}
        require(names == scripts.keys() | {'TEMP.EX3', 'WINDOW01.EX3', 'WINDOW01_M.EX3'}, '05.p inventory')
        excluded = {}
        for key in sorted(names):
            data = decode_llif(pack.read(pack.entries[key]))
            if key in scripts:
                require(data == scripts[key].encode('cp932'), key)
                scripts[key] = data.decode('cp932')
            elif key.startswith('WINDOW01'):
                require(data.startswith(b'BM'), key)
                excluded[key] = 'bitmap'
            else:
                excluded[key] = 'unused template'
        report['05.p'] = dict(byte_identical=len(scripts), excluded=excluded)
    require(len(scripts) == (108 if group == 'react' else 147), group)
    result = {}
    inventory = {}
    for name, raw in scripts.items():
        # story.scan stops at empty rows. Protect intentional intra-page
        # spacing in the three affected scripts, then restore it verbatim.
        marker = '@@BLANK@@'
        require(marker not in raw, name)
        guarded = (
            _MD_PAGE_RE.sub(lambda m: m[0].replace('\r\n\r\n', '\r\n' + marker + '\r\n'), raw)
            if name in _BLANK_GUARD_SCRIPTS else raw
        )
        rows = list(scan(name.lower(), guarded.encode('cp932')))
        inventory[name] = len(rows)
        for row in rows:
            key = row.key.upper()
            require(key not in result, key)
            result[key] = row.source.replace(marker, '')
    report[group + '_scripts'] = inventory
    zh = read(location(group, 'zh'))
    require(result.keys() == zh.keys() and len(result) == SIZES[group], result.keys() ^ zh.keys())
    return {k: result[k] for k in zh}


def extract_wins(report):
    pack = Pack(ARCHIVES / '01.p')
    zh = read(location('react_wins', 'zh'))
    wins, files = {}, {}
    counts = Counter()
    for name, entry in sorted(pack.entries.items()):
        if not name.endswith('.WMT'):
            continue
        data = pack.read(entry)
        n, = struct.unpack_from('<I', data)
        require(len(data) == 4 + n * 262, name)
        actor = ALIASES.get(name[:-4], name[:-4].lower())
        mapped = actor in zh
        rows = []
        files[name] = dict(actor=actor if mapped else None, records=rows)
        if mapped:
            require(n == len(zh[actor]), actor)
            wins[actor] = []
        cue_id = ACTOR_INDEX[actor] if mapped and actor not in ('p_ciel', 'len') else None
        for i in range(n):
            off = 4 + 262 * i
            header = data[off:off+6]
            fields = list(struct.unpack('<3H', header))
            payload = data[off+6:off+262]
            require(b'\0' in payload, (name, i))
            jp = payload.split(b'\0', 1)[0].decode('cp932')
            counts['records'] += 1
            counts['nonempty' if jp else 'empty'] += 1
            record = dict(header=header.hex(), raw=fields)
            rows.append(record)
            if not mapped:
                require((name == 'NECO.WMT' and jp) or
                        (name in {'NEKO.WMT','GAKIHA.WMT'} and not jp), name)
                record.update(jp=jp, en='')
                continue
            if (actor, i) == ('arc', 19):
                require(fields == [24, 0, 0], 'arc opponent')
                fields = [19, 0, 0]
                record['mapped'] = fields
            cue = 'silent' if cue_id is None else f'mbac_rw{cue_id:02}_{i+1:02}'
            require(jp and fields+[cue] == zh[actor][i][:4], (actor, i, fields, cue))
            record['cue'] = cue
            counts['silent_cues'] += cue == 'silent'
            wins[actor].append(fields+[cue, jp])
    require(len(files)==24 and counts['records']==344 and counts['nonempty']==312, counts)
    require(wins.keys()==zh.keys() and len(wins)==21, 'WMT actors')
    mapped_quotes = {x[4] for rows in wins.values() for x in rows}
    report['01.p'] = dict(counts=counts, files=files,
                          neco_mapped_duplicates=[i+1 for i,r in enumerate(files['NECO.WMT']['records'])
                                                  if r['jp'] in mapped_quotes])
    return {k: wins[k] for k in zh}


def audio_inventory(report):
    import soundfile
    pack = Pack(ARCHIVES / '10.p')
    tracks = {}
    source = read(location('react_ending','zh'))
    require(source.keys() == {str(i) for i in range(100, 119) if i != 116}, 'ending tracks')
    for k, rows in source.items():
        blob = pack.read(pack.entries[k+'.MP3'])
        duration = soundfile.info(io.BytesIO(blob)).duration
        end = 0
        for start, stop, _, _, text in rows:
            require(end <= start < stop <= min(duration * 60,7141) and text.strip(), (k,start,stop))
            end = stop
        tracks[k] = dict(seconds=round(duration,3), slices=len(rows), last_tick=end,
                         sha256=sha256_bytes(blob))
    report['10.p'] = dict(entries=len(pack.entries), mp3=sum(k.endswith('.MP3') for k in pack.entries),
                          ticks_per_second=60, tracks=tracks,
                          provenance=('Offline faster-whisper large-v3-turbo on center_voice mix '
                                      'minus track 96. Japanese edited against all 164 audio '
                                      'slices and Chinese cue context. Spelling and punctuation '
                                      'are editorial. Verification checks timing and structure, '
                                      'not transcription accuracy.'))


def originals(report):
    templates = read(DATA/'legacy_templates.json')
    out = {g:extract_scripts(g,templates[g],report) for g in ('mbac','react')}
    out['react_wins'] = extract_wins(report)
    return out


def verify_japanese(group, source, curated):
    require(source.keys() == curated.keys(), group + ' Japanese key mismatch')
    edits = {}
    for key, before in source.items():
        after = curated[key]
        if group == 'react_wins':
            require(isinstance(after, list) and len(before) == len(after), key)
            for i, (old, new) in enumerate(zip(before, after, strict=True), 1):
                require(isinstance(new, list) and len(new) == 5 and
                        canonical(old[:4]) == canonical(new[:4]), (group, key, i, 'controls'))
                if old[4] != new[4]:
                    edits[f'{key}:{i}'] = [old[4], new[4]]
        elif before != after:
            edits[key] = [before, after]
    require(sha256_bytes(canonical(edits)) == JP_PINS[group][1], group + ' unapproved Japanese edits')
    return len(edits)


def validate(report, original):
    errors = report['errors']
    stats = report['validation'] = {}
    report['estimated_widths'] = dict(
        source='Steam 0004.p/fontl_eng.fnt', sha256=FONT_SHA256,
        method='FNT MAKE EX advances, 24px fallback, no runtime rendering',
        units='px', maximum_by_group={})
    maxima = report['estimated_widths']['maximum_by_group']
    from trilang_legacy_arcades import GAME as _GAME, MD_LAST, XM_WIDTH, WinFont, english as _en_fullwidth
    _win_font = WinFont(_GAME) if (_GAME / '0004.p').is_file() else None
    def check(label, value, *, win=False, ending=False):
        lines = value.split('\n')
        plain = _SPEAKER_RE.sub('', value) if win else value
        if not all(line.strip() for line in lines):
            errors.append([label,'empty'])
        if _NON_ASCII_RE.search(plain):
            errors.append([label,'non_ascii'])
        if _ENGINE_TOKEN_RE.search(plain):
            errors.append([label,'engine_token'])
        plain_lines = plain.split('\n')
        if _win_font is not None and not _NON_ASCII_RE.search(plain):
            advances = [_win_font.width(_en_fullwidth(line)) for line in plain_lines]
        else:
            advances = [sum(EN_ADVANCES[ord(c)-32] if ' ' <= c <= '~' else 24
                            for c in line) for line in plain_lines]
        max_rows = 4 if win else 3
        if ending:
            # Pre-wrapped ending captions must fit within the XM_WIDTH/MD_LAST (0.85x) box.
            if len(lines) > 3 or any(
                adv * 0.85 > (MD_LAST if idx == len(advances) - 1 else XM_WIDTH) + 1e-6
                for idx, adv in enumerate(advances)
            ):
                errors.append([label, 'layout', [round(a * 0.85, 2) for a in advances]])
        elif len(lines) > max_rows:
            errors.append([label, 'layout', list(map(len, lines))])
        return len(lines), max(map(len, lines)), max(advances)
    for group, size in SIZES.items():
        paths = [location(group, lang) for lang in ('zh', 'jp', 'en')]
        hashes = {}
        zh, jp, en = (read_unique_json(p, encoding='utf-8-sig', hashes=hashes) for p in paths)
        if group == 'mbac':
            mbac_en = en
        for path, table in zip(paths, (zh, jp, en)):
            require(isinstance(table, dict), str(path))
        if group in original:
            report.setdefault('approved_edits', {})[group] = verify_japanese(group, original[group], jp)
        require(zh.keys()==jp.keys()==en.keys(), group+' key mismatch')
        unit_count = max_lines = max_cols = max_adv = 0
        for key in zh:
            require(key.isascii(), key)
            if group in ('mbac','react'):
                require(jp[key].strip() and zh[key].strip(), key)
                nl, nc, na = check(key, en[key], win=':WIN:' in key)
                unit_count += 1
                if nl > max_lines: max_lines = nl
                if nc > max_cols: max_cols = nc
                if na > max_adv: max_adv = na
            else:
                for i,(z,j,e) in enumerate(zip(zh[key],jp[key],en[key],strict=True),1):
                    # JSON booleans and integral floats compare equal to
                    # Python integers, but cannot substitute for cue IDs.
                    require(all(isinstance(r, list) and len(r) == 5 for r in (z, j, e))
                            and all(type(a) is type(b) is type(c) and a == b == c
                                    for a, b, c in zip(z[:4], j[:4], e[:4])) and
                            z[4].strip() and j[4].strip(), (group,key,i))
                    nl, nc, na = check(f'{group}/{key}/{i}', e[4],
                                       win=(group == 'react_wins'),
                                       ending=(group == 'react_ending'))
                    unit_count += 1
                    if nl > max_lines: max_lines = nl
                    if nc > max_cols: max_cols = nc
                    if na > max_adv: max_adv = na
        require(unit_count == size, group)
        maxima[group] = max_adv
        stats[group] = dict(keys=len(zh), units=size, max_lines=max_lines,
                            max_columns=max_cols,
                            sha256={p.name: hashes[p] for p in paths})
    # Record cross-title overlap separately from the 21 selectable actors.
    def compact(japanese):
        return ''.join(japanese.replace('■', '').split())
    mbac_wins = {compact(v) for k, v in original['mbac'].items() if ':WIN:' in k}
    report['01.p']['also_in_mbac_ignoring_line_breaks'] = sum(
        compact(row[4]) in mbac_wins
        for actor in original['react_wins'].values() for row in actor)
    # The ten unmapped NECO quotes recur in MBAC with page markers
    # and one spelling change (捜し求めた -> 探し求めた).
    neco = report['01.p']['files']['NECO.WMT']['records']
    require(len(neco) == 10, 'NECO supplement')
    for i, record in enumerate(neco, 1):
        key = f'NECO_WIN.TXT:WIN:{i}'
        source = ''.join(record['jp'].split())
        if i == 10:
            source = source.replace('捜し求めた', '探し求めた')
        require(source == compact(original['mbac'][key]), key)
        record.update(en=mbac_en[key], reference=key)
        check(f'NECO/{i}', record['en'])
    counts = Counter(e[1] for e in errors)
    report['error_counts'] = {kind: counts[kind] for kind in ('empty','non_ascii','engine_token','layout')}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--extract', action='store_true')
    cli.add_argument('--verify', action='store_true')
    args = cli.parse_args()
    report = dict(errors=[], passed=False)
    try:
        original = originals(report)
        for group, data in original.items():
            raw = canonical(data)
            require(sha256_bytes(raw) == JP_PINS[group][0], group + ' extraction drift')
            fixture = FIXTURES / location(group, 'jp').name
            if args.extract and not fixture.exists():
                fixture.parent.mkdir(parents=True, exist_ok=True)
                with fixture.open('xb') as stream:
                    stream.write(raw)
            if fixture.exists():
                require(fixture.read_bytes() == raw, f'Stale extraction fixture: {fixture}')
        if args.verify or not args.extract:
            audio_inventory(report)
            validate(report,original)
            report['passed'] = not report['errors']
    except Exception as exc:
        report['errors'].append(str(exc))
        raise
    finally:
        if not args.verify and not args.extract:
            write(AUDIT,report)
    for group, result in report.get('validation', {}).items():
        print(f"{group}: {result['units']} units, {result['keys']} keys, "
              f"max {result['max_lines']} lines x {result['max_columns']} columns")
    if 'validation' in report:
        print(f"Errors: {len(report['errors'])}", *report['errors'][:8])
    if report['errors']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
