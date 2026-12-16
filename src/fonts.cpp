// The installed fonts, for CommonDialog.FontName (wfc/comdlg32/fonts.hpp).

#include <wfc/comdlg32/fonts.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {

struct Search {
    std::wstring name;
    bool found = false;
};

int CALLBACK match_font(const LOGFONTW* font, const TEXTMETRICW*, DWORD,
                        const LPARAM parameter) {
    auto& search = *reinterpret_cast<Search*>(parameter);
    search.found = lstrcmpiW(font->lfFaceName, search.name.c_str()) == 0;
    return search.found ? 0 : 1;
}

}  // namespace
#endif

namespace wfc::comdlg32 {

bool font_name_accepted(const std::wstring& name) {
#ifdef _WIN32
    Search search;
    search.name = name.substr(0, name.find_last_not_of(L' ') + 1U);
    if (search.name.empty()) {
        return true;
    }
    const HDC screen = GetDC(nullptr);
    if (screen == nullptr) {
        return true;
    }
    LOGFONTW every{};
    every.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExW(screen, &every, &match_font,
                        reinterpret_cast<LPARAM>(&search), 0);
    ReleaseDC(nullptr, screen);
    return search.found;
#else
    static_cast<void>(name);
    return true;
#endif
}

}  // namespace wfc::comdlg32
