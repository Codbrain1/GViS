#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstdint>
#include <algorithm>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

#pragma pack(push, 1)
struct PayloadFooter {
    char magic[8];
    std::uint64_t installerOffset;
    std::uint64_t installerSize;
    std::uint64_t repositoryOffset;
    std::uint64_t repositorySize;
};
#pragma pack(pop)

constexpr char FooterMagic[] = "GVISUPD1";

bool readFooter(const fs::path &self, PayloadFooter &footer)
{
    std::ifstream input(self, std::ios::binary);
    if (!input) {
        return false;
    }

    input.seekg(-static_cast<std::streamoff>(sizeof(PayloadFooter)), std::ios::end);
    input.read(reinterpret_cast<char *>(&footer), sizeof(footer));
    return input && std::memcmp(footer.magic, FooterMagic, sizeof(FooterMagic) - 1) == 0;
}

bool extractPayload(const fs::path &self, std::uint64_t offset, std::uint64_t size,
                    const fs::path &destination)
{
    std::ifstream input(self, std::ios::binary);
    std::ofstream output(destination, std::ios::binary | std::ios::trunc);
    if (!input || !output) {
        return false;
    }

    input.seekg(static_cast<std::streamoff>(offset));
    std::vector<char> buffer(1024 * 1024);
    while (size > 0) {
        const auto chunk = static_cast<std::streamsize>(std::min<std::uint64_t>(size, buffer.size()));
        input.read(buffer.data(), chunk);
        if (input.gcount() != chunk) {
            return false;
        }
        output.write(buffer.data(), chunk);
        if (!output) {
            return false;
        }
        size -= static_cast<std::uint64_t>(chunk);
    }
    return true;
}

bool extractRepository(const fs::path &self, std::uint64_t offset, std::uint64_t size,
                       const fs::path &destination)
{
    std::ifstream input(self, std::ios::binary);
    if (!input) {
        return false;
    }
    input.seekg(static_cast<std::streamoff>(offset));

    char magic[8];
    std::uint32_t fileCount = 0;
    input.read(magic, sizeof(magic));
    input.read(reinterpret_cast<char *>(&fileCount), sizeof(fileCount));
    if (!input || std::memcmp(magic, "GVISREP1", sizeof(magic)) != 0) {
        return false;
    }

    std::uint64_t consumed = sizeof(magic) + sizeof(fileCount);
    for (std::uint32_t index = 0; index < fileCount; ++index) {
        std::uint32_t pathSize = 0;
        std::uint64_t fileSize = 0;
        input.read(reinterpret_cast<char *>(&pathSize), sizeof(pathSize));
        input.read(reinterpret_cast<char *>(&fileSize), sizeof(fileSize));
        consumed += sizeof(pathSize) + sizeof(fileSize);
        if (!input || pathSize == 0 || pathSize > 4096 || consumed + pathSize + fileSize > size) {
            return false;
        }

        std::string relativePath(pathSize, '\0');
        input.read(relativePath.data(), static_cast<std::streamsize>(pathSize));
        consumed += pathSize;
        const fs::path outputPath = destination / fs::u8path(relativePath);
        fs::create_directories(outputPath.parent_path());
        std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
        if (!input || !output) {
            return false;
        }

        std::vector<char> buffer(1024 * 1024);
        std::uint64_t remaining = fileSize;
        while (remaining > 0) {
            const auto chunk = static_cast<std::streamsize>(
                std::min<std::uint64_t>(remaining, buffer.size()));
            input.read(buffer.data(), chunk);
            if (input.gcount() != chunk) {
                return false;
            }
            output.write(buffer.data(), chunk);
            if (!output) {
                return false;
            }
            remaining -= static_cast<std::uint64_t>(chunk);
            consumed += static_cast<std::uint64_t>(chunk);
        }
    }
    return consumed == size;
}

fs::path findMaintenanceTool()
{
    const wchar_t *programFiles = _wgetenv(L"ProgramFiles");
    if (programFiles) {
        const fs::path candidate = fs::path(programFiles) / L"GViS" / L"maintenancetool.exe";
        if (fs::exists(candidate)) {
            return candidate;
        }
    }

    const wchar_t *programFilesX86 = _wgetenv(L"ProgramFiles(x86)");
    if (programFilesX86) {
        const fs::path candidate = fs::path(programFilesX86) / L"GViS" / L"maintenancetool.exe";
        if (fs::exists(candidate)) {
            return candidate;
        }
    }

    const wchar_t *uninstallPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    const HKEY roots[] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER};
    const REGSAM views[] = {KEY_WOW64_64KEY, KEY_WOW64_32KEY};
    for (const HKEY root : roots) {
        for (const REGSAM view : views) {
            HKEY uninstallKey = nullptr;
            if (RegOpenKeyExW(root, uninstallPath, 0, KEY_READ | view, &uninstallKey) != ERROR_SUCCESS) {
                continue;
            }

            DWORD index = 0;
            wchar_t subkeyName[256];
            DWORD subkeyLength = std::size(subkeyName);
            while (RegEnumKeyExW(uninstallKey, index++, subkeyName, &subkeyLength, nullptr,
                                 nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                HKEY applicationKey = nullptr;
                if (RegOpenKeyExW(uninstallKey, subkeyName, 0, KEY_READ, &applicationKey) == ERROR_SUCCESS) {
                    wchar_t displayName[256];
                    DWORD displaySize = sizeof(displayName);
                    wchar_t installLocation[MAX_PATH];
                    DWORD locationSize = sizeof(installLocation);
                    const bool hasName = RegGetValueW(applicationKey, nullptr, L"DisplayName",
                                                      RRF_RT_REG_SZ, nullptr, displayName,
                                                      &displaySize) == ERROR_SUCCESS;
                    const bool hasLocation = RegGetValueW(applicationKey, nullptr, L"InstallLocation",
                                                          RRF_RT_REG_SZ, nullptr, installLocation,
                                                          &locationSize) == ERROR_SUCCESS;
                    RegCloseKey(applicationKey);
                    if (hasName && hasLocation && wcsstr(displayName, L"GViS") != nullptr) {
                        const fs::path candidate = fs::path(installLocation) / L"maintenancetool.exe";
                        if (fs::exists(candidate)) {
                            RegCloseKey(uninstallKey);
                            return candidate;
                        }
                    }
                }
                subkeyLength = std::size(subkeyName);
            }
            RegCloseKey(uninstallKey);
        }
    }
    return {};
}

bool isElevated()
{
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }

    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const bool result = GetTokenInformation(token, TokenElevation, &elevation,
                                            sizeof(elevation), &size) && elevation.TokenIsElevated;
    CloseHandle(token);
    return result;
}

bool relaunchElevated(const fs::path &self)
{
    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.lpVerb = L"runas";
    execute.lpFile = self.c_str();
    execute.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&execute) != FALSE;
}

bool launchAndWait(const fs::path &program, const std::wstring &arguments)
{
    std::wstring commandLine = L"\"" + program.wstring() + L"\"";
    if (!arguments.empty()) {
        commandLine += L" " + arguments;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::vector<wchar_t> mutableCommand(commandLine.begin(), commandLine.end());
    mutableCommand.push_back(L'\0');
    const BOOL started = CreateProcessW(nullptr, mutableCommand.data(), nullptr, nullptr, FALSE,
                                        0, nullptr, nullptr, &startup, &process);
    if (!started) {
        return false;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

int showError(const wchar_t *message)
{
    MessageBoxW(nullptr, message, L"GViS", MB_OK | MB_ICONERROR);
    return 1;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    wchar_t selfBuffer[MAX_PATH];
    const DWORD selfLength = GetModuleFileNameW(nullptr, selfBuffer, MAX_PATH);
    if (selfLength == 0 || selfLength == MAX_PATH) {
        return showError(L"Не удалось определить путь установщика.");
    }

    const fs::path self(selfBuffer);
    if (!isElevated()) {
        if (!relaunchElevated(self)) {
            return showError(L"Для установки нужны права администратора.");
        }
        return 0;
    }

    PayloadFooter footer{};
    if (!readFooter(self, footer)) {
        return showError(L"Установщик повреждён: отсутствуют данные пакета.");
    }

    const fs::path temporaryDirectory = fs::temp_directory_path() / L"GViS-Setup";
    std::error_code error;
    fs::create_directories(temporaryDirectory, error);
    if (error) {
        return showError(L"Не удалось создать временную папку установщика.");
    }

    const fs::path repository = temporaryDirectory / L"repository";
    const fs::path installer = temporaryDirectory / L"installer.exe";
    const fs::path maintenanceTool = findMaintenanceTool();

    if (!maintenanceTool.empty()) {
        if (!extractRepository(self, footer.repositoryOffset, footer.repositorySize, repository)) {
            return showError(L"Не удалось распаковать пакет обновления.");
        }

        std::wstring repositoryUrl = repository.wstring();
        std::replace(repositoryUrl.begin(), repositoryUrl.end(), L'\\', L'/');
        if (repositoryUrl.size() > 1 && repositoryUrl[1] == L':') {
            repositoryUrl.insert(0, L"file:///");
        }
        const std::wstring arguments = L"--add-temp-repository \"" + repositoryUrl +
                                       L"\" --start-updater";
        if (!launchAndWait(maintenanceTool, arguments)) {
            return showError(L"Не удалось запустить обновление GViS.");
        }
        fs::remove_all(temporaryDirectory, error);
        return 0;
    }

    if (!extractPayload(self, footer.installerOffset, footer.installerSize, installer)) {
        return showError(L"Не удалось распаковать установщик GViS.");
    }
    if (!launchAndWait(installer, L"")) {
        return showError(L"Не удалось запустить установку GViS.");
    }
    fs::remove_all(temporaryDirectory, error);
    return 0;
}
