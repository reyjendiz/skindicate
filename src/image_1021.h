#pragma once
// Is the game VISE reports build 1.0.2.1? It is when its own size and stamp say so, as before. A native wrapper (Tequila Native)
// keeps the game's image untouched and adds sections behind it, so the reported size is larger; then the wrapper's own
// record of the original has to name exactly this build, and its sections have to start right behind the original image.
#include "sdk_vise.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstring>
#include <cwchar>

inline bool image_is_1021(const vise_target_image_info_v1& im) {
    constexpr uint32_t kSize = 0xB06D000, kStamp = 0x6AF783D4;
    if (!im.base_address || im.coff_timestamp != kStamp) return false;
    if (im.image_size == kSize) return true;
    if (im.image_size < kSize || im.image_size > kSize + 0x1000000ull) return false;
    __try {
        auto base = reinterpret_cast<const char*>(im.base_address);
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x800) return false;
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt->FileHeader.TimeDateStamp != kStamp || nt->OptionalHeader.SizeOfImage != im.image_size) return false;
        auto s = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections && i < 32; i++) {
            if (memcmp(s[i].Name, ".pcdata", 8)) continue;
            // "HUSTLER2", 32 bytes of hash, the original image base (8), the original image size (4)
            uint64_t origin; uint32_t size;
            if (s[i].VirtualAddress != kSize || im.image_size - kSize < 52 || memcmp(base + kSize, "HUSTLER2", 8)) return false;
            memcpy(&origin, base + kSize + 40, 8); memcpy(&size, base + kSize + 48, 4);
            return origin == 0x140000000 && size == kSize;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}

// Settings stay in the plugins folder even when the plugin itself is loaded from <root>\packages\<id>\plugins.
inline void settings_folder(wchar_t* file) {   // full path of the plugin, changed in place, never longer
    wchar_t* cut = nullptr;
    for (wchar_t* p = file; (p = wcsstr(p, L"\\packages\\")) != nullptr; ++p) cut = p;
    const wchar_t* name = wcsrchr(file, L'\\');
    if (!cut || !name) return;
    wchar_t tail[MAX_PATH]; wcscpy_s(tail, name);
    wmemcpy(cut, L"\\plugins", 8); wmemcpy(cut + 8, tail, wcslen(tail) + 1);
}
