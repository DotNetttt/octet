// Standalone CTR shortcut. YANBF reads a UTF-8 "sd:/..." path on launch.
// Protocol and setup: https://github.com/YANBForwarder/YANBF
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "nds.h"

extern const char nds_path[OCTET_PATH_BYTES];

static bool installed(void) {
    u64 id = YANBF_BOOTSTRAP_ID;
    AM_TitleInfo info = {0};
    if (R_FAILED(amInit())) return false;
    Result result = AM_GetTitleInfo(MEDIATYPE_NAND, 1, &id, &info);
    amExit();
    return R_SUCCEEDED(result) && info.titleID == id;
}

static bool readable(const char* path) {
    struct stat s;
    return stat(path, &s) == 0 && S_ISREG(s.st_mode) && s.st_size > 0;
}

static const char* prepare(void) {
    const size_t len = strnlen(nds_path, OCTET_PATH_BYTES);
    if (len < 6 || len == OCTET_PATH_BYTES || nds_path[0] != '/' ||
        strcasecmp(nds_path + len - 4, ".nds") || strstr(nds_path, "/../") ||
        strpbrk(nds_path, ":\\\r\n"))
        return "Invalid shortcut. Create it again in Octet.";

    char path[OCTET_PATH_BYTES + 5];
    snprintf(path, sizeof(path), "sdmc:%s", nds_path);
    if (!readable(path)) return "NDS file missing. Check its location on the SD card.";
    if (!readable("sdmc:" YANBF_LOADER) || !installed())
        return "Install the YANBF forwarder pack and bootstrap.cia.";

    FILE* file = fopen(YANBF_PATH_FILE, "wb");
    if (!file) return "Cannot open the YANBF path file.";
    bool ok = fputs("sd:", file) >= 0 && fwrite(nds_path, 1, len, file) == len;
    if (fclose(file) != 0 || !ok) return "Cannot write to the SD card.";
    return NULL;
}

int main(void) {
    const char* error = prepare();
    if (!error) {
        aptSetChainloader(YANBF_BOOTSTRAP_ID, MEDIATYPE_NAND);
        return 0;
    }
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);
    printf("\n  Octet | NDS\n\n%s\n\n%.*s\n\nPress START to exit.", error,
           OCTET_PATH_BYTES, nds_path);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gspWaitForVBlank();
    }
    gfxExit();
    return 1;
}
