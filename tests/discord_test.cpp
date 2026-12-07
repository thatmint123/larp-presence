// End-to-end check of the Discord IPC client against tools/mock_discord.py.
#include "../src/discord.h"
#include "../src/log.h"
#include "../src/presence.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    vp::set_home(L".");
    vp::log_open(true);
    vp::Discord d;
    if (!d.connect("123456789012345678")) {
        printf("discord_test: could not connect to the mock client\n");
        return 1;
    }
    const std::string activity =
        "{\"details\":\"Jason · Chapter 2\",\"state\":\"Fishing · Little Cuba, West Vice Dale County\","
        "\"timestamps\":{\"start\":1700000000},\"assets\":{\"large_image\":\"jason\",\"large_text\":\"Jason\","
        "\"small_image\":\"fishing\",\"small_text\":\"Fishing\"}}";
    for (int i = 0; i < 3; i++) {
        if (!d.set_activity(activity)) {
            printf("discord_test: set_activity failed\n");
            return 1;
        }
        d.pump();
        Sleep(100);
    }
    d.clear_activity();
    printf("discord_test: sent handshake and 4 frames\n");
    return 0;
}
