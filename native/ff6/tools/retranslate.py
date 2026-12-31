#!/usr/bin/env python3
"""Optional English localization for Retranslated v1.4, on top of original game.dat.

No game data or ROMs are included. The original converter and first-launch setup
remain responsible for game.dat, including optional GBA and PlayStation data.
"""
import argparse
import hashlib
import struct
import zipfile
from pathlib import Path

HACK_MD5 = 'bfb669cfdfb86574fefc0e2e8c66106b'
HEADER = struct.Struct('<8s4I')
ENTRY = struct.Struct('<40s5I')
OPERANDS = {0x11, 0x14, 0x16, 0x17, 0x18, 0x1c, 0x1d, 0x1e, 0x1f}
BATTLE_OPERANDS = {0x02, 0x06, 0x0c, 0x0e, 0x0f, 0x12, 0x1c, 0x1d, 0x1e, 0x1f}
# (name, SNES address, original entry count, ROM stride, icon prefix)
NAMES = (
    ('character_names', 0xc478c0, 64, 6, False),
    ('item_names', 0xc4a4c0, 256, 16, True),
    ('spell_names', 0xf20000, 54, 9, True),
    ('esper_names', 0xf201e6, 27, 12, False),
    ('attack_names', 0xf2035e, 175, 16, False),
    ('magitek_names', 0xf2067e, 8, 16, False),
    ('lore_names', 0xf206fe, 24, 16, False),
    ('summon_act_names', 0xf20e4e, 27, 16, False),
    ('dance_names', 0xf20ffe, 8, 13, False),
    ('swordtech_act_names', 0xf21067, 8, 13, False),
    ('enemy_attack_names', 0xfd0000, 384, 16, False),
    ('monster_names', 0xcfc050, 416, 10, False),
    ('command_names', 0xd8cea0, 32, 7, False),
    ('state_names', 0xc2ade1, 32, 10, False),
    ('item_kind_names', 0xd26f00, 32, 7, False),
    ('rare_item_names', 0xcefba0, 20, 13, False),
    ('esper_bonus_names', 0xcffeae, 17, 9, False),
)
# (name, original SNES IDs, pointer table, text base)
DESCRIPTIONS = (
    ('item_texts', 256, 0xed7aa0, 0xed6400),
    ('rare_item_texts', 20, 0xcefb60, 0xcefcb0),
    ('spell_texts', 54, 0xd8cf80, 0xd8c9a0),
    ('lore_texts', 24, 0xed7a70, 0xed77a0),
    ('swordtech_texts', 8, 0xcfffae, 0xcffd00),
    ('blitz_texts', 8, 0xcfff9e, 0xcffc00),
    ('esper_texts', 27, 0xcffe40, 0xcf3940),
    ('esper_bonus_texts', 17, 0xedffd0, 0xedfe00),
)
BATTLE_TEXT = (
    ('battle_messages', 0xd1f7a0, 0xd10000),
    ('enemy_texts', 0xcfdfe0, 0xfc0000),
    ('scene_texts', 0xd0d000, 0xd00000),
)
VARIABLE = {'dialog_messages', 'map_titles', *(x[0] for x in DESCRIPTIONS), *(x[0] for x in BATTLE_TEXT)}
ALLOWED = VARIABLE | {x[0] for x in NAMES} | {x + '.starts' for x in VARIABLE}


def read_hack(path):
    path = Path(path)
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            candidates = [z.read(n) for n in z.namelist() if n.lower().endswith(('.sfc', '.smc'))]
    else:
        candidates = [path.read_bytes()]
    for rom in candidates:
        if len(rom) == 0x400200:
            rom = rom[512:]
        if len(rom) == 0x400000 and hashlib.md5(rom).hexdigest() == HACK_MD5:
            return rom
    raise ValueError('expected Retranslated v1.4 (headerless MD5 ' + HACK_MD5 + ')')


def read_sections(data):
    magic, version, reserved, count, size = HEADER.unpack_from(data)
    end = HEADER.size + ENTRY.size * count
    if magic != b'FF6DATA\0' or version != 2 or reserved or size != len(data) or end > size:
        raise ValueError('not a complete format-2 game.dat')
    sections = {}
    for i in range(count):
        raw, lang, elem, n, at, length = ENTRY.unpack_from(data, HEADER.size + ENTRY.size * i)
        name = raw.split(b'\0', 1)[0].decode('ascii')
        key = (name, lang)
        if key in sections or lang not in (0, 1, 2) or not elem or elem*n != length or at < end or at % 16 or at+length > size:
            raise ValueError('invalid section: ' + name)
        sections[key] = (elem, n, data[at:at+length])
    for name, lang in sections:
        if lang and ((name, 0) in sections or (name, 3-lang) not in sections):
            raise ValueError('ambiguous or incomplete language section: ' + name)
    return sections


def write_sections(sections):
    first = (HEADER.size + ENTRY.size * len(sections) + 15) & ~15
    table, body = [], []
    at = first
    for (name, lang), (elem, count, data) in sections.items():
        if elem * count != len(data):
            raise ValueError('invalid section size: ' + name)
        table.append(ENTRY.pack(name.encode('ascii'), lang, elem, count, at, len(data)))
        padded = data + b'\0' * (-len(data) % 16)
        body.append(padded)
        at += len(padded)
    return (HEADER.pack(b'FF6DATA', 2, 0, len(sections), at) + b''.join(table)).ljust(first, b'\0') + b''.join(body)


def effective(sections, name, lang=1):
    return sections.get((name, lang), sections.get((name, 0)))


def blocks(sections, name):
    elem, count, raw = effective(sections, name + '.starts')
    body = effective(sections, name)[2]
    starts = struct.unpack(f'<{count}I', raw)
    if elem != 4 or not starts or starts[0] or starts[-1] != len(body) or any(a > b for a, b in zip(starts, starts[1:])):
        raise ValueError('bad block offsets: ' + name)
    return [body[a:b] for a, b in zip(starts, starts[1:])]


def put(sections, name, value):
    if name not in ALLOWED:
        raise ValueError('not a localization section: ' + name)
    if effective(sections, name) == value:
        return
    if (name, 0) in sections:
        sections[(name, 2)] = sections.pop((name, 0))
    sections[(name, 1)] = value


def replace_blocks(sections, name, rows, preserve=()):
    original = blocks(sections, name)
    if len(rows) > len(original):
        raise ValueError('too many translated entries: ' + name)
    rows = [original[i] if i in preserve else b for i, b in enumerate(rows)] + original[len(rows):]
    starts = [0]
    for row in rows:
        starts.append(starts[-1] + len(row))
    put(sections, name + '.starts', (4, len(starts), struct.pack(f'<{len(starts)}I', *starts)))
    put(sections, name, (1, starts[-1], b''.join(rows)))


def offsets(rom, address, count):
    return struct.unpack_from(f'<{count}H', rom, address - 0xc00000)


def message(rom, address, operands=(), others=()):
    at = start = address - 0xc00000
    while 0 <= at < len(rom) and at - start < 4096:
        if at != start and at + 0xc00000 in others:
            return rom[start:at].rstrip(b'\x01') + b'\0'
        code = rom[at]
        at += 1
        if code == 0:
            return rom[start:at]
        if code in operands:
            at += 1
    raise ValueError(f'unterminated text at {address:06x}')


def field_messages(rom):
    boundary, = offsets(rom, 0xcce600, 1)
    if not 0 < boundary < 3084:
        raise ValueError('invalid dialogue boundary')
    return [message(rom, (0xcd0000 if i < boundary else 0xce0000) + o, OPERANDS)
            for i, o in enumerate(offsets(rom, 0xcce602, 3084))]


def native_name(raw, width, icon, original):
    # Original small font: expand the hack's custom ligatures; keep the original icon.
    prefix, text = (original[:1], raw[1:]) if icon else (b'', raw)
    text = text.rstrip(b'\xff\xfe').replace(b'\xeb\xec', b'\xa2\xa5')
    text = text.replace(b'\xd0', b'\xa2\xa5').replace(b'\xfb', b'\xa5\xa5').replace(b'\xfc', b'\xa7')
    limit = width - len(prefix)
    shortened = len(text) > limit
    if shortened:
        text = text.replace(b'\xfe', b'').replace(b'\xff', b'')
    return (prefix + text[:limit]).ljust(width, b'\xff'), shortened


def description_lines(row, widths):
    def dots(line):
        return sum(widths[(c - 0x60) & 255] for c in line)
    lines = row[:-1].split(b'\x01')
    if len(lines) <= 2 and all(dots(line) <= 222 for line in lines):
        return row
    text = b'\xff'.join(lines).strip(b'\xff')
    breaks = [i for i, c in enumerate(text) if c == 0xff]
    fitting = [(abs(dots(text[:i]) - dots(text[i+1:])), i) for i in breaks
               if dots(text[:i]) <= 222 and dots(text[i+1:]) <= 222]
    if not fitting:
        raise ValueError('description does not fit two native lines')
    _, at = min(fitting)
    return text[:at] + b'\x01' + text[at+1:] + b'\0'


def apply(base, rom):
    original = read_sections(base)
    sections = dict(original)
    dictionary = rom[0xdfa0:0xe0a0]
    if dictionary != effective(original, 'letter_pairs')[2]:
        raise ValueError('different English compression dictionary')
    # Keep native port's altered Sprint Shoes tutorial messages.
    replace_blocks(sections, 'dialog_messages', field_messages(rom), {184, 1746})
    titles = []
    for o in offsets(rom, 0xe68400, 73):
        raw = message(rom, 0xcef100 + o)
        # Native title centring measures single glyphs, not compressed pairs.
        title = b''.join(dictionary[2*(c-128):2*(c-128)+2] if c >= 128 else bytes([c]) for c in raw)
        titles.append(title)
    replace_blocks(sections, 'map_titles', titles)
    shortened = 0
    for name, address, count, stride, icon in NAMES:
        width, total, old = effective(original, name)
        if count > total:
            raise ValueError('unexpected name count: ' + name)
        start = address - 0xc00000
        rows = []
        for i in range(count):
            row, clipped = native_name(rom[start+i*stride:start+(i+1)*stride], width, icon, old[i*width:(i+1)*width])
            shortened += clipped
            rows.append(row)
        put(sections, name, (width, total, b''.join(rows) + old[count*width:]))
    for name, count, table, bank in DESCRIPTIONS:
        rows = [message(rom, bank + o) for o in offsets(rom, table, count)]
        if any(any(c not in (0, 1) and c < 0x80 for c in row) for row in rows):
            raise ValueError('unexpected description control code: ' + name)
        widths = effective(original, 'letter_widths')[2]
        replace_blocks(sections, name, [description_lines(row, widths) for row in rows])
    bonus = bool(struct.unpack_from('<I', effective(original, 'bonus_places')[2])[0])
    for name, table, bank in BATTLE_TEXT:
        places = [bank | o for o in offsets(rom, table, 256)]
        rows = [message(rom, a, BATTLE_OPERANDS, set(places)) for a in places]
        # GBA content replaces these original enemy-text slots.
        replace_blocks(sections, name, rows, range(141,160) if bonus and name == 'enemy_texts' else ())
    for name, _ in original:
        for lang in (1, 2):
            if lang == 2 or name not in ALLOWED:
                if effective(sections, name, lang) != effective(original, name, lang):
                    raise AssertionError('non-localization asset changed: ' + name)
    changed = sorted(n for n in ALLOWED if effective(sections,n) != effective(original,n))
    print(f'{len(changed)} changed English sections; {shortened} names exceeded native field widths (shortened)')
    return write_sections(sections)


def fingerprint(data):
    # Same as native system/print.c; a compatibility fingerprint, not authentication.
    mask = (1 << 64) - 1
    value = 0xcbf29ce484222325
    end = len(data) & ~7
    for word, in struct.iter_unpack('<Q', memoryview(data)[:end]):
        value = ((value ^ word) * 0x100000001b3) & mask
        value ^= value >> 32
    for b in data[end:]:
        value = ((value ^ b) * 0x100000001b3) & mask
    return (value ^ (value >> 32)) & 0xffffffff


def make_sidecar(base_path, hack_path, output=None, plain=False):
    base_path = Path(base_path)
    base = base_path.read_bytes()
    out = Path(output) if output else base_path.with_name('retranslation.dat' if not plain else 'game-retranslated.dat')
    if out.resolve() == base_path.resolve():
        raise ValueError('output must not replace the original game.dat')
    translated = apply(base, read_hack(hack_path))
    prefix = b'' if plain else struct.pack('<8s2I', b'FF6TEXT\0', fingerprint(base), len(base))
    out.write_bytes(prefix + translated)
    print(f'{out}: {out.stat().st_size:,} bytes')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('base', type=Path, help='original game.dat from the regular converter or first launch')
    p.add_argument('hack', type=Path, help='Retranslated v1.4 ROM or ZIP')
    p.add_argument('--output', type=Path, help='defaults to retranslation.dat beside game.dat')
    p.add_argument('--plain', action='store_true', help='write a standalone localized game.dat for source builds')
    args = p.parse_args()
    make_sidecar(args.base, args.hack, args.output, args.plain)


if __name__ == '__main__':
    main()
