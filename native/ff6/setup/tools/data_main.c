/* data_main.c: the setup's converter by itself, for making and checking a release (release/data.sh):
 *
 *   data US-ROM JAPANESE-ROM OUT.DAT [US-GBA-ROM JAPANESE-GBA-ROM]     writes game.dat and prints its MD5
 *
 * It is no part of the game. */
#include <stdbool.h>
#include <stdio.h>

#include "../convert/convert.h"
#include "../files.h"

static uint8_t *read_rom(const char *path, size_t bytes)
{
    size_t n = 0;
    uint8_t *rom = su_read_file(path, &n);

    if (rom != NULL && n == bytes) {
        return rom;
    }
    fprintf(stderr, "data: %s is no ROM of %lu bytes\n", path, (unsigned long)bytes);
    return NULL;
}

int main(int argc, char **argv)
{
    Cartridges from = { 0 };
    char why[512] = "", hex[33];
    uint8_t *data;
    size_t bytes = 0;
    bool whole;

    if (argc != 4 && argc != 6) {
        fprintf(stderr, "usage: data US-ROM JAPANESE-ROM OUT.DAT [US-GBA-ROM JAPANESE-GBA-ROM]\n");
        return 2;
    }
    from.english = read_rom(argv[1], CARTRIDGE_BYTES);
    from.japanese = read_rom(argv[2], CARTRIDGE_BYTES);
    whole = from.english != NULL && from.japanese != NULL;
    if (whole && argc == 6) {
        from.english_advance = read_rom(argv[4], ADVANCE_BYTES);
        from.japanese_advance = read_rom(argv[5], ADVANCE_BYTES);
        whole = from.english_advance != NULL && from.japanese_advance != NULL;
    }
    data = whole ? convert_cartridges(&from, &bytes, NULL, NULL, why, sizeof why) : NULL;
    if (data == NULL) {
        fprintf(stderr, "data: %s\n", why);
        return 1;
    }
    if (!su_write_file(argv[3], data, bytes)) {
        fprintf(stderr, "data: %s cannot be written\n", argv[3]);
        return 1;
    }
    su_md5_of(data, bytes, hex);
    printf("%s\n", hex);
    return 0;
}
