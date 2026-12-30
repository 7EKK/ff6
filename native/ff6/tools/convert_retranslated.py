#!/usr/bin/env python3
"""Build game.dat with Retranslated v1.4 English field dialogue only.

Run with clean US Rev 1, Japanese, and Retranslated v1.4 ROMs or ZIPs.
The output is for the source build; the stock release verifies its original data hash.
"""
import argparse
import hashlib
import importlib
import importlib.util
from pathlib import Path
import struct
import sys
from unittest.mock import patch
import zipfile

ROM_MD5 = {
    'us': '544311e104805e926083acf29ec664da',
    'jp': '97bf78e916b80f47cf35edf502be34dc',
    'hack': 'bfb669cfdfb86574fefc0e2e8c66106b',
}
BASE_MESSAGES = 3084
OPERANDS = {0x11, 0x14, 0x16, 0x17, 0x18, 0x1c, 0x1d, 0x1e, 0x1f}
HERE = Path(__file__).resolve().parent


def read_rom(path, kind):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            candidates = [z.read(n) for n in z.namelist()
                          if n.lower().endswith(('.sfc', '.smc'))]
    else:
        candidates = [path.read_bytes()]
    for rom in candidates:
        if hashlib.md5(rom).hexdigest() == ROM_MD5[kind]:
            return rom
    raise ValueError(f'{path}: expected {kind} MD5 {ROM_MD5[kind]}')


def messages(rom):
    boundary, = struct.unpack_from('<H', rom, 0xce600)
    pointers = struct.unpack_from(f'<{BASE_MESSAGES}H', rom, 0xce602)
    if not 0 < boundary < BASE_MESSAGES:
        raise ValueError('invalid dialogue bank boundary')
    out = []
    for i, pointer in enumerate(pointers):
        start = at = (0xd0000 if i < boundary else 0xe0000) + pointer
        while at < min(len(rom), 0xf0000) and at - start < 4096:
            code = rom[at]
            at += 1
            if code == 0:
                out.append(rom[start:at])
                break
            if code in OPERANDS:
                at += 1
        else:
            raise ValueError(f'unterminated message {i}')
    return out


def convert(rom_data, version, upstream):
    rom = upstream.Cartridge.__new__(upstream.Cartridge)
    rom.data, rom.version, rom.jp = rom_data, version, version == 'jp'
    pack = upstream.Pack()
    for part in upstream.PARTS:
        importlib.import_module('convert.' + part).build(rom, pack)
    return rom, pack


def build(us, jp, hack, output, tools):
    if us[0xdfa0:0xe0a0] != hack[0xdfa0:0xe0a0]:
        raise ValueError('the hack changed the English DTE dictionary')
    translated = messages(hack)
    spec = importlib.util.spec_from_file_location('ff6_upstream_converter', tools / 'convert.py')
    if spec is None or spec.loader is None or not (tools / 'convert.py').is_file():
        raise ValueError('cannot find the upstream converter; pass --tools /path/to/native/ff6/tools')
    upstream = importlib.util.module_from_spec(spec)
    sys.path.insert(0, str(tools))
    spec.loader.exec_module(upstream)
    us_rom, english = convert(us, 'us', upstream)
    jp_rom, japanese = convert(jp, 'jp', upstream)
    with patch.object(upstream.bonus.advance, 'both', return_value=None):
        upstream.bonus.build((us_rom, jp_rom), english, japanese)
    before = english.blocks_of('dialog_messages')
    if len(before) != 3262:
        raise ValueError(f'unexpected native dialogue count: {len(before)}')
    from convert.left_out import message as native_message
    if before[:BASE_MESSAGES] != [native_message(i, b) for i, b in enumerate(messages(us))]:
        raise ValueError('native English base messages differ from expected original')
    other_sections = {name: english.data(name) for name in english.names
                      if name not in ('dialog_messages', 'dialog_messages.starts')}
    jp_sections = list(japanese.sections)
    english.change_blocks('dialog_messages', translated + before[BASE_MESSAGES:])
    assert english.blocks_of('dialog_messages') == translated + before[BASE_MESSAGES:]
    assert all(english.data(n) == b for n, b in other_sections.items())
    assert japanese.sections == jp_sections
    output.parent.mkdir(parents=True, exist_ok=True)
    sections = upstream.write(output, english, japanese)
    data = output.read_bytes()
    print(f'{output}: {len(data):,} bytes, {sections} sections')
    print(f'MD5: {hashlib.md5(data).hexdigest()}')
    print(f'English field messages: {len(translated)}; changed from original: '
          f'{sum(a != b for a, b in zip(messages(us), translated))}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('us', type=Path)
    parser.add_argument('jp', type=Path)
    parser.add_argument('hack', type=Path)
    parser.add_argument('--tools', type=Path, default=HERE)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    tools = args.tools.resolve()
    output = args.output or tools.parent / 'assets' / 'game.dat'
    build(read_rom(args.us, 'us'), read_rom(args.jp, 'jp'), read_rom(args.hack, 'hack'), output, tools)


if __name__ == '__main__':
    main()
