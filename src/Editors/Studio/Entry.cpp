#include "stdafx.h"

// Each editor owns its globals and links its own entry point in a private DLL.
extern "C" __declspec(dllexport) int WINAPI RunEditor(char* args)
{
    return WinMain(GetModuleHandleW(nullptr), nullptr, args, SW_SHOW);
}
