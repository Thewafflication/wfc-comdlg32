// CommonDialog.FontName against the fonts Windows has. Internal to the WFC
// libraries.

#ifndef WFC_COMDLG32_FONTS_HPP
#define WFC_COMDLG32_FONTS_HPP

#include <wfc/comdlg32/comdlg32.hpp>

#include <string>

namespace wfc::comdlg32 {

// Whether FontName takes this name: empty (no font), or the name of an
// installed font in any letter case. Any other name, including one Windows
// only substitutes (`Helv`), leaves FontName as it was, without an error
// (measured with Visual Basic 6, WFC's control-probe-6). Without Windows
// nothing can be asked, so every name is taken.
[[nodiscard]] WFC_COMDLG32_API bool font_name_accepted(
    const std::wstring& name);

}  // namespace wfc::comdlg32

#endif  // WFC_COMDLG32_FONTS_HPP
