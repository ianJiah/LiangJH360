/* gcc -std=c99 -Wall -Wextra -pedantic test/unit/byte_cheats.c -o build/byte_cheats.exe */
#include <assert.h>
#include <stdbool.h>
#include <string.h>

static unsigned char ram[2][256];
static int ljh_byte_valid(unsigned cpu, unsigned address)
{
    return cpu < 2 && address < 256;
}
static void ljh_byte_write(unsigned cpu, unsigned address, unsigned value)
{
    assert(ljh_byte_valid(cpu, address));
    ram[cpu][address] = (unsigned char)value;
}
#include "../../include/liangjh/byte_cheats.h"

int main(void)
{
    unsigned i;
    char group[256] = "";
    const char *bad[] = {NULL, "", ":", "-1:1", "1:100", "100:00", "1:2:3:4",
                         "0:0x", "1:1+", "1:1+2:10:1", "1:1junk", "100000000:1"};
    for (i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i)
        assert(!ljh_cheat_valid(bad[i]));
    for (i = 0; i < 32; ++i) strcat(group, i ? "+1:1" : "1:1");
    assert(ljh_cheat_valid(group));
    assert(!ljh_cheat_valid(strcat(group, "+1:1")));

    retro_cheat_set(9, true, "0xFF:0xab + 1:00:FF");
    retro_cheat_set(2, true, "FF:BB+00:01");
    ljh_apply_cheats();
    assert(ram[0][255] == 0xab && ram[1][0] == 255 && ram[0][0] == 1);
    ram[0][255] = 0;
    ljh_apply_cheats();
    assert(ram[0][255] == 0xab);
    retro_cheat_set(9, false, NULL);
    retro_cheat_set(2, true, "FF:DD");
    memset(ram, 0, sizeof(ram));
    ljh_apply_cheats();
    assert(ram[0][255] == 0xdd && !ram[1][0] && !ram[0][0]);
    retro_cheat_set(2, true, "FF:AA+100:BB");
    ljh_apply_cheats();
    assert(ram[0][255] == 0xdd);
    retro_cheat_set(0, true, "FF:AA");
    retro_cheat_reset();
    retro_cheat_reset();
    ljh_apply_cheats();
    assert(ram[0][255] == 0xdd);
    return 0;
}
