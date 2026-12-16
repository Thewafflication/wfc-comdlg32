// Registration of the Common Dialog library with Windows: the entry points
// regsvr32 calls. The work is in wfc/ocx/registration.hpp. Internal to the WFC
// libraries.
//
// The class table lists the controls of the library: WFC's own ProgIDs and
// class ids, and the Microsoft ones used when WFC_REGISTER_MICROSOFT_IDS=1.
// DllGetClassObject gives the class factory of a class
// (wfc/ocx/class_factory.hpp): its objects are late-bound controls built from
// the member table, with selected property rules from the VB6 probe.

#include <wfc/comdlg32/comdlg32.hpp>
#include <wfc/comdlg32/dialogs.hpp>
#include <wfc/comdlg32/fonts.hpp>
#include <wfc/ocx/class_factory.hpp>
#include <wfc/ocx/registration.hpp>
#include "registration_info.hpp"

#include <cderr.h>
#include <commdlg.h>
#include <olectl.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr long kFileBufferTooSmall = 20476;

const wfc::registration::Library kLibrary{L"comdlg32", L"" WFC_LIB_VERSION,
                                          L"" WFC_LIB_TARGET};

const wfc::registration::ComClass kClasses[] = {
    {L"CommonDialog", L"{CF6A2C7A-4FCB-5C54-9568-046A730724E8}",
     L"WFC.MSComDlg.CommonDialog", L"{F9043C85-F6F2-101A-A3C9-08002B2F49FB}",
     L"MSComDlg.CommonDialog.1"},
};

// COMDLG32.OCX 6.1.98.16 exposes this coclass with the CommonDialog
// dispatch surface. Resolve it only inside the DLL's class-factory export.
constexpr CLSID kCommonDialog2Clsid = {
    0x8F0F480A,
    0x4366,
    0x4737,
    {0x82, 0x65, 0x2A, 0xD6, 0xFD, 0xAC, 0x8C, 0x31}};

// Defaults and accepted values from WFC's control-probe-3 capture.
class CommonDialogBehaviour final : public wfc::com::Behaviour {
public:
    HRESULT put(const std::string& member, const Index&, const VARIANT& value,
                long* error, std::vector<std::string>*) override {
        if (member == "color") {
            return set_color(value, error);
        }
        if (member == "filetitle") {
            *error = 383;
            return E_FAIL;
        }
        if (auto* field = find_text(member)) {
            VARIANT text{};
            const auto hr =
                VariantChangeType(&text, &value, VARIANT_NOVALUEPROP, VT_BSTR);
            if (FAILED(hr)) {
                *error = hr == DISP_E_OVERFLOW ? 6 : 13;
                return E_FAIL;
            }
            if (member == "fontname" &&
                !wfc::comdlg32::font_name_accepted(
                    std::wstring(text.bstrVal ? text.bstrVal : L"",
                                 SysStringLen(text.bstrVal)))) {
                VariantClear(&text);
                return S_OK;  // FontName stays as it was
            }
            try {
                field->value.assign(text.bstrVal ? text.bstrVal : L"",
                                    SysStringLen(text.bstrVal));
            } catch (const std::bad_alloc&) {
                VariantClear(&text);
                *error = 7;
                return E_FAIL;
            }
            VariantClear(&text);
            return S_OK;
        }
        Property* property = find(member);
        const bool font_size = member == "fontsize";
        if (property == nullptr && !font_size) {
            return S_FALSE;
        }
        VARIANT number;
        VariantInit(&number);
        const HRESULT converted = VariantChangeType(
            &number, &value, 0, font_size ? VARTYPE{VT_R4} : property->type);
        if (converted != S_OK) {
            *error = converted == DISP_E_OVERFLOW ? 6 : 13;
            return E_FAIL;
        }
        if (font_size) {
            font_size_ = number.fltVal;
            return S_OK;
        }
        const long wanted = property->type == VT_I2     ? number.iVal
                            : property->type == VT_BOOL ? number.boolVal
                                                        : number.lVal;
        if (wanted < property->minimum || wanted > property->maximum) {
            *error = 380;
            return E_FAIL;
        }
        property->value = wanted;
        return S_OK;
    }

    HRESULT get(const std::string& member, const Index&, VARIANT* result,
                long* error) override {
        if (member == "color") {
            result->vt = VT_UI4;
            result->ulVal = color_;
            return S_OK;
        }
        if (member == "fontsize") {
            result->vt = VT_R4;
            result->fltVal = font_size_;
            return S_OK;
        }
        if (const auto* field = find_text(member)) {
            result->bstrVal = SysAllocStringLen(
                field->value.data(), static_cast<UINT>(field->value.size()));
            if (!result->bstrVal) {
                *error = 7;
                return E_FAIL;
            }
            result->vt = VT_BSTR;
            return S_OK;
        }
        const Property* property = find(member);
        if (property == nullptr) {
            return S_FALSE;
        }
        result->vt = property->type;
        if (property->type == VT_I2) {
            result->iVal = static_cast<short>(property->value);
        } else if (property->type == VT_BOOL) {
            result->boolVal = property->value ? VARIANT_TRUE : VARIANT_FALSE;
        } else {
            result->lVal = property->value;
        }
        return S_OK;
    }

    HRESULT call(const std::string& member, const Index& arguments, VARIANT*,
                 long* error) override {
        const bool file = member == "showopen" || member == "showsave";
        if (!file && member != "showcolor") {
            return S_FALSE;
        }
        if (arguments.count != 0) {
            return DISP_E_BADPARAMCOUNT;
        }
        if (file) {
            try {
                return show_file(member == "showsave", error);
            } catch (const std::bad_alloc&) {
                return E_OUTOFMEMORY;
            }
        }
        return show_color(error);
    }

private:
    HRESULT show_color(long* error) {
        const long flags = find("flags")->value;
        COLORREF initial = 0;
        constexpr DWORD supported = CC_RGBINIT | CC_FULLOPEN |
                                    CC_PREVENTFULLOPEN | CC_SHOWHELP |
                                    CC_SOLIDCOLOR | CC_ANYCOLOR;
        if ((flags & CC_RGBINIT) != 0 &&
            FAILED(OleTranslateColor(color_, nullptr, &initial))) {
            *error = 380;
            return E_FAIL;
        }
        auto custom = custom_colors_;
        CHOOSECOLORW options{};
        options.lStructSize = sizeof(options);
        options.hwndOwner = GetActiveWindow();
        options.rgbResult = initial;
        options.lpCustColors = custom.data();
        options.Flags = static_cast<DWORD>(flags) & supported;
        if (ChooseColorW(&options)) {
            color_ = options.rgbResult;
            custom_colors_ = custom;
            return S_OK;
        }
        return dialog_failed(error);
    }

    HRESULT dialog_failed(long* error) {
        const DWORD native_error = CommDlgExtendedError();
        switch (native_error) {
            case FNERR_BUFFERTOOSMALL:
                *error = kFileBufferTooSmall;
                return E_FAIL;
            case FNERR_INVALIDFILENAME:
                *error = 20477;
                return E_FAIL;
            case FNERR_SUBCLASSFAILURE:
                *error = 20478;
                return E_FAIL;
        }
        if (native_error != 0) {
            return HRESULT_FROM_WIN32(native_error);
        }
        if (find("cancelerror")->value != VARIANT_FALSE) {
            *error = wfc::comdlg32::kCancelled;
            return E_FAIL;
        }
        return S_OK;
    }

    static std::wstring native_filter(std::wstring_view filter) {
        std::wstring pairs;
        while (!filter.empty()) {
            const auto divider = filter.find(L'|');
            if (divider == filter.npos || divider == 0) {
                break;
            }
            const auto end = filter.find(L'|', divider + 1);
            const auto pattern = filter.substr(divider + 1, end - divider - 1);
            if (pattern.empty()) {
                break;
            }
            pairs.append(filter.substr(0, divider));
            pairs.push_back(L'\0');
            pairs.append(pattern);
            pairs.push_back(L'\0');
            if (end == filter.npos) {
                break;
            }
            filter.remove_prefix(end + 1);
        }
        return pairs;
    }

    static UINT_PTR CALLBACK file_hook(HWND, UINT, WPARAM, LPARAM) { return 0; }

    HRESULT show_file(bool save, long* error) {
        const auto& initial = file_text_[file_name].value;
        const auto count = static_cast<std::size_t>(find("maxfilesize")->value);
        auto* flags = find("flags");
        constexpr DWORD multiselect = OFN_EXPLORER | OFN_ALLOWMULTISELECT;
        const bool explorer_multiselect =
            (static_cast<DWORD>(flags->value) & multiselect) == multiselect;
        // Collect the full Explorer selection before enforcing MaxFileSize.
        // A small native buffer may also limit the dialog's filename edit.
        const auto capacity =
            explorer_multiselect ? std::max<std::size_t>(count, 32768) : count;
        std::vector<wchar_t> buffer(capacity);
        std::copy_n(initial.begin(), std::min(initial.size(), count - 1),
                    buffer.begin());
        std::array<wchar_t, MAX_PATH> basename{};
        const auto filter = native_filter(file_text_[filter_spec].value);
        auto* index = find("filterindex");
        constexpr DWORD unsupported =
            OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE;

        OPENFILENAMEW request{};
        request.lStructSize = sizeof(request);
        request.hwndOwner = GetActiveWindow();
        request.lpstrFilter = filter.empty() ? nullptr : filter.c_str();
        request.nFilterIndex = static_cast<DWORD>(index->value);
        request.lpstrFile = buffer.data();
        request.nMaxFile = static_cast<DWORD>(buffer.size());
        request.lpstrFileTitle = basename.data();
        request.nMaxFileTitle = static_cast<DWORD>(basename.size());
        request.lpstrInitialDir = optional_text(initial_dir);
        request.lpstrTitle = optional_text(dialog_title);
        request.lpstrDefExt = optional_text(default_extension);
        request.Flags = static_cast<DWORD>(flags->value) & ~unsupported;
        if ((request.Flags & OFN_EXPLORER) != 0) {
            request.Flags |= OFN_ENABLEHOOK;
            request.lpfnHook = file_hook;
        }
        const BOOL chosen =
            save ? GetSaveFileNameW(&request) : GetOpenFileNameW(&request);
        if (!chosen) {
            return dialog_failed(error);
        }

        auto end = std::find(buffer.begin(), buffer.end(), L'\0');
        const auto first_length =
            static_cast<std::size_t>(end - buffer.begin());
        const bool selected_multiple =
            explorer_multiselect && first_length + 1 == request.nFileOffset;
        if (selected_multiple) {
            const auto last = buffer.end() - 1;
            while (end < last && end[1] != L'\0') {
                end = std::find(end + 1, buffer.end(), L'\0');
            }
        }
        const auto length = static_cast<std::size_t>(end - buffer.begin());
        if (length + (selected_multiple ? 2U : 1U) > count) {
            *error = kFileBufferTooSmall;
            return E_FAIL;
        }
        std::wstring chosen_name(buffer.begin(), end);
        std::wstring chosen_title(selected_multiple ? L"" : basename.data());
        file_text_[file_name].value.swap(chosen_name);
        file_text_[file_title].value.swap(chosen_title);
        index->value = static_cast<long>(request.nFilterIndex);
        constexpr DWORD returned_flags = OFN_READONLY | OFN_EXTENSIONDIFFERENT;
        flags->value = static_cast<long>(
            (static_cast<DWORD>(flags->value) & ~returned_flags) |
            (request.Flags & (returned_flags | OFN_PATHMUSTEXIST)));
        return S_OK;
    }

    enum FileText {
        file_name,
        dialog_title,
        filter_spec,
        default_extension,
        initial_dir,
        file_title
    };

    struct TextProperty {
        std::string_view name;
        std::wstring value;
    };

    TextProperty* find_text(const std::string& member) {
        for (auto& field : file_text_) {
            if (member == field.name) {
                return &field;
            }
        }
        return nullptr;
    }

    LPCWSTR optional_text(FileText member) const {
        const auto& value = file_text_[member].value;
        return value.empty() ? nullptr : value.c_str();
    }

    HRESULT set_color(const VARIANT& value, long* error) {
        VARIANT plain{};
        if (FAILED(VariantCopyInd(&plain, &value))) {
            *error = 13;
            return E_FAIL;
        }
        if (plain.vt == VT_I4) {
            const auto bits = static_cast<ULONG>(plain.lVal);
            plain.vt = VT_UI4;
            plain.ulVal = bits;
        }
        const HRESULT converted = VariantChangeType(&plain, &plain, 0, VT_UI4);
        if (FAILED(converted)) {
            VariantClear(&plain);
            *error = converted == DISP_E_OVERFLOW ? 6 : 13;
            return E_FAIL;
        }
        COLORREF translated = 0;
        if (FAILED(OleTranslateColor(plain.ulVal, nullptr, &translated))) {
            *error = 380;
            return E_FAIL;
        }
        color_ = plain.ulVal;
        return S_OK;
    }

    struct Property {
        const char* name;
        VARTYPE type;
        long value;
        long minimum;
        long maximum;
    };

    Property* find(const std::string& member) {
        for (auto& property : properties_) {
            if (member == property.name) {
                return &property;
            }
        }
        return nullptr;
    }

    std::array<TextProperty, 7> file_text_{{
        {"filename", {}},
        {"dialogtitle", {}},
        {"filter", {}},
        {"defaultext", {}},
        {"initdir", {}},
        {"filetitle", {}},
        {"fontname", {}},
    }};
    float font_size_ = 8.0F;
    OLE_COLOR color_ = 0;
    std::array<COLORREF, 16> custom_colors_ = [] {
        std::array<COLORREF, 16> colors{};
        colors.fill(RGB(255, 255, 255));
        return colors;
    }();
    std::array<Property, 11> properties_{{
        {"filterindex", VT_I2, 0, 0, 32767},
        {"maxfilesize", VT_I2, 260, 1, 32767},
        {"orientation", VT_I4, 1, 1, 2},
        {"frompage", VT_I2, 0, 0, 32767},
        {"topage", VT_I2, 0, 0, 32767},
        {"min", VT_I2, 0, 0, 32767},
        {"max", VT_I2, 0, 0, 32767},
        {"copies", VT_I2, 1, 1, 32767},
        {"printerdefault", VT_BOOL, VARIANT_TRUE, VARIANT_TRUE, VARIANT_FALSE},
        {"cancelerror", VT_BOOL, VARIANT_FALSE, VARIANT_TRUE, VARIANT_FALSE},
        {"flags", VT_I4, 0, (std::numeric_limits<long>::min)(),
         (std::numeric_limits<long>::max)()},
    }};
};

std::unique_ptr<wfc::com::Behaviour> make_behaviour(const char*) {
    return std::make_unique<CommonDialogBehaviour>();
}

HMODULE this_module() {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&this_module), &module);
    return module;
}

}  // namespace

extern "C" {

HRESULT __stdcall DllRegisterServer() {
    return wfc::registration::register_library(this_module(), kLibrary,
                                               kClasses, std::size(kClasses));
}

HRESULT __stdcall DllUnregisterServer() {
    return wfc::registration::unregister_library(
        kLibrary, kClasses, std::size(kClasses), this_module());
}

HRESULT __stdcall DllCanUnloadNow() {
    return wfc::com::can_unload();
}

HRESULT __stdcall DllGetClassObject(REFCLSID clsid, REFIID iid, void** object) {
    const auto tables = wfc::ui::comdlg32_classes();
    CLSID common_dialog{};
    const CLSID* factory_clsid = &clsid;
    if (IsEqualCLSID(clsid, kCommonDialog2Clsid)) {
        CLSIDFromString(kClasses[0].ms_clsid, &common_dialog);
        factory_clsid = &common_dialog;
    }
    return wfc::com::get_class_object(*factory_clsid, iid, object, kClasses,
                                      std::size(kClasses), tables.data(),
                                      tables.size(), make_behaviour);
}

}  // extern "C"
