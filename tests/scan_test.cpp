// Offline check of the parts that can be checked without running the game:
// the title image is recognised, the natives table is found, and the handler
// the hook would patch has the expected prologue.
//
//   scan_test.exe "C:\path\to\game_scarlett_master.exe"
#include "../src/game.h"
#include "../src/log.h"
#include "../src/mem.h"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

struct Want {
    uint64_t hash;
    const char* name;
};

static const Want kWant[] = {
    {0x6471F11FF69D8A77ull, "PLAYER_PED_ID"},
    {0x26A8372BB81C7A4Full, "GET_PLAYER_INDEX"},
    {0x6BB683FC651CCE47ull, "_GET_PLAYER_CHARACTER_HASH"},
    {0x6C660BB25792A0F9ull, "GET_ENTITY_COORDS"},
    {0xE5D157829F6B52FEull, "GET_VEHICLE_PED_IS_USING"},
    {0xB9A1D69F41F0839Eull, "GET_VEHICLE_CLASS"},
    {0x5ACC207E04945AEFull, "GET_ENTITY_SPEED"},
    {0xF6740262543ACD06ull, "GET_PLAYER_WANTED_LEVEL"},
    {0x9959D871B7A60E03ull, "IS_PED_IN_COMBAT"},
    {0xED6A4B3D621CD89Cull, "IS_PED_SWIMMING"},
    {0x7030AF245D52AA90ull, "_IS_PED_MOBILE_PHONE_ACTIVE"},
    {0x5729033625EDA6F2ull, "IS_CUTSCENE_PLAYING"},
    {0xAD6886E212DF34E0ull, "IS_PLAYER_SWITCH_IN_PROGRESS"},
    {0xA62271C0366ECBA9ull, "_HAS_ROUTE_IN_GPS_SLOT"},
    {0x249A764B1F4692DBull, "_GET_LAST_END_POINT_OF_ROUTE_IN_GPS_SLOT"},
    {0x606094A750936A9Aull, "_IS_MISSION_HUD_SECTION_VISIBLE"},
    {0x465FE2ABC5781BB4ull, "GET_CURRENT_PED_WEAPON"},
    {0x1BBEF7CF5A536B85ull, "_IS_WEAPON_A_FISHING_ROD"},
    {0xF5C1568E3496F097ull, "IS_PED_ARMED"},
    {0xD0D3FDB70A5FEE95ull, "FLOW_FLAG (unnamed in the database)"},
};

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: scan_test.exe <game_scarlett_master.exe>\n");
        return 2;
    }
    wchar_t exe[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, exe, MAX_PATH);

    vp::log_open(false);
    HMODULE image = LoadLibraryExW(exe, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!image) {
        printf("could not map the exe (error %lu)\n", GetLastError());
        return 2;
    }

    vp::GameImage g;
    std::string why;
    if (!vp::game_locate(g, why)) {
        printf("game_locate failed: %s\n", why.c_str());
        return 1;
    }
    printf("image   base %#llx, size %#x, .text rva %#x size %#x\n", (unsigned long long)g.base,
           g.size_of_image, g.text_rva, g.text_size);

    size_t count = 0;
    if (!vp::natives_scan(g, count)) {
        printf("natives_scan found nothing\n");
        return 1;
    }
    printf("natives %zu hashes\n", count);

    if (argc > 3 && std::string(argv[2]) == "--dump") {
        FILE* f = fopen(argv[3], "wb");
        if (!f) return 2;
        for (const auto& kv : vp::natives_all()) {
            fprintf(f, "%016llx %08llx\n", (unsigned long long)kv.first,
                    (unsigned long long)(kv.second - g.base));
        }
        fclose(f);
        printf("dumped %zu rows to %s\n", vp::natives_all().size(), argv[3]);
        FreeLibrary(image);
        return 0;
    }

    int missing = 0;
    for (const Want& w : kWant) {
        const bool known = vp::native_known(w.hash);
        if (!known) missing++;
        printf("  %s %-44s %#018llx\n", known ? "ok  " : "MISS", w.name, (unsigned long long)w.hash);
    }

    printf("handlers (rva):\n");
    for (const Want& w : kWant) {
        uintptr_t at = 0;
        if (vp::native_address(w.hash, at) && at > g.base) {
            printf("  %#010llx  %-44s rva %#llx\n", (unsigned long long)w.hash, w.name,
                   (unsigned long long)(at - g.base));
        }
    }

    // The prologue of the handler the hook replaces.
    const uint8_t want[8] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x83};
    uint8_t head[8] = {0};
    bool ok_prologue = false;
    if (vp::native_known(0x6471F11FF69D8A77ull)) {
        // Recover the handler address through a scan of the same table.
        // (native_known only says the hash is bound; the address is what the
        // hook patches, so check the bytes through the public call.)
        uintptr_t at = 0;
        if (vp::native_address(0x6471F11FF69D8A77ull, at) && vp::read_mem(at, head, 8)) {
            ok_prologue = memcmp(head, want, 8) == 0;
            printf("hook site %#llx: %02x %02x %02x %02x %02x %02x %02x %02x (%s)\n", (unsigned long long)at,
                   head[0], head[1], head[2], head[3], head[4], head[5], head[6], head[7],
                   ok_prologue ? "matches the expected prologue" : "UNEXPECTED");
        }
    }
    if (missing) printf("%d wanted hashes are missing\n", missing);
    if (!ok_prologue) missing++;

    FreeLibrary(image);
    return missing ? 1 : 0;
}
