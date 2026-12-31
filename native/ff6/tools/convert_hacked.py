#!/usr/bin/env python3
"""Experimental Retranslated v1.4 asset importer; no ROM digest gates.

Use the expanded US Rev 0 hack for English assets and a Japanese cartridge
for Japanese data. The optional clean US reference supplies incompatible
native UI tables only. This does not translate custom 65816 code to C.
"""
import argparse
import importlib
import importlib.util
import struct
from pathlib import Path
from unittest.mock import patch
from contextlib import ExitStack
import zipfile

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('ff6_converter', HERE / 'convert.py')
upstream = importlib.util.module_from_spec(spec)
spec.loader.exec_module(upstream)
from convert import field_events, pack as packing, btlgfx_windows
from convert.cartridge import Cartridge


def read_rom(path, sizes):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            files = [z.read(n) for n in z.namelist() if n.lower().endswith(('.sfc', '.smc'))]
    else:
        files = [path.read_bytes()]
    matches = [b[512:] if len(b) - 512 in sizes else b for b in files if len(b) in sizes or len(b) - 512 in sizes]
    if len(matches) != 1:
        raise ValueError(f'{path}: expected one cartridge of the supported size')
    return matches[0]


class Image(Cartridge):
    def __init__(self, data, version):
        self.data, self.version, self.jp = data, version, version == 'jp'

    def _offset(self, place):
        at = place - 0xc00000
        if not 0 <= at < len(self.data):
            raise ValueError(f'not a place in the cartridge: {place:06X}')
        return at

    def bytes(self, place, size):
        at = self._offset(place)
        if size < 0 or at + size > len(self.data):
            raise ValueError(f'cartridge read out of bounds: {place:06X}, {size}')
        return self.data[at:at + size]


class Retranslated(Image):
    def _offset(self, place):
        if 0xc12538 <= place < 0xc1db30:
            place += 3
        elif 0xc1db68 <= place <= 0xc1ffff:
            place -= 19
        elif 0xc2f628 <= place <= 0xc2faa0:
            place -= 7
        return super()._offset(place)

    def bytes(self, place, size):
        if place == 0xd50000 and size == 0x34c00:
            return (super().bytes(0xd4fec0, 0x194c0) +
                    super().bytes(0xd694c0, size - 0x194c0))
        data = super().bytes(place, size)
        if (place, size) in ((0xc0d0f2, 330), (0xc0d23c, 330), (0xcff911, 88)):
            lo = struct.unpack('<165H', super().bytes(0xc0d0f2, 330))
            banks = struct.unpack('<165H', super().bytes(0xc0d23c, 330))
            shifted = [((b & 255) << 16 | a) + (0x140 if i < 18 else 0) for i, (a,b) in enumerate(zip(lo,banks))]
            if place == 0xc0d0f2:
                return struct.pack('<165H', *(p & 65535 for p in shifted))
            if place == 0xc0d23c:
                return struct.pack('<165H', *((b & 0xff00) | (p >> 16) for b,p in zip(banks,shifted)))
            words = list(struct.unpack('<44H',data))
            for i in range(18):
                p = ((words[i*2] & 255) << 16 | words[i*2+1]) + 0x140
                words[i*2] = (words[i*2] & 0xff00) | (p >> 16)
                words[i*2+1] = p & 65535
            return struct.pack('<44H',*words)
        return data


def collect(rom, name):
    module = importlib.import_module('convert.' + name)
    p = packing.Pack()
    module.build(rom, p)
    return p


def relocated_names(rom, p):
    # Fixed-width native UI fields cannot represent all expanded ROM names.
    for name, address, count, source_width in (
        ('item_names', 0xc4a4c0, 256, 16),
        ('spell_names', 0xf20000, 54, 9),
        ('esper_names', 0xf201e6, 27, 12),
        ('summon_act_names', 0xf20e4e, 27, 16),
        ('attack_names', 0xf2035e, 175, 16),
        ('lore_names', 0xf206fe, 24, 16),
        ('magitek_names', 0xf2067e, 8, 16),
        ('dance_names', 0xf20ffe, 8, 13),
        ('swordtech_act_names', 0xf21067, 8, 13),
        ('enemy_attack_names', 0xfd0000, 384, 16),
    ):
        if name not in p.names:
            continue
        width, n = p.shape(name)
        if n != count:
            raise ValueError(f'unexpected {name} count')
        raw = rom.bytes(address, count * source_width)
        p.change(name, b''.join(raw[i:i+source_width][:width].ljust(width,b'\xff') for i in range(0,len(raw),source_width)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('hack', type=Path)
    parser.add_argument('japanese', type=Path)
    parser.add_argument('--layout-reference', type=Path, help='clean US Rev 1 ROM; only used with explicit fallback')
    parser.add_argument('--allow-original-fallback', action='store_true', help='allow unsupported UI tables to use original data; reports fallbacks')
    parser.add_argument('--output', type=Path, default=HERE.parent/'assets'/'game.dat')
    args = parser.parse_args()
    if args.allow_original_fallback and not args.layout_reference:
        parser.error('--allow-original-fallback requires --layout-reference')
    hack = Retranslated(read_rom(args.hack,{0x400000}), 'us')
    jp = Image(read_rom(args.japanese,{0x300000}), 'jp')
    reference = Image(read_rom(args.layout_reference,{0x300000}), 'us') if args.layout_reference else None
    if hack.data[0xffc0:0xffcf] != b'FINAL FANTASY 3' or hack.data[0xffdb] != 0:
        raise ValueError('expected an expanded US Rev 0 cartridge')
    english, japanese = packing.Pack(), packing.Pack()
    fallback = []
    for name in upstream.PARTS:
        try:
            if name == 'field_events':
                with patch.object(field_events, 'message_left', lambda n, b: b):
                    part = collect(hack, name)
            elif name == 'cutscene':
                part = collect(Image(hack.data,'jp'), name)
            elif name in ('menu_items','menu_gear','menu_shops') and args.allow_original_fallback:
                module = importlib.import_module('convert.' + name)
                with ExitStack() as stack:
                    for fn in (('build_texts', 'build_places') if name == 'menu_gear' else ('build_texts',)):
                        original = getattr(module, fn)
                        stack.enter_context(patch.object(module, fn, lambda r,p,original=original: original(reference,p)))
                        fallback.append(name + '.' + fn)
                    part = collect(hack,name)
            else:
                part = collect(hack,name)
        except (ValueError, IndexError, struct.error, KeyError) as exc:
            if not args.allow_original_fallback:
                raise ValueError(f'{name}: incompatible hacked table: {exc}') from exc
            print(f'ORIGINAL FALLBACK {name}: {exc}', flush=True)
            part = collect(reference,name)
            fallback.append(name)
        for key,element,count,data in part.sections:
            english.raw(key,data,element)
        other=collect(jp,name)
        for key,element,count,data in other.sections:
            japanese.raw(key,data,element)
    relocated_names(hack,english)
    text_pack = packing.Pack()
    btlgfx_windows.texts(hack, text_pack, 'enemy_texts', 0xcfdfe0, 0xfc0000)
    english.change_blocks('enemy_texts', text_pack.blocks_of('enemy_texts'))
    with patch.object(upstream.bonus.advance,'both',return_value=None):
        upstream.bonus.build((hack,jp),english,japanese)
    with patch.object(packing,'SHARED_JAPANESE',{'starting_technique_names'}):
        args.output.parent.mkdir(parents=True,exist_ok=True)
        count=packing.write(args.output,english,japanese)
    print(f'{args.output}: {count} sections; original fallback modules: {fallback or "none"}')

if __name__ == '__main__':
    main()
