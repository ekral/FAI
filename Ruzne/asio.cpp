#include <windows.h>
#include <iostream>
#include <vector>
#include <string>

struct AsioDriverInfo {
    std::wstring name;
    CLSID clsid;
};

std::vector<AsioDriverInfo> GetAsioDrivers() {
    std::vector<AsioDriverInfo> drivers;
    HKEY hAsioKey;

    // Otevření hlavní ASIO větve (KEY_WOW64_64KEY zajistí čtení 64bit registrů i z 32bit aplikace, pokud je třeba)
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASIO", 0, KEY_READ, &hAsioKey) != ERROR_SUCCESS) {
        return drivers;
    }

    WCHAR subKeyName[256];
    DWORD index = 0;
    DWORD subKeyLen = 256;

    // Procházení všech podklíčů (jednotlivých ovladačů)
    while (RegEnumKeyExW(hAsioKey, index, subKeyName, &subKeyLen, NULL, NULL, NULL, NULL) == ERROR_SUCCESS) {
        HKEY hDriverKey;
        if (RegOpenKeyExW(hAsioKey, subKeyName, 0, KEY_READ, &hDriverKey) == ERROR_SUCCESS) {
            WCHAR clsidStr[64];
            DWORD dataSize = sizeof(clsidStr);
            DWORD type = 0;

            // Čtení hodnoty "CLSID"
            if (RegQueryValueExW(hDriverKey, L"CLSID", NULL, &type, (LPBYTE)clsidStr, &dataSize) == ERROR_SUCCESS && type == REG_SZ) {
                CLSID clsid;
                // Převod textového GUID "{XXXXXXXX-XXXX-...}" na strukturu CLSID
                if (SUCCEEDED(CLSIDFromString(clsidStr, &clsid))) {
                    AsioDriverInfo info;
                    info.name = subKeyName; // Volitelně lze načíst i hodnotu "Description"
                    info.clsid = clsid;
                    drivers.push_back(info);
                }
            }
            RegCloseKey(hDriverKey);
        }
        index++;
        subKeyLen = 256; // Reset délky před další iterací
    }

    RegCloseKey(hAsioKey);
    return drivers;
}

int main() {
    auto drivers = GetAsioDrivers();
    for (const auto& drv : drivers) {
        std::wcout << L"Nalezen ovladac: " << drv.name << std::endl;
    }
    return 0;
}
