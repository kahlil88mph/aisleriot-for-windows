// Registration with the Windows 7 Games Explorer (the "Games" folder that
// holds the bundled Microsoft games). The game definition is embedded in the
// exe as resource __GDF_XML. Games Explorer was removed in Windows 10, where
// these calls simply fail and the installer carries on.
#include <windows.h>
#include <objbase.h>

#include <string>

// IGameExplorer2 (gameux.h, Windows 7), declared here because MinGW lacks it.
// It must have external linkage: inside an anonymous namespace GCC sees that
// nothing in this file implements it, decides calls through it can never
// happen, and compiles them into a crash.
struct IGameExplorer2Local : public IUnknown {
  virtual HRESULT STDMETHODCALLTYPE InstallGame(LPCWSTR binaryGDFPath, LPCWSTR installDirectory, int scope) = 0;
  virtual HRESULT STDMETHODCALLTYPE UninstallGame(LPCWSTR binaryGDFPath) = 0;
  virtual HRESULT STDMETHODCALLTYPE CheckAccess(LPCWSTR binaryGDFPath, BOOL* hasAccess) = 0;
};

namespace {

const CLSID CLSID_GameExplorerLocal = {0x9A5EA990, 0x3034, 0x4D6F, {0x91, 0x28, 0x01, 0xF3, 0xC6, 0x10, 0x22, 0xBC}};
const IID IID_IGameExplorer2Local = {0x86874AA7, 0xA1ED, 0x450D, {0xA7, 0xEB, 0xB8, 0x9E, 0x20, 0xB2, 0xFF, 0xF3}};
const int GIS_ALL_USERS = 3;

}  // namespace

// Returns 0 on success, 5 if the Games Explorer is unavailable or refused.
int GamesExplorer(bool install) {
  wchar_t exe[MAX_PATH];
  if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return 5;
  std::wstring dir = exe;
  dir = dir.substr(0, dir.find_last_of(L'\\'));

  HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IGameExplorer2Local* ge = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_GameExplorerLocal, nullptr, CLSCTX_INPROC_SERVER, IID_IGameExplorer2Local,
                                (void**)&ge);
  if (SUCCEEDED(hr)) {
    hr = install ? ge->InstallGame(exe, dir.c_str(), GIS_ALL_USERS) : ge->UninstallGame(exe);
    ge->Release();
  }
  if (SUCCEEDED(init)) CoUninitialize();
  return SUCCEEDED(hr) ? 0 : 5;
}
