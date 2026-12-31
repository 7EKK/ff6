# Optional Retranslated v1.4 localization

The fork still uses the original US Rev 1 and Japanese ROMs for normal asset conversion and retains the original validation, gameplay fixes, graphics, music, event scripts, fonts, optional GBA bonus content and PS1 movies. Retranslated v1.4 is a third, optional source for English text only. No ROMs or generated data are committed.

## Source builds

Run the original converter with the two required ROMs in references/ (and the optional GBA/PS1 files if desired):

    python native/ff6/tools/convert.py --retranslation "Final Fantasy VI - Retranslated (v1.4).sfc"

This creates the ordinary native/ff6/assets/game.dat plus retranslation.dat. Build normally with FF6_DATA enabled. The optional sidecar is packaged alongside the original asset file. Without the sidecar the game uses the stock localization.

## First-launch/setup builds

Build the fork normally. Let its original first-launch setup generate game.dat using the clean original ROMs. Then use the text importer on that exact generated file:

    python native/ff6/tools/retranslate.py "path/to/data/game.dat" "Final Fantasy VI - Retranslated (v1.4).sfc"

Place retranslation.dat next to game.dat (the default output location). Restart. The game verifies that the sidecar matches that particular original data file, verifies its section structure and English text offsets, and compares all Japanese and non-text sections byte for byte. Incompatible sidecars are ignored. After changing base assets, regenerate the sidecar. Delete retranslation.dat to return to the original localization.

## Scope and limitations

The importer covers the original field dialogue, map titles, enemy/battle/scene messages, item, rare-item, spell, lore, SwordTech, Blitz, esper and esper bonus descriptions, and 17 name tables (characters, items, spells, espers, attacks, Magitek, lore, summon attacks, dances, SwordTech, enemy attacks, monsters, commands, statuses, item types, rare items, esper bonuses). It preserves original item/spell icon bytes, the original font and compression dictionary; it expands custom ligatures, fits names into the native fixed-width fields, and reflows overlong descriptions. Some names are shortened. The native Sprint Shoes tutorial changes, GBA-specific entries and native-only additions are preserved. Hardcoded engine UI labels, placed menu layouts/text, and text implemented as code/graphics are not overridden. Custom SNES assembly changes are not imported.

This was tested with the supplied headerless v1.4 ROM (MD5 bfb669cfdfb86574fefc0e2e8c66106b) and the base pack generated from the US Rev 1 and Japanese cartridges. This is not a full gameplay or cross-platform test. GBA/PS1 optional paths remain unmodified; bonus-ROM generation has not been tested with actual bonus ROMs.
