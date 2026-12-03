// Translations of the interface, taken from GNOME AisleRiot's (see
// tools/make_translations.py). Strings are UTF-8, keyed by our English text.
#pragma once

struct TrEntry {
  const char* en;
  const char* text;
};

struct TrLanguage {
  const char* locale;  // Windows locale name, e.g. "fr" or "pt-BR"
  const TrEntry* entries;
  int count;
};

extern const TrLanguage TR_LANGUAGES[];
extern const int TR_LANGUAGE_COUNT;

// The current language's version of `en`, or `en` itself. The pointer stays
// valid until the language changes.
const wchar_t* tr(const wchar_t* en);

// Picks the language: a locale name from TR_LANGUAGES, or "" for the one that
// best matches Windows' display language. Returns the locale chosen ("" for
// English).
const char* setLanguage(const char* locale);
