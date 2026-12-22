/* Include once in each libretro adapter after defining ljh_byte_valid and
 * ljh_byte_write. Addresses are emulated CPU addresses, never host pointers. */
#ifndef LIANGJH_BYTE_CHEATS_H
#define LIANGJH_BYTE_CHEATS_H
#include <stdlib.h>

typedef struct {
    unsigned cpu, address, value;
} LjhByteWrite;

typedef struct LjhCheat {
    unsigned index, count;
    LjhByteWrite writes[32];
    struct LjhCheat *next;
} LjhCheat;

static LjhCheat *ljh_cheats;

static void ljh_skip_spaces(const char **p)
{
    while (**p == ' ' || **p == '\t') ++*p;
}

static int ljh_hex(const char **p, unsigned *out)
{
    unsigned n = 0, digits = 0;
    ljh_skip_spaces(p);
    if (**p == '0' && ((*p)[1] == 'x' || (*p)[1] == 'X')) *p += 2;
    for (;;) {
        char c = **p;
        unsigned d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else break;
        if (++digits > 8) return 0;
        n = n * 16 + d;
        ++*p;
    }
    ljh_skip_spaces(p);
    *out = n;
    return digits != 0;
}

/* [cpu:]address:value, joined with '+'. Validate the whole group before
 * publishing it so a malformed second write cannot leave a partial patch. */
static int ljh_parse_cheat(const char *p, LjhCheat *group)
{
    group->count = 0;
    if (!p) return 0;
    for (;;) {
        LjhByteWrite *w;
        if (group->count == sizeof(group->writes) / sizeof(group->writes[0])) return 0;
        w = &group->writes[group->count++];
        w->cpu = 0;
        if (!ljh_hex(&p, &w->address) || *p != ':') return 0;
        ++p;
        if (!ljh_hex(&p, &w->value)) return 0;
        if (*p == ':') {
            ++p;
            w->cpu = w->address;
            w->address = w->value;
            if (!ljh_hex(&p, &w->value)) return 0;
        }
        if (w->value > 255 || !ljh_byte_valid(w->cpu, w->address)) return 0;
        if (!*p) return 1;
        if (*p != '+') return 0;
        ++p;
    }
}

#ifdef __cplusplus
extern "C"
#endif
int ljh_cheat_valid(const char *code)
{
    LjhCheat group;
    return ljh_parse_cheat(code, &group);
}

void retro_cheat_reset(void)
{
    while (ljh_cheats) {
        LjhCheat *old = ljh_cheats;
        ljh_cheats = old->next;
        free(old);
    }
}

void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    LjhCheat **slot = &ljh_cheats;
    LjhCheat *entry;
    while (*slot && (*slot)->index < index) slot = &(*slot)->next;
    if (*slot && (*slot)->index == index) {
        entry = *slot;
        *slot = entry->next;
        free(entry);
    }
    if (!enabled) return;
    entry = (LjhCheat *)malloc(sizeof(*entry));
    if (!entry) return;
    if (!ljh_parse_cheat(code, entry)) {
        free(entry);
        return;
    }
    entry->index = index;
    entry->next = *slot;
    *slot = entry;
}

static void ljh_apply_cheats(void)
{
    const LjhCheat *group;
    for (group = ljh_cheats; group; group = group->next) {
        unsigned i;
        for (i = 0; i < group->count; ++i) {
            const LjhByteWrite *w = &group->writes[i];
            ljh_byte_write(w->cpu, w->address, w->value);
        }
    }
}
#endif
