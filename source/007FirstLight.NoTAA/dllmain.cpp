
#include "stdafx.h"
#include "helper.hpp"
#include "memory.hpp"

HMODULE baseModule = GetModuleHandle(NULL);

#define wstr(s) L#s
#define wxstr(s) wstr(s)
#define _PROJECT_LOG_PATH _PROJECT_NAME L".log"

wchar_t exePath[_MAX_PATH] = { 0 };

// INI Variables
bool bDisableTAA;
bool bDisableJitter = false;

void ReadConfig(void)
{
    inipp::Ini<wchar_t> ini;

    LOG(_PROJECT_NAME " Built: " __TIME__ " @ " __DATE__ "\n");
    LOG(L"Game Name: %s\n", Memory::GetVersionProductName().c_str());
    LOG(L"Game Path: %s\n", exePath);

    std::wstring config_path = _PROJECT_NAME L".ini";
    std::wifstream iniFile(config_path);

    if (!iniFile)
    {
        LOG(L"Failed to load config file.\n");

        std::wstring ini_defaults = L"[Settings]\n"
                                    wstr(bDisableTAA)" = true\n"
                                    wstr(bDisableJitter)" = false";

        std::wofstream iniFile(config_path);
        iniFile << ini_defaults;

        bDisableTAA = true;
        bDisableJitter = false;
        LOG(L"Created default config file.\n");
    }
    else
    {
        ini.parse(iniFile);
        inipp::get_value(ini.sections[L"Settings"], wstr(bDisableTAA), bDisableTAA);
        inipp::get_value(ini.sections[L"Settings"], wstr(bDisableJitter), bDisableJitter);
    }

    LOG(L"%s: %s (%i)\n", wstr(bDisableTAA), GetBoolStr(bDisableTAA), bDisableTAA);
    LOG(L"%s: %s (%i)\n", wstr(bDisableJitter), GetBoolStr(bDisableJitter), bDisableJitter);
}

void DisableTAA(void)
{
    // Patch 1: TAA flag check.
    //   cmp BYTE PTR [rdi+0x2D4], r13b
    //   jne rel32            <- 6 bytes, replaced with NOPs
    // Verified: matches exactly once in the 1.4.x executable.
    if (bDisableTAA)
    {
        const unsigned char patch1[] = {
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90
        };

        WritePatchPattern(
            L"44 38 AF D4 02 00 00 0F 85 ?? ?? ?? ??",
            patch1,
            sizeof(patch1),
            L"Disable TAA",
            7
        );
    }

    // Patch 2: jitter.
    //   test <reg8>, <reg8>
    //   je   rel32           <- 0F 84 becomes 0F 85 (byte at offset 4)
    //   movzx eax, BYTE PTR [rsp+disp32]
    //
    // The game update changed the register (r14b -> r15b) and the stack
    // offset (0xCF -> 0xC6), which is why the old exact pattern stopped
    // matching. The register and stack offset are now wildcards, so the
    // pattern keeps working if the compiler shuffles them again.
    // The "45 84" prefix means test r8b-r15b; the register is the wildcard.
    if (bDisableJitter)
    {
        const unsigned char patch2[] = { 0x85 };

        WritePatchPattern(
            L"45 84 ?? 0F 84 ?? ?? ?? ?? 0F B6 84 24 ?? 00 00 00",
            patch2,
            sizeof(patch2),
            L"Disable Jitter",
            4
        );
    }
}

DWORD __stdcall Main(void*)
{
    bLoggingEnabled = false;

    wchar_t LogPath[_MAX_PATH] = { 0 };

    wcscpy_s(exePath, _countof(exePath), GetRunningPath(exePath));

    _snwprintf_s(
        LogPath,
        _countof(LogPath),
        _TRUNCATE,
        L"%s\\%s",
        exePath,
        L"" _PROJECT_LOG_PATH
    );

    LoggingInit(L"" _PROJECT_NAME, LogPath);

    ReadConfig();

    if (bDisableTAA || bDisableJitter)
        DisableTAA();

    LOG(L"Shutting down " wstr(fp_log) " file handle.\n");

    fclose(fp_log);

    return true;
}

BOOL APIENTRY DllMain(
    HMODULE hModule,
    DWORD ul_reason_for_call,
    LPVOID lpReserved
)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
    {
        CreateThread(NULL, 0, Main, 0, NULL, 0);
        break;
    }

    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }

    return TRUE;
}
