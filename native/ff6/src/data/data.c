/* data.c: game.dat read and its sections handed out (data.h). The file's form is written by tools/convert/pack.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/data.h"
#include "data/own_files.h"
#include "system/print.h"

enum { NAME_BYTES = 40, FORMAT = 2 };

/* Which language a section is for. */
enum { FOR_BOTH, FOR_ENGLISH, FOR_JAPANESE };

/* The sections begin at multiples of 16 bytes, and so does malloc's memory on every 64-bit system. */
_Static_assert(sizeof(void *) == 8, "a 64-bit system");

typedef struct FileHeader { char magic[8]; u32 format, none, sections, bytes; } FileHeader;
typedef struct SectionHeader { char name[NAME_BYTES]; u32 language, element, count, at, bytes; } SectionHeader;

static u8 *file;
static u32 file_bytes;
static const FileHeader *header;
static const SectionHeader *sections;
static u32 looked_at;                  /* the section found last: the next one that is asked for is mostly the next */
static u32 language;                   /* FOR_ENGLISH or FOR_JAPANESE: whose sections are found */

static _Noreturn void give_up(const char *what, const char *name)
{
#ifdef FF6_SETUP
    static const char advice[] = "Delete the data folder and start the game again: it asks for your own files.";
#else
    static const char advice[] = "Make it from your own cartridges with tools/convert.py.";
#endif

    fprintf(stderr, "game.dat: %s%s%s\n%s\n", what, name[0] ? ": " : "", name, advice);
    exit(1);
}

static void read_file(void)
{
    OwnFile *from = own_file_open("game.dat");
    FileHeader first;

    if (from == NULL || own_file_read(from, &first, sizeof first) != sizeof first || memcmp(first.magic, "FF6DATA", 8) != 0) {
        give_up("missing, or not this game's", "");
    }
    if (first.format != FORMAT) {
        give_up("made for another version of the game", "");
    }
    file = malloc(first.bytes);
    if (file == NULL) {
        give_up("no memory", "");
    }
    file_bytes = first.bytes;
    memcpy(file, &first, sizeof first);
    if (own_file_read(from, file + sizeof first, file_bytes - sizeof first) != file_bytes - sizeof first) {
        give_up("cut short", "");
    }
    own_file_close(from);
    header = (const FileHeader *)file;
    sections = (const SectionHeader *)(file + sizeof *header);
}

/* Optional English localization. The original setup still validates and builds game.dat.
 * The sidecar is tied to those exact bytes, and cannot replace Japanese or non-text tables. */
static const char *const text_blocks[] = {
    "dialog_messages", "map_titles", "item_texts", "rare_item_texts", "spell_texts", "lore_texts",
    "swordtech_texts", "blitz_texts", "esper_texts", "esper_bonus_texts", "battle_messages", "enemy_texts", "scene_texts"
};
static const char *const text_names[] = {
    "character_names", "item_names", "spell_names", "esper_names", "attack_names", "magitek_names", "lore_names",
    "summon_act_names", "dance_names", "swordtech_act_names", "enemy_attack_names", "monster_names", "command_names",
    "state_names", "item_kind_names", "rare_item_names", "esper_bonus_names"
};

/* 1 for a variable-length body, 2 for its index or a fixed-width name, 0 otherwise. */
static int text_kind(const char *name)
{
    char starts[NAME_BYTES + 8];
    for (unsigned i = 0; i < COUNT(text_blocks); ++i) {
        if (strcmp(name, text_blocks[i]) == 0) return 1;
        snprintf(starts, sizeof starts, "%s.starts", text_blocks[i]);
        if (strcmp(name, starts) == 0) return 2;
    }
    for (unsigned i = 0; i < COUNT(text_names); ++i) {
        if (strcmp(name, text_names[i]) == 0) return 2;
    }
    return 0;
}

static const SectionHeader *effective_section(const FileHeader *h, const char *name, u32 lang)
{
    const SectionHeader *table = (const SectionHeader *)((const u8 *)h + sizeof *h);
    const SectionHeader *found = NULL;
    for (u32 i = 0; i < h->sections; ++i) {
        if ((table[i].language == FOR_BOTH || table[i].language == lang) && strcmp(table[i].name, name) == 0) {
            if (found != NULL) return NULL;
            found = &table[i];
        }
    }
    return found;
}

static bool valid_pack(const FileHeader *h)
{
    if (memcmp(h->magic, "FF6DATA", 8) != 0 || h->format != FORMAT || h->none != 0 ||
        h->bytes < sizeof *h || h->sections == 0 || h->sections > (h->bytes - sizeof *h) / sizeof(SectionHeader)) return false;
    const SectionHeader *table = (const SectionHeader *)((const u8 *)h + sizeof *h);
    size_t end = sizeof *h + h->sections * sizeof *table;
    for (u32 i = 0; i < h->sections; ++i) {
        const SectionHeader *s = &table[i];
        if (memchr(s->name, 0, NAME_BYTES) == NULL || s->language > FOR_JAPANESE || !s->element ||
            (u64)s->element * s->count != s->bytes || s->at % 16 || s->at < end ||
            s->at > h->bytes || s->bytes > h->bytes - s->at) return false;
    }
    return true;
}

static bool same_section(const FileHeader *a, const SectionHeader *x, const FileHeader *b, const SectionHeader *y)
{
    return x->element == y->element && x->count == y->count && x->bytes == y->bytes &&
        memcmp((const u8 *)a + x->at, (const u8 *)b + y->at, x->bytes) == 0;
}

static bool compatible_text(const FileHeader *base, const FileHeader *mod)
{
    if (!valid_pack(base) || !valid_pack(mod)) return false;
    const SectionHeader *original = (const SectionHeader *)((const u8 *)base + sizeof *base);
    const SectionHeader *candidate = (const SectionHeader *)((const u8 *)mod + sizeof *mod);
    for (u32 i = 0; i < base->sections; ++i) {
        for (u32 lang = FOR_ENGLISH; lang <= FOR_JAPANESE; ++lang) {
            if (original[i].language != FOR_BOTH && original[i].language != lang) continue;
            const SectionHeader *s = effective_section(mod, original[i].name, lang);
            if (s == NULL) return false;
            int kind = lang == FOR_ENGLISH ? text_kind(s->name) : 0;
            if (!kind) {
                if (!same_section(base, &original[i], mod, s)) return false;
            } else if (s->element != original[i].element || (kind == 2 && s->count != original[i].count)) return false;
        }
    }
    for (u32 i = 0; i < mod->sections; ++i) {
        for (u32 lang = FOR_ENGLISH; lang <= FOR_JAPANESE; ++lang) {
            if (candidate[i].language != FOR_BOTH && candidate[i].language != lang) continue;
            if (effective_section(base, candidate[i].name, lang) == NULL ||
                effective_section(mod, candidate[i].name, lang) != &candidate[i]) return false;
        }
    }
    for (unsigned i = 0; i < COUNT(text_blocks); ++i) {
        char name[NAME_BYTES + 8];
        snprintf(name, sizeof name, "%s.starts", text_blocks[i]);
        const SectionHeader *s = effective_section(mod, name, FOR_ENGLISH);
        const SectionHeader *b = effective_section(mod, text_blocks[i], FOR_ENGLISH);
        if (s == NULL || b == NULL || s->element != 4 || s->count == 0 || b->element != 1) return false;
        const u32 *offsets = (const u32 *)((const u8 *)mod + s->at);
        if (offsets[0] != 0 || offsets[s->count - 1] != b->bytes) return false;
        for (u32 j = 1; j < s->count; ++j) {
            if (offsets[j] < offsets[j - 1]) return false;
            if (offsets[j] > offsets[j - 1] && ((const u8 *)mod)[b->at + offsets[j] - 1] != 0) return false;
        }
    }
    return true;
}

static void read_retranslation(void)
{
    typedef struct TranslationHeader { char magic[8]; u32 fingerprint, base_bytes; } TranslationHeader;
    OwnFile *from = own_file_open("retranslation.dat");
    if (from == NULL) return;
    TranslationHeader tag;
    FileHeader first;
    u8 *mod = NULL;
    u8 extra;
    if (own_file_read(from, &tag, sizeof tag) != sizeof tag || memcmp(tag.magic, "FF6TEXT", 8) != 0 ||
        tag.base_bytes != file_bytes || tag.fingerprint != print_of(file, file_bytes) ||
        own_file_read(from, &first, sizeof first) != sizeof first || first.bytes < sizeof first ||
        first.bytes > 256u * 1024u * 1024u) goto reject;
    mod = malloc(first.bytes);
    if (mod == NULL) goto reject;
    memcpy(mod, &first, sizeof first);
    if (own_file_read(from, mod + sizeof first, first.bytes - sizeof first) != first.bytes - sizeof first ||
        own_file_read(from, &extra, 1) != 0 || !compatible_text(header, (const FileHeader *)mod)) goto reject;
    own_file_close(from);
    free(file);
    file = mod;
    file_bytes = first.bytes;
    header = (const FileHeader *)file;
    sections = (const SectionHeader *)(file + sizeof *header);
    looked_at = 0;
    return;
reject:
    own_file_close(from);
    free(mod);
    fprintf(stderr, "retranslation.dat: incompatible with this game.dat; using original localization.\n");
}

static const SectionHeader *find(const char *name)
{
    for (u32 i = 0; i < header->sections; i++) {
        u32 n = (looked_at + i) % header->sections;

        if ((sections[n].language == FOR_BOTH || sections[n].language == language)
            && strncmp(sections[n].name, name, NAME_BYTES) == 0) {
            looked_at = n;
            return &sections[n];
        }
    }
    give_up("a section is missing", name);
}

const void *data_section(const char *name, size_t size, u32 count, u32 *found)
{
    const SectionHeader *section = find(name);

    if (section->element != size || (count != 0 && section->count != count)
        || (uint64_t)section->element * section->count != section->bytes) {
        give_up("a section is not of the form the game expects", name);
    }
    if (found != NULL) {
        *found = section->count;
    }
    return file + section->at;
}

const void *data_section_of(bool japanese, const char *name, size_t size, u32 count)
{
    u32 present = language;
    const void *section;

    language = japanese ? FOR_JAPANESE : FOR_ENGLISH;
    section = data_section(name, size, count, NULL);
    language = present;
    return section;
}

BlockSet data_blocks(const char *name, u32 count)
{
    char starts_name[NAME_BYTES + 8];
    BlockSet set;
    u32 starts;

    snprintf(starts_name, sizeof starts_name, "%s.starts", name);
    set.starts = data_section(starts_name, sizeof(u32), count == 0 ? 0 : count + 1, &starts);
    set.bytes = data_section(name, 1, 0, NULL);
    set.count = starts - 1;
    return set;
}

/* Every table that is not the same in both languages has its pointer set here; the others get the one they have. */
static void bind(void)
{
    data_bind_field_map();
    data_bind_field_objects();
    data_bind_field_events();
    data_bind_field_frame();
    data_bind_world_flight();
    data_bind_world_rides();
    data_bind_world_ground();
    data_bind_battle_rules();
    data_bind_battle_commands();
    data_bind_battle_script();
    data_bind_battle_flow();
    data_bind_btlgfx_anim_player();
    data_bind_btlgfx_anim_slots();
    data_bind_btlgfx_anim_screen();
    data_bind_btlgfx_acts();
    data_bind_btlgfx_effects();
    data_bind_btlgfx_enemies();
    data_bind_btlgfx_party();
    data_bind_btlgfx_menus();
    data_bind_btlgfx_targets();
    data_bind_btlgfx_windows();
    data_bind_ending_figures();
    data_bind_ending_scenes();
    data_bind_menu_core();
    data_bind_menu_items();
    data_bind_menu_gear();
    data_bind_menu_shops();
    data_bind_menu_party();
    data_bind_cutscene();
}

void data_language(bool in_japanese)
{
    language = in_japanese ? FOR_JAPANESE : FOR_ENGLISH;
    bind();
}

/* The sound's tables are bound once, as they are read on the audio thread. */
void data_load(bool in_japanese)
{
    read_file();
    read_retranslation();
    data_language(in_japanese);
    data_bind_sound();
    data_bind_bonus();
}

u32 data_size(void)
{
    return file_bytes;
}

const u8 *data_at(u32 place)
{
    return file + place;
}

bool data_holds(const u8 *at, u32 *place)
{
    uintptr_t from_start = (uintptr_t)at - (uintptr_t)file;

    *place = (u32)from_start;
    return from_start <= file_bytes;
}

u32 data_print(void)
{
    return print_of(file, file_bytes);
}
