/* Black-box check of comdlg32.ocx: exports, version resource and the
 * registration round trip (see dll_check.h). Run by CTest with the DLL,
 * the version and the target as arguments. */
#include "dll_check.h"

#include <commdlg.h>
#include <dlgs.h>

static const struct wfc_check_class kClasses[] = {
    {L"WFC.MSComDlg.CommonDialog", L"{CF6A2C7A-4FCB-5C54-9568-046A730724E8}",
     L"MSComDlg.CommonDialog.1", L"{F9043C85-F6F2-101A-A3C9-08002B2F49FB}"},
};

static const wchar_t kCommonDialog2Clsid[] =
    L"{8F0F480A-4366-4737-8265-2AD6FDAC8C31}";

static wchar_t registry_sandbox[80];

static void remove_registry_sandbox(void) {
    if (RegOverridePredefKey(HKEY_CURRENT_USER, NULL) != ERROR_SUCCESS ||
        RegDeleteTreeW(HKEY_CURRENT_USER, registry_sandbox) != ERROR_SUCCESS) {
        fprintf(stderr, "FAIL: cannot remove test key %ls\n", registry_sandbox);
        ExitProcess(1);
    }
}

static void isolate_registry(void) {
    GUID id;
    wchar_t guid[39];
    HKEY key = NULL;
    DWORD disposition = 0;
    LONG status;
    if (CoCreateGuid(&id) != S_OK || StringFromGUID2(&id, guid, 39) == 0) {
        wfc_check_fail("cannot generate a test key name", NULL);
    }
    swprintf(registry_sandbox, 80, L"WFC-comdlg32-TC-0001-%ls", guid);
    if (RegCreateKeyExW(HKEY_CURRENT_USER, registry_sandbox, 0, NULL,
                        REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &key,
                        &disposition) != ERROR_SUCCESS ||
        disposition != REG_CREATED_NEW_KEY) {
        wfc_check_fail("cannot create test key", registry_sandbox);
    }
    if (atexit(remove_registry_sandbox) != 0) {
        RegCloseKey(key);
        remove_registry_sandbox();
        wfc_check_fail("cannot schedule cleanup for", registry_sandbox);
    }
    status = RegOverridePredefKey(HKEY_CURRENT_USER, key);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        wfc_check_fail("cannot redirect HKCU to", registry_sandbox);
    }
}

static void seed_registry_text(const wchar_t* path, const wchar_t* name,
                               const wchar_t* value) {
    HKEY key = NULL;
    LONG status;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &key, NULL) != ERROR_SUCCESS) {
        wfc_check_fail("cannot create fixture key", path);
    }
    status = RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value,
                            (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        wfc_check_fail("cannot seed fixture value", path);
    }
}

static void check_registration_restoration(const wchar_t* path) {
    static const wchar_t old_server[] = L"C:\\fixture\\OriginalComDlg32.ocx";
    static const wchar_t old_threading[] = L"Both";
    static const wchar_t alternate_server[] = L"C:\\fixture\\Alternate.ocx";
    static const wchar_t library_path[] =
        L"Software\\WFC\\Libraries\\comdlg32\\Server";
    static const wchar_t server_format[] =
        L"Software\\Classes\\CLSID\\%ls\\InprocServer32%ls";
    wchar_t server_key[512];
    wchar_t progid_key[512];
    wchar_t alternate_key[512];
    wchar_t registered_server[512];
    HMODULE dll = LoadLibraryW(path);
    wfc_check_entry reg = NULL;
    wfc_check_entry unreg = NULL;
    if (dll == NULL) {
        wfc_check_fail("cannot load", path);
    }
    wfc_check_exports(dll, &reg, &unreg);
    wfc_check_path(server_key, server_format, kClasses[0].ms_clsid, NULL);
    wfc_check_path(alternate_key, server_format, kCommonDialog2Clsid, NULL);
    wfc_check_path(progid_key, L"Software\\Classes\\%ls\\CLSID%ls",
                   kClasses[0].ms_progid, NULL);
    seed_registry_text(server_key, NULL, old_server);
    seed_registry_text(server_key, L"ThreadingModel", old_threading);
    seed_registry_text(alternate_key, NULL, alternate_server);
    seed_registry_text(progid_key, NULL, kClasses[0].ms_clsid);

    SetEnvironmentVariableW(L"WFC_REGISTER_MICROSOFT_IDS", L"1");
    wfc_check_unregister = unreg;
    if (reg() != S_OK || reg() != S_OK ||
        !wfc_check_read(library_path, NULL, registered_server, 512U)) {
        wfc_check_fail("cannot register twice over the fixture", path);
    }
    wfc_check_expect(server_key, NULL, registered_server);
    wfc_check_expect(server_key, L"ThreadingModel", L"Apartment");
    wfc_check_expect(alternate_key, NULL, alternate_server);
    wfc_check_expect(progid_key, NULL, kClasses[0].ms_clsid);

    if (unreg() != S_OK) {
        wfc_check_fail("cannot unregister the fixture", path);
    }
    wfc_check_unregister = NULL;
    wfc_check_expect(server_key, NULL, old_server);
    wfc_check_expect(server_key, L"ThreadingModel", old_threading);
    wfc_check_expect(alternate_key, NULL, alternate_server);
    wfc_check_expect(progid_key, NULL, kClasses[0].ms_clsid);
    wfc_check_removed(kClasses, sizeof(kClasses) / sizeof(kClasses[0]), 0);
    puts("comdlg32: restored the prior Microsoft server and threading model");
    FreeLibrary(dll);
}

static int property_equals(const VARIANT* value, VARTYPE type, long expected) {
    if (value->vt != type) {
        return 0;
    }
    if (type == VT_BOOL) {
        return value->boolVal == expected;
    }
    return (type == VT_I2 ? value->iVal : value->lVal) == expected;
}

static void check_font_size(IDispatch* control, const wchar_t* clsid_text) {
    static const float sizes[] = {8.0F, -1.0F, 0.5F, 9.5F, 32768.0F};
    DISPID named = DISPID_PROPERTYPUT;
    VARIANT argument;
    VARIANT result;
    DISPPARAMS none = {NULL, NULL, 0, 0};
    DISPPARAMS put = {&argument, &named, 1, 1};
    size_t index;
    VariantInit(&argument);
    VariantInit(&result);
    argument.vt = VT_R4;
    for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); ++index) {
        argument.fltVal = sizes[index];
        if (index != 0 && control->lpVtbl->Invoke(control, 25, &IID_NULL, 0,
                                                  DISPATCH_PROPERTYPUT, &put,
                                                  NULL, NULL, NULL) != S_OK) {
            wfc_check_fail("FontSize assignment failed for", clsid_text);
        }
        if (control->lpVtbl->Invoke(control, 25, &IID_NULL, 0,
                                    DISPATCH_PROPERTYGET, &none, &result, NULL,
                                    NULL) != S_OK ||
            result.vt != VT_R4 || result.fltVal != sizes[index]) {
            wfc_check_fail("FontSize did not return the expected Single for",
                           clsid_text);
        }
        VariantClear(&result);
    }
}

static int color_dialog_command;
static int color_dialog_seen;

static LRESULT CALLBACK close_color_dialog(int code, WPARAM info, LPARAM data) {
    const CWPSTRUCT* message = (const CWPSTRUCT*)data;
    if (code == HC_ACTION && message->message == WM_INITDIALOG) {
        HWND window = message->hwnd;
        wchar_t window_class[16];
        if (GetClassNameW(window, window_class, ARRAYSIZE(window_class)) != 0 &&
            lstrcmpW(window_class, L"#32770") == 0 &&
            PostMessageW(window, WM_COMMAND, color_dialog_command, 0)) {
            color_dialog_seen = 1;
        }
    }
    return CallNextHookEx(NULL, code, info, data);
}

static HRESULT put_long(IDispatch* control, DISPID id, LONG input) {
    DISPID named = DISPID_PROPERTYPUT;
    VARIANT value;
    DISPPARAMS args = {&value, &named, 1, 1};
    VariantInit(&value);
    value.vt = VT_I4;
    value.lVal = input;
    return control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                   DISPATCH_PROPERTYPUT, &args, NULL, NULL,
                                   NULL);
}

static HRESULT show_color(IDispatch* control, int command, const wchar_t* id) {
    DISPPARAMS args = {NULL, NULL, 0, 0};
    EXCEPINFO error = {0};
    HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, close_color_dialog, NULL,
                                   GetCurrentThreadId());
    if (hook == NULL) {
        wfc_check_fail("cannot observe the native color dialog for", id);
    }
    color_dialog_command = command;
    color_dialog_seen = 0;
    HRESULT hr = control->lpVtbl->Invoke(
        control, 32, &IID_NULL, 0, DISPATCH_METHOD, &args, NULL, &error, NULL);
    UnhookWindowsHookEx(hook);
    if (!color_dialog_seen) {
        wfc_check_fail("ShowColor did not initialize a native dialog for", id);
    }
    SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrSource);
    SysFreeString(error.bstrHelpFile);
    return hr == DISP_E_EXCEPTION ? error.scode : hr;
}

static void expect_color(IDispatch* control, ULONG expected,
                         const wchar_t* clsid_text) {
    VARIANT value;
    DISPPARAMS args = {NULL, NULL, 0, 0};
    VariantInit(&value);
    if (control->lpVtbl->Invoke(control, 6, &IID_NULL, 0, DISPATCH_PROPERTYGET,
                                &args, &value, NULL, NULL) != S_OK ||
        value.vt != VT_UI4 || value.ulVal != expected) {
        wfc_check_fail("the selected Color was not kept for", clsid_text);
    }
    VariantClear(&value);
}

static void check_color(IDispatch* control, const wchar_t* clsid_text) {
    const ULONG red = RGB(255, 0, 0);
    expect_color(control, 0, clsid_text);
    if (put_long(control, 6, -2147483633L) != S_OK ||
        put_long(control, 7, CC_RGBINIT) != S_OK) {
        wfc_check_fail("could not initialize color options for", clsid_text);
    }
    expect_color(control, 0x8000000FUL, clsid_text);
    if (put_long(control, 6, (LONG)red) != S_OK ||
        show_color(control, IDCANCEL, clsid_text) != S_OK ||
        put_long(control, 18, VARIANT_TRUE) != S_OK ||
        show_color(control, IDCANCEL, clsid_text) != (HRESULT)0x800a7ff3UL ||
        show_color(control, IDOK, clsid_text) != S_OK) {
        wfc_check_fail("ShowColor returned an unexpected result for",
                       clsid_text);
    }
    expect_color(control, red, clsid_text);
}

static const wchar_t file_dialog_title[] = L"WFC Common Dialog fixture";
static unsigned file_dialog_ticks;
static const wchar_t* file_dialog_selection;
static int file_dialog_seen;

static BOOL CALLBACK set_file_edit(HWND child, LPARAM text) {
    wchar_t class_name[16];
    if (GetDlgCtrlID(child) == cmb13 &&
        GetClassNameW(child, class_name, ARRAYSIZE(class_name)) &&
        lstrcmpW(class_name, L"Edit") == 0) {
        SendMessageW(child, WM_SETTEXT, 0, text);
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK operate_file_dialog(HWND window, LPARAM unused) {
    wchar_t window_class[16];
    wchar_t title[64];
    (void)unused;
    if (!GetClassNameW(window, window_class, ARRAYSIZE(window_class)) ||
        lstrcmpW(window_class, L"#32770") != 0) {
        return TRUE;
    }
    if (file_dialog_ticks > 60) {
        if (file_dialog_ticks == 61) {
            wchar_t message[512] = L"";
            GetWindowTextW(window, title, ARRAYSIZE(title));
            HWND details = FindWindowExW(window, NULL, L"Static", NULL);
            GetWindowTextW(details, message, ARRAYSIZE(message));
            fwprintf(stderr, L"Timed out in dialog [%ls] [%ls]\n", title,
                     message);
        }
        PostMessageW(window, WM_CLOSE, 0, 0);
        return TRUE;
    }
    if (!IsWindowVisible(window) ||
        !GetWindowTextW(window, title, ARRAYSIZE(title)) ||
        lstrcmpW(title, file_dialog_title) != 0 || file_dialog_seen) {
        return TRUE;
    }
    const int command = file_dialog_selection ? IDOK : IDCANCEL;
    HWND button = GetDlgItem(window, command);
    if (button != NULL) {
        if (file_dialog_selection) {
            SendMessageW(window, CDM_SETCONTROLTEXT, edt1,
                         (LPARAM)file_dialog_selection);
            EnumChildWindows(window, set_file_edit,
                             (LPARAM)file_dialog_selection);
        }
        file_dialog_seen =
            PostMessageW(window, WM_COMMAND, MAKEWPARAM(command, BN_CLICKED),
                         (LPARAM)button);
    }
    return TRUE;
}

static VOID CALLBACK poll_file_dialog(HWND hwnd, UINT message, UINT_PTR id,
                                      DWORD time) {
    (void)hwnd;
    (void)message;
    (void)id;
    (void)time;
    ++file_dialog_ticks;
    EnumThreadWindows(GetCurrentThreadId(), operate_file_dialog, 0);
}

static HRESULT show_file(IDispatch* control, DISPID member,
                         const wchar_t* selection, const wchar_t* id) {
    DISPPARAMS args = {NULL, NULL, 0, 0};
    EXCEPINFO error = {0};
    file_dialog_ticks = 0;
    file_dialog_selection = selection;
    file_dialog_seen = 0;
    UINT_PTR timer = SetTimer(NULL, 0, 50, poll_file_dialog);
    if (timer == 0) {
        wfc_check_fail("cannot observe the native file dialog for", id);
    }
    HRESULT hr =
        control->lpVtbl->Invoke(control, member, &IID_NULL, 0, DISPATCH_METHOD,
                                &args, NULL, &error, NULL);
    KillTimer(NULL, timer);
    file_dialog_selection = NULL;
    if (!file_dialog_seen) {
        wfc_check_fail("could not operate the native file dialog for", id);
    }
    SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrSource);
    SysFreeString(error.bstrHelpFile);
    return hr == DISP_E_EXCEPTION ? error.scode : hr;
}

static HRESULT put_text(IDispatch* control, DISPID id, const wchar_t* text) {
    DISPID named = DISPID_PROPERTYPUT;
    EXCEPINFO error = {0};
    VARIANT input;
    DISPPARAMS args = {&input, &named, 1, 1};
    VariantInit(&input);
    input.vt = VT_BSTR;
    input.bstrVal = SysAllocString(text);
    if (!input.bstrVal) {
        return E_OUTOFMEMORY;
    }
    HRESULT hr =
        control->lpVtbl->Invoke(control, id, &IID_NULL, 0, DISPATCH_PROPERTYPUT,
                                &args, NULL, &error, NULL);
    VariantClear(&input);
    SysFreeString(error.bstrDescription);
    SysFreeString(error.bstrSource);
    SysFreeString(error.bstrHelpFile);
    return hr == DISP_E_EXCEPTION ? error.scode : hr;
}

static void expect_text_length(IDispatch* control, DISPID id,
                               const wchar_t* text, size_t length,
                               const wchar_t* clsid_text) {
    VARIANT result;
    DISPPARAMS args = {NULL, NULL, 0, 0};
    VariantInit(&result);
    if (control->lpVtbl->Invoke(control, id, &IID_NULL, 0, DISPATCH_PROPERTYGET,
                                &args, &result, NULL, NULL) != S_OK ||
        result.vt != VT_BSTR || !result.bstrVal ||
        SysStringLen(result.bstrVal) != length ||
        wmemcmp(result.bstrVal, text, length) != 0) {
        fwprintf(stderr, L"Property %ld expected [%ls], got [%ls] (VT %u)\n",
                 id, text,
                 result.vt == VT_BSTR && result.bstrVal ? result.bstrVal : L"",
                 (unsigned)result.vt);
        wfc_check_fail("unexpected file dialog property for", clsid_text);
    }
    VariantClear(&result);
}

static void expect_text(IDispatch* control, DISPID id, const wchar_t* text,
                        const wchar_t* clsid_text) {
    expect_text_length(control, id, text, wcslen(text), clsid_text);
}

static void check_multiple_files(IDispatch* control, const wchar_t* directory,
                                 const wchar_t* first, const wchar_t* second,
                                 const wchar_t* clsid_text) {
    wchar_t selection[2 * MAX_PATH + 4];
    wchar_t expected[3 * MAX_PATH];
    const wchar_t* first_name = wcsrchr(first, L'\\') + 1;
    const wchar_t* second_name = wcsrchr(second, L'\\') + 1;
    const size_t dir_length = wcslen(directory);
    /* The fixture's temporary directory ends in a backslash. Explorer
     * returns the directory without the trailing separator. */
    const int length = swprintf_s(
        expected, ARRAYSIZE(expected), L"%.*ls%lc%ls%lc%ls",
        (int)dir_length - 1, directory, L'\0', first_name, L'\0', second_name);
    if (length < 0 || swprintf_s(selection, ARRAYSIZE(selection),
                                 L"\"%ls\" \"%ls\"", first, second) < 0) {
        wfc_check_fail("cannot construct the multiselect fixture for",
                       clsid_text);
    }
    const LONG flags = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST |
                       OFN_NOCHANGEDIR;
    if (put_long(control, 27, 3 * MAX_PATH) != S_OK ||
        put_long(control, 7, flags) != S_OK ||
        put_text(control, 4, L"") != S_OK ||
        put_text(control, 3, L"All files|*.*") != S_OK ||
        put_long(control, 23, 1) != S_OK ||
        put_text(control, 1, first) != S_OK ||
        show_file(control, 30, first, clsid_text) != S_OK) {
        wfc_check_fail("cannot accept one file with multiselect enabled for",
                       clsid_text);
    }
    expect_text(control, 1, first, clsid_text);
    expect_text(control, 29, first_name, clsid_text);
    const HRESULT multiple = show_file(control, 30, selection, clsid_text);
    if (multiple != S_OK) {
        fprintf(stderr, "Multiple file selection returned %#lx\n",
                (unsigned long)multiple);
        wfc_check_fail("cannot accept multiple files for", clsid_text);
    }
    expect_text_length(control, 1, expected, (size_t)length, clsid_text);
    expect_text(control, 29, L"", clsid_text);
    DISPPARAMS args = {NULL, NULL, 0, 0};
    VARIANT result;
    VariantInit(&result);
    if (control->lpVtbl->Invoke(control, 7, &IID_NULL, 0, DISPATCH_PROPERTYGET,
                                &args, &result, NULL, NULL) != S_OK ||
        !property_equals(&result, VT_I4, flags | OFN_PATHMUSTEXIST)) {
        wfc_check_fail("multiselect returned unexpected Flags for", clsid_text);
    }
    VariantClear(&result);
    if (put_long(control, 27, (LONG)wcslen(first) + 5) != S_OK ||
        put_text(control, 1, first) != S_OK) {
        wfc_check_fail("cannot configure a small multiselect buffer for",
                       clsid_text);
    }
    const HRESULT buffer_result = show_file(control, 30, selection, clsid_text);
    if (buffer_result != (HRESULT)0x800a4ffcUL) {
        fprintf(stderr, "Small multiselect buffer returned %#lx\n",
                (unsigned long)buffer_result);
        wfc_check_fail(
            "undersized multiselect buffer returned the wrong error for",
            clsid_text);
    }
    expect_text(control, 1, first, clsid_text);
    expect_text(control, 29, L"", clsid_text);
}

static void check_file_dialogs(IDispatch* control, const wchar_t* clsid_text) {
    wchar_t short_directory[MAX_PATH];
    wchar_t directory[MAX_PATH];
    wchar_t existing[MAX_PATH];
    wchar_t save_as[MAX_PATH];
    wchar_t saved[MAX_PATH];
    const DWORD length =
        GetTempPathW(ARRAYSIZE(short_directory), short_directory);
    if (length == 0 || length >= ARRAYSIZE(short_directory)) {
        wfc_check_fail("cannot find the file dialog fixture directory for",
                       clsid_text);
    }
    const DWORD long_length =
        GetLongPathNameW(short_directory, directory, ARRAYSIZE(directory));
    if (long_length == 0 || long_length >= ARRAYSIZE(directory) ||
        !GetTempFileNameW(directory, L"wfc", 0, existing) ||
        FAILED(OleInitialize(NULL))) {
        wfc_check_fail("cannot prepare file dialog fixture for", clsid_text);
    }
    const wchar_t* extension = wcsrchr(existing, L'.');
    if (extension == NULL ||
        swprintf_s(save_as, ARRAYSIZE(save_as), L"%.*ls-\x00e9",
                   (int)(extension - existing), existing) < 0 ||
        swprintf_s(saved, ARRAYSIZE(saved), L"%ls.wfc", save_as) < 0) {
        wfc_check_fail("cannot prepare a Save As name for", clsid_text);
    }

    expect_text(control, 29, L"", clsid_text);
    if (put_long(control, 27, MAX_PATH) != S_OK ||
        put_long(control, 23, 2) != S_OK ||
        put_long(control, 7,
                 OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_EXPLORER) != S_OK ||
        put_text(control, 2, file_dialog_title) != S_OK ||
        put_text(control, 3, L"WFC files|*.wfc|All files|*.*") != S_OK ||
        put_text(control, 4, L"wfc") != S_OK ||
        put_text(control, 5, directory) != S_OK ||
        put_text(control, 29, L"ignored") != (HRESULT)0x800a017fUL ||
        put_text(control, 1, existing) != S_OK ||
        show_file(control, 30, existing, clsid_text) != S_OK) {
        wfc_check_fail("ShowOpen did not accept the fixture file for",
                       clsid_text);
    }
    expect_text(control, 1, existing, clsid_text);
    expect_text(control, 29, wcsrchr(existing, L'\\') + 1, clsid_text);
    if (put_text(control, 1, save_as) != S_OK) {
        wfc_check_fail("could not set an initial Save As name for", clsid_text);
    }
    expect_text(control, 29, wcsrchr(existing, L'\\') + 1, clsid_text);
    if (show_file(control, 31, save_as, clsid_text) != S_OK) {
        wfc_check_fail("ShowSave did not accept a name for", clsid_text);
    }
    expect_text(control, 1, saved, clsid_text);
    expect_text(control, 29, wcsrchr(saved, L'\\') + 1, clsid_text);
    if (put_long(control, 18, VARIANT_FALSE) != S_OK ||
        show_file(control, 30, NULL, clsid_text) != S_OK ||
        put_long(control, 18, VARIANT_TRUE) != S_OK ||
        show_file(control, 30, NULL, clsid_text) != (HRESULT)0x800a7ff3UL) {
        wfc_check_fail("ShowOpen cancellation differs for", clsid_text);
    }
    expect_text(control, 1, saved, clsid_text);
    expect_text(control, 29, wcsrchr(saved, L'\\') + 1, clsid_text);
    if (GetFileAttributesW(saved) != INVALID_FILE_ATTRIBUTES) {
        wfc_check_fail("ShowSave unexpectedly created a file for", clsid_text);
    }
    const HANDLE second = CreateFileW(saved, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                      FILE_ATTRIBUTE_NORMAL, NULL);
    if (second == INVALID_HANDLE_VALUE) {
        wfc_check_fail("cannot create a second selection for", clsid_text);
    }
    CloseHandle(second);
    check_multiple_files(control, directory, existing, saved, clsid_text);
    DeleteFileW(saved);
    DeleteFileW(existing);
    OleUninitialize();
}

/* Cases from WFC's control-probe-3/vb6-reference.txt. Test the captured
 * dispatch IDs directly so a client can call them without name lookup. */
/* FontName keeps the name of an installed font. Another name changes nothing,
 * without an error; the empty name clears it. */
static void check_font_name(IDispatch* control, const wchar_t* clsid_text) {
    static const struct {
        const wchar_t* put;
        const wchar_t* kept;
    } cases[] = {
        {L"no such font", L""},
        {L"Arial", L"Arial"},
        {L"no such font", L"Arial"},
        {L"arial", L"arial"},
        {L"", L""},
    };
    OLECHAR* names[1];
    DISPID id = 0;
    size_t i;
    names[0] = (OLECHAR*)L"FontName";
    if (control->lpVtbl->GetIDsOfNames(control, &IID_NULL, names, 1, 0, &id) !=
        S_OK) {
        wfc_check_fail("no FontName in", clsid_text);
    }
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (put_text(control, id, cases[i].put) != S_OK) {
            wfc_check_fail("FontName raised an error for", clsid_text);
        }
        expect_text(control, id, cases[i].kept, clsid_text);
    }
}

static void check_properties(const wchar_t* path, const wchar_t* clsid_text) {
    typedef HRESULT(__stdcall * get_class_object)(REFCLSID, REFIID, void**);
    static const struct {
        DISPID id;
        VARTYPE type;
        long initial;
        long accepted;
        long rejected;
    } cases[] = {
        {23, VT_I2, 0, 99, -1},                        /* FilterIndex */
        {27, VT_I2, 260, 1, 0},                        /* MaxFileSize */
        {36, VT_I4, 1, 2, 3},                          /* Orientation */
        {13, VT_I2, 0, 2, -1},                         /* FromPage */
        {14, VT_I2, 0, 3, -1},                         /* ToPage */
        {15, VT_I2, 0, 1, -1},                         /* Min */
        {16, VT_I2, 0, 5, -1},                         /* Max */
        {17, VT_I2, 1, 2, 0},                          /* Copies */
        {22, VT_BOOL, VARIANT_TRUE, VARIANT_FALSE, 0}, /* PrinterDefault */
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
    if (get == NULL || CLSIDFromString((LPOLESTR)clsid_text, &clsid) != S_OK ||
        get(&clsid, &IID_IClassFactory, (void**)&factory) != S_OK ||
        factory->lpVtbl->CreateInstance(factory, NULL, &IID_IDispatch,
                                        (void**)&control) != S_OK) {
        wfc_check_fail("cannot create control for", clsid_text);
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
                                     DISPATCH_PROPERTYGET, &none, &result, NULL,
                                     NULL);
        if (hr != S_OK ||
            !property_equals(&result, cases[i].type, cases[i].initial)) {
            wfc_check_fail("the captured property default differs for",
                           clsid_text);
        }
        argument.vt = VT_I4;
        argument.lVal = cases[i].accepted;
        if (control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                    DISPATCH_PROPERTYPUT, &put, NULL, NULL,
                                    NULL) != S_OK) {
            wfc_check_fail("a valid property value was refused for",
                           clsid_text);
        }
        if (cases[i].type != VT_BOOL) {
            argument.lVal = cases[i].rejected;
            hr = control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                         DISPATCH_PROPERTYPUT, &put, NULL,
                                         &exception, NULL);
            if (hr != DISP_E_EXCEPTION || (exception.scode & 0xFFFF) != 380) {
                wfc_check_fail("invalid property did not raise error 380 for",
                               clsid_text);
            }
            SysFreeString(exception.bstrSource);
            SysFreeString(exception.bstrDescription);
            SysFreeString(exception.bstrHelpFile);
        }
        hr = control->lpVtbl->Invoke(control, id, &IID_NULL, 0,
                                     DISPATCH_PROPERTYGET, &none, &result, NULL,
                                     NULL);
        if (hr != S_OK ||
            !property_equals(&result, cases[i].type, cases[i].accepted)) {
            wfc_check_fail("the last accepted value was not kept for",
                           clsid_text);
        }
    }
    check_font_size(control, clsid_text);
    check_color(control, clsid_text);
    check_file_dialogs(control, clsid_text);
    check_font_name(control, clsid_text);
    control->lpVtbl->Release(control);
    factory->lpVtbl->Release(factory);
    FreeLibrary(dll);
}

int main(int argc, char** argv) {
    if (argc == 4) {
        isolate_registry();
    }
    int checked = wfc_check_dll(argc, argv, L"comdlg32", kClasses,
                                sizeof(kClasses) / sizeof(kClasses[0]));
    if (checked != 0) {
        return checked;
    }
    wchar_t* path = wfc_check_widen(argv[1]);
    const wchar_t* factory_clsids[] = {
        kClasses[0].clsid,
        kClasses[0].ms_clsid,
        kCommonDialog2Clsid,
    };
    check_registration_restoration(path);
    SetEnvironmentVariableW(L"WFC_REGISTER_MICROSOFT_IDS", L"0");
    for (size_t i = 0; i < sizeof(factory_clsids) / sizeof(factory_clsids[0]);
         ++i) {
        checked = wfc_check_create(path, factory_clsids[i], L"HelpContext",
                                   L"ShowHelp");
        if (checked != 0) {
            return checked;
        }
        check_properties(path, factory_clsids[i]);
    }
    free(path);
    return 0;
}
