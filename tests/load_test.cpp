// Loads the built DLL the way larp's mod loader does and unloads it again.
//   load_test.exe <path to larp-presence.dll>
#include <windows.h>

#include <cstdio>

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: load_test.exe <larp-presence.dll>\n");
        return 2;
    }
    wchar_t path[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, path, MAX_PATH);
    HMODULE dll = LoadLibraryW(path);
    if (!dll) {
        printf("load failed: %lu\n", GetLastError());
        return 1;
    }
    printf("loaded\n");
    Sleep(2500);  // the worker looks for the title and says so in the log
    printf("sleep done\n");
    FreeLibrary(dll);
    printf("unloaded\n");
    return 0;
}
