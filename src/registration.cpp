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
#include <wfc/ocx/class_factory.hpp>
#include <wfc/ocx/registration.hpp>
#include "registration_info.hpp"

#include <iterator>
#include <memory>

namespace {

const wfc::registration::Library kLibrary{L"comdlg32", L"" WFC_LIB_VERSION,
                                          L"" WFC_LIB_TARGET};

const wfc::registration::ComClass kClasses[] = {
    {L"CommonDialog", L"{CF6A2C7A-4FCB-5C54-9568-046A730724E8}",
     L"WFC.MSComDlg.CommonDialog", L"{F9043C85-F6F2-101A-A3C9-08002B2F49FB}",
     L"MSComDlg.CommonDialog.1"},
};

// Defaults and accepted values from WFC's control-probe-3 capture.
class CommonDialogBehaviour final : public wfc::com::Behaviour {
public:
    HRESULT put(const std::string& member, const Index&, const VARIANT& value,
                long* error, std::vector<std::string>*) override {
        Property* property = find(member);
        if (property == nullptr) {
            return S_FALSE;
        }
        VARIANT number;
        VariantInit(&number);
        const HRESULT converted = VariantChangeType(
            &number, const_cast<VARIANT*>(&value), 0, property->type);
        if (converted != S_OK) {
            *error = converted == DISP_E_OVERFLOW ? 6 : 13;
            return E_FAIL;
        }
        const long wanted = property->type == VT_I2 ? number.iVal : number.lVal;
        if (wanted < property->minimum || wanted > property->maximum) {
            *error = 380;
            return E_FAIL;
        }
        property->value = wanted;
        return S_OK;
    }

    HRESULT get(const std::string& member, const Index&, VARIANT* result,
                long*) override {
        const Property* property = find(member);
        if (property == nullptr) {
            return S_FALSE;
        }
        result->vt = property->type;
        if (property->type == VT_I2) {
            result->iVal = static_cast<short>(property->value);
        } else {
            result->lVal = property->value;
        }
        return S_OK;
    }

private:
    struct Property {
        VARTYPE type;
        long value;
        long minimum;
        long maximum;
    };

    Property* find(const std::string& member) {
        if (member == "filterindex") {
            return &filter_index_;
        }
        if (member == "maxfilesize") {
            return &max_file_size_;
        }
        if (member == "orientation") {
            return &orientation_;
        }
        return nullptr;
    }

    Property filter_index_{VT_I2, 0, 0, 32767};
    Property max_file_size_{VT_I2, 260, 1, 32767};
    Property orientation_{VT_I4, 1, 1, 2};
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
    return wfc::com::get_class_object(clsid, iid, object, kClasses,
                                      std::size(kClasses), tables.data(),
                                      tables.size(), make_behaviour);
}

}  // extern "C"
