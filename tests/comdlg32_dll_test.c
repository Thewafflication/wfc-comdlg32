/* Black-box check of comdlg32.ocx: exports, version resource and the
 * registration round trip (see dll_check.h). Run by CTest with the DLL,
 * the version and the target as arguments. */
#include "dll_check.h"

static const struct wfc_check_class kClasses[] = {
    {L"WFC.MSComDlg.CommonDialog", L"{CF6A2C7A-4FCB-5C54-9568-046A730724E8}",
     L"MSComDlg.CommonDialog.1", L"{F9043C85-F6F2-101A-A3C9-08002B2F49FB}"},
};

/* Cases from WFC's control-probe-3/vb6-reference.txt. Test the captured
 * dispatch IDs directly so a client can call them without name lookup. */
static void check_properties(const wchar_t* path) {
    typedef HRESULT(__stdcall * get_class_object)(REFCLSID, REFIID, void**);
    static const struct {
        DISPID id;
        VARTYPE type;
        long initial;
        long accepted;
        long rejected;
    } cases[] = {
        {23, VT_I2, 0, 99, -1},   /* FilterIndex */
        {27, VT_I2, 260, 1, 0},   /* MaxFileSize */
        {36, VT_I4, 1, 2, 3},     /* Orientation */
    };
    HMODULE dll = LoadLibraryW(path);
    CLSID clsid;
    IClassFactory* factory = NULL;
    IDispatch* control = NULL;
    get_class_object get;
    size_t i;

    if (dll == NULL) {
        wfc_check_fail("cannot load", path);
    }
    get = (get_class_object)(void*)GetProcAddress(dll, "DllGetClassObject");
    if (get == NULL ||
        CLSIDFromString((LPOLESTR)kClasses[0].clsid, &clsid) != S_OK ||
        get(&clsid, &IID_IClassFactory, (void**)&factory) != S_OK ||
        factory->lpVtbl->CreateInstance(factory, NULL, &IID_IDispatch,
                                        (void**)&control) != S_OK) {
        wfc_check_fail("cannot create CommonDialog", path);
    }
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        VARIANT argument;
        VARIANT result;
        DISPID named = DISPID_PROPERTYPUT;
        DISPPARAMS none = {NULL, NULL, 0, 0};
        DISPPARAMS put = {&argument, &named, 1, 1};
        EXCEPINFO exception = {0};
        const DISPID id = cases[i].id;
        HRESULT hr;
        VariantInit(&argument);
        VariantInit(&result);
        hr = control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                     DISPATCH_PROPERTYGET, &none, &result,
                                     NULL, NULL);
        if (hr != S_OK || result.vt != cases[i].type ||
            (result.vt == VT_I2 ? result.iVal : result.lVal) !=
                cases[i].initial) {
            wfc_check_fail("the captured property default differs in", path);
        }
        argument.vt = VT_I4;
        argument.lVal = cases[i].accepted;
        if (control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                    DISPATCH_PROPERTYPUT, &put, NULL, NULL,
                                    NULL) != S_OK) {
            wfc_check_fail("a valid property value was refused in", path);
        }
        argument.lVal = cases[i].rejected;
        hr = control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                     DISPATCH_PROPERTYPUT, &put, NULL,
                                     &exception, NULL);
        if (hr != DISP_E_EXCEPTION || (exception.scode & 0xFFFF) != 380) {
            wfc_check_fail("a rejected property value was not error 380", path);
        }
        SysFreeString(exception.bstrSource);
        SysFreeString(exception.bstrDescription);
        SysFreeString(exception.bstrHelpFile);
        hr = control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                     DISPATCH_PROPERTYGET, &none, &result,
                                     NULL, NULL);
        if (hr != S_OK || result.vt != cases[i].type ||
            (result.vt == VT_I2 ? result.iVal : result.lVal) !=
                cases[i].accepted) {
            wfc_check_fail("the last accepted value was not kept in", path);
        }
    }
    control->lpVtbl->Release(control);
    factory->lpVtbl->Release(factory);
    FreeLibrary(dll);
}

int main(int argc, char** argv) {
    int checked = wfc_check_dll(argc, argv, L"comdlg32", kClasses,
                                sizeof(kClasses) / sizeof(kClasses[0]));
    if (checked != 0) {
        return checked;
    }
    const wchar_t* path = wfc_check_widen(argv[1]);
    checked = wfc_check_create(path, kClasses[0].clsid,
                               L"CancelError", L"ShowColor");
    if (checked != 0) {
        return checked;
    }
    check_properties(path);
    return 0;
}
