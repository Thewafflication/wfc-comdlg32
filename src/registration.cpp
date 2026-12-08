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
#include <wfc/ocx/class_factory.hpp>
#include <wfc/ocx/registration.hpp>
#include "registration_info.hpp"

#include <commdlg.h>
#include <olectl.h>

#include <array>
#include <iterator>
#include <limits>
#include <memory>

namespace {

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
                long*) override {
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
        if (member != "showcolor") {
            return S_FALSE;
        }
        if (arguments.count != 0) {
            return DISP_E_BADPARAMCOUNT;
        }
        const long flags = find("flags")->value;
        const bool cancel_error = find("cancelerror")->value != VARIANT_FALSE;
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
        const DWORD native_error = CommDlgExtendedError();
        if (native_error != 0) {
            return HRESULT_FROM_WIN32(native_error);
        }
        if (cancel_error) {
            *error = wfc::comdlg32::kCancelled;
            return E_FAIL;
        }
        return S_OK;
    }

private:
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
