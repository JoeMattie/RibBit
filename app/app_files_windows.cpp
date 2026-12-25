// Built only for Windows: JUCE goes by the end of this file's name.
#include "files/HomeFolder.h"
#include "files/RecycleBin.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>
#include <shobjidl.h>
#include <wrl/client.h>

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

} // namespace

Rights rightsOfThisApp()
{
    TOKEN_ELEVATION_TYPE type{};
    DWORD size = 0;
    if (!GetTokenInformation(GetCurrentProcessToken(), TokenElevationType, &type, sizeof(type), &size))
        return Rights::unknown;
    switch (type) {
    case TokenElevationTypeDefault:
        return Rights::onlyOneSet;
    case TokenElevationTypeLimited:
        return Rights::smaller;
    case TokenElevationTypeFull:
        return Rights::raised;
    }
    return Rights::unknown;
}

bool moveToRecycleBin(const std::filesystem::path& file)
{
    std::error_code error;
    if (std::filesystem::exists(file, error))
        askWindowsToRecycle(file);
    // Windows can report success after it was stopped, so only the disk tells.
    return !std::filesystem::exists(file, error) && !error;
}

} // namespace iconsequence
