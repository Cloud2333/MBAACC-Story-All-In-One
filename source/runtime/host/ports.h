#pragma once
// Core display/language callback ports shared between platform display and runtime modes.
#include "../modes/session.h"
#include "x86/resume.h"

inline namespace mbaacc {
// The executable publishes these callbacks at DirectInput initialization.
void saveLanguage() {
    i18n::saveLanguageIni();
}

bool showOverlayCursor() noexcept {
    return isHeroine12Active();
}
} // namespace mbaacc
