// Built only for Windows: JUCE goes by the end of this file's name.
#include "files/EmptyDrives.h"
#include "files/HomeFolder.h"
#include "files/RecycleBin.h"
#include "songfile/storage/Patience.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <lmcons.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <wtsapi32.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace iconsequence {

namespace {

using Microsoft::WRL::ComPtr;

// Windows can only delete this way on a thread that is set up for it.
class ShellThread {
public:
    ShellThread() : result(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)) {}
    ~ShellThread()
    {
        if (isReady())
            CoUninitialize();
    }
    ShellThread(const ShellThread&) = delete;
    ShellThread& operator=(const ShellThread&) = delete;

    bool isReady() const { return SUCCEEDED(result); }

private:
    const HRESULT result;
};

// Windows deletes a file for good when the bin does not take it, for example because recycling is switched off for
// the drive. It asks here just before, and an error is the answer that stops it. When a file is larger than the
// whole bin, Windows probably does not say here that it will not be recycled.
class OnlyIntoTheBin final : public IFileOperationProgressSink {
public:
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem*) override
    {
        return (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) != 0 ? S_OK : E_ABORT;
    }

    // It lives longer than the work that uses it, so nobody has to count.
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID wanted, void** found) override
    {
        const auto isThis = wanted == __uuidof(IFileOperationProgressSink) || wanted == __uuidof(IUnknown);
        *found = isThis ? this : nullptr;
        return isThis ? S_OK : E_NOINTERFACE;
    }

    // Nothing to say about the rest.
    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem*, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }
};

void askWindowsToRecycle(const std::filesystem::path& file)
{
    const ShellThread thread;
    OnlyIntoTheBin watcher;
    ComPtr<IShellItem> item;
    ComPtr<IFileOperation> work;
    DWORD advice = 0;
    constexpr DWORD withoutWindows = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOFX_EARLYFAILURE;
    const auto isPrepared =
        thread.isReady() &&
        SUCCEEDED(SHCreateItemFromParsingName(file.c_str(), nullptr, IID_PPV_ARGS(item.GetAddressOf()))) &&
        SUCCEEDED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(work.GetAddressOf()))) &&
        SUCCEEDED(work->SetOperationFlags(withoutWindows | FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD)) &&
        SUCCEEDED(work->Advise(&watcher, &advice));
    if (!isPrepared)
        return;
    if (SUCCEEDED(work->DeleteItem(item.Get(), nullptr)))
        work->PerformOperations();
    work->Unadvise(advice);
}

template <typename Fact>
std::optional<Fact> factOfThisApp(TOKEN_INFORMATION_CLASS kind)
{
    Fact fact{};
    DWORD size = 0;
    const auto isKnown = GetTokenInformation(GetCurrentProcessToken(), kind, &fact, sizeof(fact), &size) != FALSE;
    return isKnown ? std::optional{fact} : std::nullopt;
}

std::wstring factOfSession(WTS_INFO_CLASS kind)
{
    wchar_t* text = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, kind, &text, &bytes))
        return {};
    std::wstring fact = text;
    WTSFreeMemory(text);
    return fact;
}

// The number that Windows has for an account. The names can be written in several ways.
struct AccountNumber {
    alignas(SID) std::array<std::byte, SECURITY_MAX_SID_SIZE> bytes{};
};

std::optional<AccountNumber> accountOfThisApp()
{
    alignas(TOKEN_USER) std::array<std::byte, sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE> user{};
    AccountNumber number;
    DWORD size = 0;
    const auto isKnown = GetTokenInformation(GetCurrentProcessToken(), TokenUser, user.data(),
                                             static_cast<DWORD>(user.size()), &size) != FALSE &&
                         CopySid(static_cast<DWORD>(number.bytes.size()), number.bytes.data(),
                                 reinterpret_cast<const TOKEN_USER*>(user.data())->User.Sid) != FALSE;
    return isKnown ? std::optional{number} : std::nullopt;
}

// Nobody may write the names to a file, a log or the output of a test.
std::optional<AccountNumber> accountOfSession()
{
    const auto computer = factOfSession(WTSDomainName); // Or what else keeps the account.
    const auto name = factOfSession(WTSUserName);
    if (computer.empty() || name.empty())
        return std::nullopt;
    AccountNumber number;
    auto size = static_cast<DWORD>(number.bytes.size());
    std::array<wchar_t, UNLEN + 1> foundIn{};
    auto letters = static_cast<DWORD>(foundIn.size());
    SID_NAME_USE kind{};
    const auto isKnown = LookupAccountNameW(nullptr, (computer + L"\\" + name).c_str(), number.bytes.data(), &size,
                                            foundIn.data(), &letters, &kind) != FALSE;
    return isKnown && kind == SidTypeUser ? std::optional{number} : std::nullopt;
}

// Opens the file in the way that deleting it needs, and changes nothing.
DiskResult tryToHoldForDeleting(const std::filesystem::path& file)
{
    constexpr DWORD othersMayDoAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    const auto handle = CreateFileW(file.c_str(), DELETE, othersMayDoAll, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle != INVALID_HANDLE_VALUE) {
        CloseHandle(handle);
        return DiskResult::done;
    }
    const auto error = GetLastError();
    return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION ? DiskResult::inUse : DiskResult::failed;
}

// A virus scanner or OneDrive may hold the file for a moment. The Recycle Bin does not wait for them.
void waitUntilFree(const std::filesystem::path& file)
{
    static Patience patience; // It remembers which files were held for too long already.
    patience.tryUntilFree(file, [&file] { return tryToHoldForDeleting(file); });
}

} // namespace

Rights rightsOfThisApp()
{
    switch (factOfThisApp<TOKEN_ELEVATION_TYPE>(TokenElevationType).value_or(TOKEN_ELEVATION_TYPE{})) {
    case TokenElevationTypeDefault:
        return Rights::onlyOneSet;
    case TokenElevationTypeLimited:
        return Rights::smaller;
    case TokenElevationTypeFull:
        return Rights::raised;
    }
    return Rights::unknown;
}

std::optional<bool> isAccountOfSession()
{
    auto own = accountOfThisApp();
    auto ofSession = accountOfSession();
    if (!own || !ofSession)
        return std::nullopt;
    return EqualSid(own->bytes.data(), ofSession->bytes.data()) != FALSE;
}

bool isRunByOtherAdministrator()
{
    // Everybody else has started it as usual, and nobody has to look for their account.
    const auto rights = factOfThisApp<TOKEN_ELEVATION>(TokenElevation);
    return rights && rights->TokenIsElevated != 0 && isAccountOfSession() == false;
}

void keepEmptyDrivesQuiet()
{
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS);
}

bool moveToRecycleBin(const std::filesystem::path& file)
{
    std::error_code error;
    if (std::filesystem::exists(file, error)) {
        waitUntilFree(file);
        askWindowsToRecycle(file); // Also when it is still held. Then Windows says no.
    }
    // Windows can report success after it was stopped, so only the disk tells.
    return !std::filesystem::exists(file, error) && !error;
}

} // namespace iconsequence
