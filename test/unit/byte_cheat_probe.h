// Called only by the isolated Win32 core test. Look for the test pattern in
// serialized RAM, accounting for 68000 cores that store host-order words.
static bool hasCheatMarker(const std::vector<unsigned char>& data)
{
    const unsigned char marker[] = {0xD3,0x72,0xAB,0x64,0xC5,0x36,0xE7,0x58};
    const unsigned char swapped[] = {0x72,0xD3,0x64,0xAB,0x36,0xC5,0x58,0xE7};
    for (size_t i = 0; i + sizeof(marker) <= data.size(); ++i)
        if (!memcmp(&data[i], marker, sizeof(marker)) ||
            !memcmp(&data[i], swapped, sizeof(swapped))) return true;
    return false;
}

static void probeByteCheats(int frame)
{
    static std::vector<unsigned char> before;
    CheatManager *manager = CheatManager::instance();
    if (manager->list().size() != 1) return;
    if (frame == 118) {
        before.resize(retro_serialize_size());
        if (before.empty() || !retro_serialize(&before[0], before.size()) ||
            hasCheatMarker(before) || manager->list()[0].enabled) {
            before.clear();
            return;
        }
        manager->list()[0].enabled = true;
        manager->applyToCore();
    } else if (!before.empty()) {
        std::vector<unsigned char> after(before.size());
        bool saved = retro_serialize(&after[0], after.size());
        if (frame == 119) {
            manager->list()[0].enabled = false;
            manager->applyToCore();
            if (!saved || !hasCheatMarker(after) ||
                !retro_unserialize(&before[0], before.size())) before.clear();
        } else if (frame == 120 && saved && !hasCheatMarker(after)) {
            FILE *out = fopen("cheat-test.txt", "w");
            if (out) { fputs("PASS", out); fclose(out); }
        }
    }
}
