#include "core/Strings.h"

namespace core {
namespace {

const char* const kDe[] = {
#define X(id, de, en) de,
#include "core/Strings.def"
#undef X
};

const char* const kEn[] = {
#define X(id, de, en) en,
#include "core/Strings.def"
#undef X
};

const char* const kNames[] = {
#define X(id, de, en) #id,
#include "core/Strings.def"
#undef X
};

Lang g_lang = Lang::De;

}  // namespace

void setLanguage(Lang lang) { g_lang = lang; }
Lang language() { return g_lang; }

const char* tr(S id) {
    const int i = static_cast<int>(id);
    if (i < 0 || i >= static_cast<int>(S::Count_)) return "";
    return g_lang == Lang::En ? kEn[i] : kDe[i];
}

const char* name(S id) {
    const int i = static_cast<int>(id);
    return i < 0 || i >= static_cast<int>(S::Count_) ? "" : kNames[i];
}

}  // namespace core
