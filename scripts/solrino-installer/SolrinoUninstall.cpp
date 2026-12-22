// Solrino's uninstaller. The setup puts it in the install folder as
// "Uninstall Solrino.exe" and points Installed apps at it.
//
// It removes the app files, shortcuts and the Installed apps entry. Your
// settings in %APPDATA%\Solrino are kept, so a reinstall picks them up.
//
// Plain Windows calls, nothing hidden: it never copies itself or starts another
// program. An earlier version did, and antivirus programs took it for malware.
//
// Test switch: --quiet, no questions and no messages.

#include <Windows.h>
#include <ShlObj.h>
#include <TlHelp32.h>

#include <string>
#include <string_view>

namespace {

constexpr auto TITLE = L"Solrino";
constexpr auto UNINSTALL_KEY =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Solrino";

bool quiet = false;

int say(const std::wstring &text, UINT type)
{
    return quiet ? IDYES : MessageBoxW(nullptr, text.c_str(), TITLE, type);
}

std::wstring programPath(HANDLE process)
{
    std::wstring path(32768, L'\0');
    auto size = DWORD(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &size))
    {
        return {};
    }
    path.resize(size);
    return path;
}

bool isRunningFrom(const std::wstring &folder)
{
    const auto app = folder + L"\\Solrino.exe";
    const auto list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    bool found = false;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (auto more = Process32FirstW(list, &entry); more && !found;
         more = Process32NextW(list, &entry))
    {
        if (_wcsicmp(entry.szExeFile, L"Solrino.exe") != 0)
        {
            continue;
        }
        if (auto *process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                        FALSE, entry.th32ProcessID))
        {
            found = _wcsicmp(programPath(process).c_str(), app.c_str()) == 0;
            CloseHandle(process);
        }
    }
    CloseHandle(list);
    return found;
}

/// Deletes everything in the folder but `keep`, and the folder too if it's
/// empty then. Links to other folders are removed, not followed.
void deleteFolder(const std::wstring &folder, const std::wstring &keep)
{
    WIN32_FIND_DATAW entry;
    auto *search = FindFirstFileW((folder + L"\\*").c_str(), &entry);
    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            const std::wstring_view name = entry.cFileName;
            if (name == L"." || name == L"..")
            {
                continue;
            }
            const auto path = folder + L"\\" + entry.cFileName;
            const bool isFolder =
                (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            const bool isLink =
                (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
            if (isFolder && !isLink)
            {
                deleteFolder(path, keep);
            }
            else if (isFolder)
            {
                RemoveDirectoryW(path.c_str());
            }
            else if (_wcsicmp(path.c_str(), keep.c_str()) != 0)
            {
                if ((entry.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0)
                {
                    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                }
                DeleteFileW(path.c_str());
            }
        } while (FindNextFileW(search, &entry));
        FindClose(search);
    }
    RemoveDirectoryW(folder.c_str());
}

void deleteShortcut(const KNOWNFOLDERID &place)
{
    PWSTR folder = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(place, 0, nullptr, &folder)))
    {
        DeleteFileW((std::wstring(folder) + L"\\Solrino.lnk").c_str());
    }
    CoTaskMemFree(folder);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE /*instance*/, HINSTANCE /*previous*/,
                    PWSTR /*arguments*/, int /*show*/)
{
    quiet = __argc > 1 && std::wstring_view(__wargv[1]) == L"--quiet";

    const auto self = programPath(GetCurrentProcess());
    const auto slash = self.find_last_of(L'\\');
    if (slash == std::wstring::npos)
    {
        return 1;
    }
    const auto folder = self.substr(0, slash);

    // Only ever a folder that holds Solrino, never anything else
    if (GetFileAttributesW((folder + L"\\Solrino.exe").c_str()) ==
        INVALID_FILE_ATTRIBUTES)
    {
        say(L"Solrino was not found in this folder.", MB_OK);
        return 1;
    }
    if (say(L"Remove Solrino from this computer?\n\n"
            L"Your settings stay in %APPDATA%\\Solrino.",
            MB_YESNO | MB_ICONQUESTION) != IDYES)
    {
        return 0;
    }
    if (isRunningFrom(folder))
    {
        say(L"Quit Solrino from its tray icon first, then try again.", MB_OK);
        return 1;
    }

    if (!quiet)
    {
        deleteShortcut(FOLDERID_Desktop);
        deleteShortcut(FOLDERID_Programs);
        RegDeleteTreeW(HKEY_CURRENT_USER, UNINSTALL_KEY);
    }

    // Being in the folder would keep it from being removed
    wchar_t temp[MAX_PATH + 1] = {};
    const bool haveTemp = GetTempPathW(MAX_PATH + 1, temp) != 0;
    if (haveTemp)
    {
        SetCurrentDirectoryW(temp);
    }
    deleteFolder(folder, self);

    // A running program can't delete itself. Moving it out lets the folder go,
    // and Windows clears the temp folder by itself.
    if (haveTemp &&
        MoveFileExW(self.c_str(),
                    (std::wstring(temp) + L"Solrino uninstaller.exe").c_str(),
                    MOVEFILE_REPLACE_EXISTING))
    {
        RemoveDirectoryW(folder.c_str());
    }

    if (GetFileAttributesW((folder + L"\\Solrino.exe").c_str()) !=
        INVALID_FILE_ATTRIBUTES)
    {
        say(L"Some files couldn't be removed. Restart your PC, then delete "
            L"this folder:\n" +
                folder,
            MB_OK | MB_ICONWARNING);
        return 1;
    }
    say(L"Solrino was removed.", MB_OK);
    return 0;
}
