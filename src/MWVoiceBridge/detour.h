#pragma once

#include <windows.h>
#include <stdint.h>
#include <string.h>

struct InlineHook {
    uintptr_t target = 0;
    uint8_t original[16] = {};
    size_t len = 0;
    bool installed = false;

    bool Install(uintptr_t addr, void* detour, size_t patchLen) {
        if (installed || patchLen < 5 || patchLen > sizeof(original)) return false;
        target = addr;
        len = patchLen;
        memcpy(original, (const void*)addr, patchLen);

        DWORD oldProt = 0;
        if (!VirtualProtect((void*)addr, patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
            return false;
        }
        uint8_t* p = (uint8_t*)addr;
        p[0] = 0xE9; // JMP rel32
        int32_t rel = (int32_t)((uintptr_t)detour - (addr + 5));
        memcpy(p + 1, &rel, 4);
        for (size_t i = 5; i < patchLen; ++i) {
            p[i] = 0x90; // NOP
        }
        DWORD dummy = 0;
        VirtualProtect((void*)addr, patchLen, oldProt, &dummy);
        FlushInstructionCache(GetCurrentProcess(), (const void*)addr, patchLen);
        installed = true;
        return true;
    }

    void* CreateTrampoline() const {
        // Allocates executable stub: [original bytes] + [JMP target + len]
        uint8_t* stub = (uint8_t*)VirtualAlloc(nullptr, len + 5, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!stub) return nullptr;
        memcpy(stub, original, len);
        stub[len] = 0xE9;
        int32_t rel = (int32_t)((target + len) - ((uintptr_t)stub + len + 5));
        memcpy(stub + len + 1, &rel, 4);
        FlushInstructionCache(GetCurrentProcess(), stub, len + 5);
        return stub;
    }

    void Uninstall() {
        if (!installed) return;
        DWORD oldProt = 0;
        if (VirtualProtect((void*)target, len, PAGE_EXECUTE_READWRITE, &oldProt)) {
            memcpy((void*)target, original, len);
            DWORD dummy = 0;
            VirtualProtect((void*)target, len, oldProt, &dummy);
            FlushInstructionCache(GetCurrentProcess(), (const void*)target, len);
        }
        installed = false;
    }
};
