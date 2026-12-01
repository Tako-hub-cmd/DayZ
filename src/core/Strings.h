#pragma once

// Alle sichtbaren Texte stehen in Strings.def (Deutsch und Englisch). Im Code nur IDs.
namespace core {

enum class S : int {
#define X(id, de, en) id,
#include "core/Strings.def"
#undef X
    Count_
};

enum class Lang : int { De = 0, En = 1 };

void setLanguage(Lang lang);
Lang language();
const char* tr(S id);

}  // namespace core
