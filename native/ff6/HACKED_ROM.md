 # Retranslated v1.4 asset import

This branch adds an experimental offline importer for the expanded US Rev 0 Final Fantasy VI Retranslated v1.4 ROM. It does not execute or port the hack's custom SNES assembly. No official ROM digest is required for this importer, and setup accepts custom format-2 game.dat files without an official MD5 or stamp. Size, address, format, and bounds checks remain.

Run from the repository root:

```sh
python native/ff6/tools/convert_hacked.py "Final Fantasy VI - Retranslated (v1.4).sfc" "Final Fantasy VI (Japan).zip" --layout-reference "Final Fantasy III (USA) (Rev 1).zip" --allow-original-fallback
```

The output is native/ff6/assets/game.dat. For a rebuilt setup-enabled application, install the file as data/game.dat in its configured data folder. The stock upstream executable does not accept this custom file. The original setup ROM picker and preservation tools still use their own original-ROM validation; use the offline importer instead.

The Japanese cartridge provides the Japanese localization and Japanese-only tables. The optional clean US fallback is necessary for v1.4's incompatible item, gear and shop menu text and gear placement routines. The importer reports all fallbacks; omitting the fallback flags makes it fail instead of silently substituting original assets. Expanded names are clipped to the engine's fixed field widths. GBA/PS1 assets and the hack's custom executable code are not imported. Asset generation is experimental; successful serialization is not evidence of gameplay compatibility. Keep backups of existing game.dat and save files.
