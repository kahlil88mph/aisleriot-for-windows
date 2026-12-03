// Interface language: looks up the current language's text for our English
// strings (the table is in translations.cpp).
#include <windows.h>

#include <cstring>
#include <string>
#include <unordered_map>

#include "translations.h"

namespace {

std::unordered_map<std::wstring, std::wstring> table;
std::string current;

std::wstring widen(const char* s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
  std::wstring w(n > 0 ? n - 1 : 0, L'\0');
  if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
  return w;
}

const TrLanguage* find(const std::string& locale) {
  for (int k = 0; k < TR_LANGUAGE_COUNT; ++k)
    if (_stricmp(TR_LANGUAGES[k].locale, locale.c_str()) == 0) return &TR_LANGUAGES[k];
  return nullptr;
}

// The translation that best fits Windows' display language, if any.
const TrLanguage* windowsLanguage() {
  wchar_t name[LOCALE_NAME_MAX_LENGTH] = L"";
  if (!LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0))
    return nullptr;
  char a[LOCALE_NAME_MAX_LENGTH];
  WideCharToMultiByte(CP_UTF8, 0, name, -1, a, sizeof a, nullptr, nullptr);
  std::string full = a;  // e.g. "pt-BR", "zh-TW", "sr-Latn-RS"
  std::string lang = full.substr(0, full.find('-'));
  if (lang == "en") return nullptr;
  if (lang == "zh") {
    bool traditional = full.find("TW") != std::string::npos || full.find("HK") != std::string::npos ||
                       full.find("MO") != std::string::npos || full.find("Hant") != std::string::npos;
    if (full.find("TW") != std::string::npos) return find("zh-TW");
    return find(traditional ? "zh-HK" : "zh-CN");
  }
  if (lang == "sr") return find(full.find("Latn") != std::string::npos ? "sr-Latn" : "sr-Cyrl");
  if (full.find("valencia") != std::string::npos && find("ca-ES-valencia")) return find("ca-ES-valencia");
  if (full == "pt-BR" || full == "bn-IN") return find(full);
  if (lang == "no") lang = "nb";
  return find(lang);
}

}  // namespace

const char* setLanguage(const char* locale) {
  const TrLanguage* l = locale && *locale ? find(locale) : windowsLanguage();
  table.clear();
  current = l ? l->locale : "";
  if (l)
    for (int k = 0; k < l->count; ++k) table[widen(l->entries[k].en)] = widen(l->entries[k].text);
  return current.c_str();
}

const wchar_t* tr(const wchar_t* en) {
  if (table.empty()) return en;
  auto it = table.find(en);
  return it == table.end() ? en : it->second.c_str();
}
