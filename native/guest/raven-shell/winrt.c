/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven shell component: Windows Runtime classes registered in the registry, as the runtime finds in-process classes on Windows.
 *
 * A class is looked up under HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\WindowsRuntime\ActivatableClassId\<class>, whose DllPath value names
 * the library that serves it; the library is loaded and its DllGetActivationFactory asked for the factory of the class. A class the
 * catalog does not carry falls to the guest package's own declarations, which the XAML component reads from the manifest beside the
 * executable. */
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <activation.h>
#include <windows.foundation.h>
#include <windows.storage.h>
#include <stddef.h>
#include "windows_storage_pickers.h"

typedef HRESULT (WINAPI *factory_function)(HSTRING, IActivationFactory **);
typedef HRESULT (WINAPI *package_server_function)(HSTRING, HSTRING *);

static const IID activation_factory = {0x00000035, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static void trace_package_server(const char *text);

/* Shapr3D 26.220's WelcomePage XBF has Click connector IDs which its generated
 * connector does not handle. Wrap the account-manager
 * statics interface so the XAML side can retain the exact manager instance the
 * app creates with its own API URLs, device/session IDs and callbacks. */
static const IID shapr_account_statics_iid = {0x1497b0cc, 0x4b28, 0x5e1d, {0xad, 0x28, 0x7e, 0x6e, 0x10, 0x56, 0xb6, 0xed}};
static const IID shapr_iid_inspectable = {0xaf86e2e0, 0xb12d, 0x4c6a, {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
static const WCHAR shapr_account_manager_name[] = L"Shapr.Account.MTAccountManager";
static volatile PVOID shapr_account_manager;

static const WCHAR file_save_picker_name[] = L"Windows.Storage.Pickers.FileSavePicker";
static const WCHAR folder_picker_class_name[] = L"Windows.Storage.Pickers.FolderPicker";
static const WCHAR folder_operation_type_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>";
static const IID folder_picker_iid = {0x084f7799, 0xf3fb, 0x400a, {0x99, 0xb1, 0x7b, 0x4a, 0x77, 0x2f, 0xd6, 0x0d}};
static const IID picker_iid_async_info = {0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID picker_iid_folder_operation = {0x6be9e7d7, 0xe83a, 0x5cbc, {0x80, 0x2c, 0x17, 0x68, 0x96, 0x0b, 0x52, 0xc3}};
static const IID picker_iid_string_vector = {0x98b9acc1, 0x4b56, 0x532e, {0xac, 0x73, 0x03, 0xd5, 0x29, 0x1c, 0xca, 0x90}};
static const IID picker_iid_string_vector_view = {0x2f13c006, 0xa03a, 0x5f69, {0xb0, 0x90, 0x75, 0xa4, 0x3e, 0x33, 0x42, 0x3e}};
const IID IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker = {
	0x3286ffcb, 0x617f, 0x4cc5, {0xaf, 0x6a, 0xb3, 0xfd, 0xf2, 0x9a, 0xd1, 0x45}
};

typedef struct folder_picker_iface folder_picker_iface;
typedef struct folder_picker_vtbl {
	HRESULT (WINAPI *QueryInterface)(folder_picker_iface *, REFIID, void **);
	ULONG (WINAPI *AddRef)(folder_picker_iface *);
	ULONG (WINAPI *Release)(folder_picker_iface *);
	HRESULT (WINAPI *GetIids)(folder_picker_iface *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(folder_picker_iface *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(folder_picker_iface *, TrustLevel *);
	HRESULT (WINAPI *get_ViewMode)(folder_picker_iface *, UINT32 *);
	HRESULT (WINAPI *put_ViewMode)(folder_picker_iface *, UINT32);
	HRESULT (WINAPI *get_SettingsIdentifier)(folder_picker_iface *, HSTRING *);
	HRESULT (WINAPI *put_SettingsIdentifier)(folder_picker_iface *, HSTRING);
	HRESULT (WINAPI *get_SuggestedStartLocation)(folder_picker_iface *, UINT32 *);
	HRESULT (WINAPI *put_SuggestedStartLocation)(folder_picker_iface *, UINT32);
	HRESULT (WINAPI *get_CommitButtonText)(folder_picker_iface *, HSTRING *);
	HRESULT (WINAPI *put_CommitButtonText)(folder_picker_iface *, HSTRING);
	HRESULT (WINAPI *get_FileTypeFilter)(folder_picker_iface *, __FIVector_1_HSTRING **);
	HRESULT (WINAPI *PickSingleFolderAsync)(folder_picker_iface *, __FIAsyncOperation_1_Windows__CStorage__CStorageFolder **);
} folder_picker_vtbl;
struct folder_picker_iface { const folder_picker_vtbl *lpVtbl; };

typedef struct folder_operation_vtbl {
	HRESULT (WINAPI *QueryInterface)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, REFIID, void **);
	ULONG (WINAPI *AddRef)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *);
	ULONG (WINAPI *Release)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *);
	HRESULT (WINAPI *GetIids)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, TrustLevel *);
	HRESULT (WINAPI *put_Completed)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder *);
	HRESULT (WINAPI *get_Completed)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder **);
	HRESULT (WINAPI *GetResults)(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __x_ABI_CWindows_CStorage_CIStorageFolder **);
} folder_operation_vtbl;

struct folder_picker {
	folder_picker_iface iface;
	IActivationFactory factory_iface;
	LONG refs;
	UINT32 view_mode;
	UINT32 suggested_start_location;
	HSTRING settings_identifier;
	HSTRING commit_button_text;
	__FIVector_1_HSTRING *file_type_filter;
};

struct folder_operation {
	__FIAsyncOperation_1_Windows__CStorage__CStorageFolder iface;
	IAsyncInfo info;
	LONG refs;
	CRITICAL_SECTION lock;
	__FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder *completed;
	BOOL closed;
	UINT32 id;
};

struct picker_string_vector {
	__FIVector_1_HSTRING vector;
	__FIVectorView_1_HSTRING view;
	LONG refs;
	HSTRING *items;
	UINT32 count;
	UINT32 capacity;
};

static const IID picker_iid_inspectable = {0xaf86e2e0, 0xb12d, 0x4c6a, {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
static LONG next_folder_operation_id;

static HRESULT WINAPI folder_picker_query(folder_picker_iface *, REFIID, void **);
static ULONG WINAPI folder_picker_addref(folder_picker_iface *);
static ULONG WINAPI folder_picker_release(folder_picker_iface *);
static HRESULT WINAPI folder_picker_iids(folder_picker_iface *, ULONG *, IID **);
static HRESULT WINAPI folder_picker_name(folder_picker_iface *, HSTRING *);
static HRESULT WINAPI folder_picker_trust(folder_picker_iface *, TrustLevel *);
static HRESULT WINAPI folder_picker_get_view(folder_picker_iface *, UINT32 *);
static HRESULT WINAPI folder_picker_put_view(folder_picker_iface *, UINT32);
static HRESULT WINAPI folder_picker_get_settings(folder_picker_iface *, HSTRING *);
static HRESULT WINAPI folder_picker_put_settings(folder_picker_iface *, HSTRING);
static HRESULT WINAPI folder_picker_get_location(folder_picker_iface *, UINT32 *);
static HRESULT WINAPI folder_picker_put_location(folder_picker_iface *, UINT32);
static HRESULT WINAPI folder_picker_get_commit(folder_picker_iface *, HSTRING *);
static HRESULT WINAPI folder_picker_put_commit(folder_picker_iface *, HSTRING);
static HRESULT WINAPI folder_picker_get_file_types(folder_picker_iface *, __FIVector_1_HSTRING **);
static HRESULT WINAPI folder_picker_pick(folder_picker_iface *, __FIAsyncOperation_1_Windows__CStorage__CStorageFolder **);

static const folder_picker_vtbl folder_picker_table = {
	folder_picker_query, folder_picker_addref, folder_picker_release, folder_picker_iids,
	folder_picker_name, folder_picker_trust, folder_picker_get_view, folder_picker_put_view,
	folder_picker_get_settings, folder_picker_put_settings, folder_picker_get_location,
	folder_picker_put_location, folder_picker_get_commit, folder_picker_put_commit,
	folder_picker_get_file_types, folder_picker_pick
};

static HRESULT WINAPI folder_operation_query(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, REFIID, void **);
static ULONG WINAPI folder_operation_addref(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *);
static ULONG WINAPI folder_operation_release(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *);
static HRESULT WINAPI folder_operation_iids(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, ULONG *, IID **);
static HRESULT WINAPI folder_operation_name(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, HSTRING *);
static HRESULT WINAPI folder_operation_trust(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, TrustLevel *);
static HRESULT WINAPI folder_operation_put_completed(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder *);
static HRESULT WINAPI folder_operation_get_completed(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder **);
static HRESULT WINAPI folder_operation_results(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *, __x_ABI_CWindows_CStorage_CIStorageFolder **);
static const folder_operation_vtbl folder_operation_table = {
	folder_operation_query, folder_operation_addref, folder_operation_release,
	folder_operation_iids, folder_operation_name, folder_operation_trust,
	folder_operation_put_completed, folder_operation_get_completed, folder_operation_results
};
static HRESULT WINAPI folder_operation_info_query(IAsyncInfo *, REFIID, void **);
static ULONG WINAPI folder_operation_info_addref(IAsyncInfo *);
static ULONG WINAPI folder_operation_info_release(IAsyncInfo *);
static HRESULT WINAPI folder_operation_info_iids(IAsyncInfo *, ULONG *, IID **);
static HRESULT WINAPI folder_operation_info_name(IAsyncInfo *, HSTRING *);
static HRESULT WINAPI folder_operation_info_trust(IAsyncInfo *, TrustLevel *);
static HRESULT WINAPI folder_operation_info_id(IAsyncInfo *, UINT32 *);
static HRESULT WINAPI folder_operation_info_status(IAsyncInfo *, AsyncStatus *);
static HRESULT WINAPI folder_operation_info_error(IAsyncInfo *, HRESULT *);
static HRESULT WINAPI folder_operation_info_cancel(IAsyncInfo *);
static HRESULT WINAPI folder_operation_info_close(IAsyncInfo *);
static const IAsyncInfoVtbl folder_operation_info_table = {
	folder_operation_info_query, folder_operation_info_addref, folder_operation_info_release,
	folder_operation_info_iids, folder_operation_info_name, folder_operation_info_trust,
	folder_operation_info_id, folder_operation_info_status, folder_operation_info_error,
	folder_operation_info_cancel, folder_operation_info_close
};

static const WCHAR picker_string_vector_name[] = L"Windows.Foundation.Collections.Vector`1<String>";
static HRESULT WINAPI picker_vector_query(__FIVector_1_HSTRING *, REFIID, void **);
static ULONG WINAPI picker_vector_addref(__FIVector_1_HSTRING *);
static ULONG WINAPI picker_vector_release(__FIVector_1_HSTRING *);
static HRESULT WINAPI picker_vector_iids(__FIVector_1_HSTRING *, ULONG *, IID **);
static HRESULT WINAPI picker_vector_name(__FIVector_1_HSTRING *, HSTRING *);
static HRESULT WINAPI picker_vector_trust(__FIVector_1_HSTRING *, TrustLevel *);
static HRESULT WINAPI picker_vector_get_at(__FIVector_1_HSTRING *, UINT32, HSTRING *);
static HRESULT WINAPI picker_vector_get_size(__FIVector_1_HSTRING *, UINT32 *);
static HRESULT WINAPI picker_vector_get_view(__FIVector_1_HSTRING *, __FIVectorView_1_HSTRING **);
static HRESULT WINAPI picker_vector_index_of(__FIVector_1_HSTRING *, HSTRING, UINT32 *, boolean *);
static HRESULT WINAPI picker_vector_set_at(__FIVector_1_HSTRING *, UINT32, HSTRING);
static HRESULT WINAPI picker_vector_insert_at(__FIVector_1_HSTRING *, UINT32, HSTRING);
static HRESULT WINAPI picker_vector_remove_at(__FIVector_1_HSTRING *, UINT32);
static HRESULT WINAPI picker_vector_append(__FIVector_1_HSTRING *, HSTRING);
static HRESULT WINAPI picker_vector_remove_end(__FIVector_1_HSTRING *);
static HRESULT WINAPI picker_vector_clear(__FIVector_1_HSTRING *);
static HRESULT WINAPI picker_vector_get_many(__FIVector_1_HSTRING *, UINT32, UINT32, HSTRING *, UINT32 *);
static HRESULT WINAPI picker_vector_replace_all(__FIVector_1_HSTRING *, UINT32, HSTRING *);
static const __FIVector_1_HSTRINGVtbl picker_vector_table = {
	picker_vector_query, picker_vector_addref, picker_vector_release,
	picker_vector_iids, picker_vector_name, picker_vector_trust,
	picker_vector_get_at, picker_vector_get_size, picker_vector_get_view, picker_vector_index_of,
	picker_vector_set_at, picker_vector_insert_at, picker_vector_remove_at, picker_vector_append,
	picker_vector_remove_end, picker_vector_clear, picker_vector_get_many, picker_vector_replace_all
};

static HRESULT WINAPI picker_view_query(__FIVectorView_1_HSTRING *, REFIID, void **);
static ULONG WINAPI picker_view_addref(__FIVectorView_1_HSTRING *);
static ULONG WINAPI picker_view_release(__FIVectorView_1_HSTRING *);
static HRESULT WINAPI picker_view_iids(__FIVectorView_1_HSTRING *, ULONG *, IID **);
static HRESULT WINAPI picker_view_name(__FIVectorView_1_HSTRING *, HSTRING *);
static HRESULT WINAPI picker_view_trust(__FIVectorView_1_HSTRING *, TrustLevel *);
static HRESULT WINAPI picker_view_get_at(__FIVectorView_1_HSTRING *, UINT32, HSTRING *);
static HRESULT WINAPI picker_view_get_size(__FIVectorView_1_HSTRING *, UINT32 *);
static HRESULT WINAPI picker_view_index_of(__FIVectorView_1_HSTRING *, HSTRING, UINT32 *, boolean *);
static HRESULT WINAPI picker_view_get_many(__FIVectorView_1_HSTRING *, UINT32, UINT32, HSTRING *, UINT32 *);
static const __FIVectorView_1_HSTRINGVtbl picker_view_table = {
	picker_view_query, picker_view_addref, picker_view_release,
	picker_view_iids, picker_view_name, picker_view_trust,
	picker_view_get_at, picker_view_get_size, picker_view_index_of, picker_view_get_many
};

struct file_save_picker {
	__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker iface;
	LONG refs;
	HSTRING settings_identifier;
	HSTRING commit_button_text;
	HSTRING default_extension;
	HSTRING suggested_file_name;
	IUnknown *suggested_save_file;
	UINT32 suggested_start_location;
};

static HRESULT WINAPI picker_query(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, REFIID, void **);
static ULONG WINAPI picker_addref(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *);
static ULONG WINAPI picker_release(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *);
static HRESULT WINAPI picker_iids(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, ULONG *, IID **);
static HRESULT WINAPI picker_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, HSTRING *);
static HRESULT WINAPI picker_trust(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, TrustLevel *);
static HRESULT WINAPI picker_get_settings(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_settings(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_location(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_location(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_commit(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_commit(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_file_types(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_extension(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_extension(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_get_file_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_put_file_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);
static HRESULT WINAPI picker_pick_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *, uint64_t);

static const __x_ABI_CWindows_CStorage_CPickers_CIFileSavePickerVtbl file_save_picker_vtable = {
	picker_query, picker_addref, picker_release, picker_iids, picker_name, picker_trust,
	picker_get_settings, picker_put_settings, picker_get_location, picker_put_location,
	picker_get_commit, picker_put_commit, picker_get_file_types, picker_get_extension,
	picker_put_extension, picker_get_save_file, picker_put_save_file, picker_get_file_name,
	picker_put_file_name, picker_pick_save_file
};

static HRESULT WINAPI picker_factory_query(IActivationFactory *, REFIID, void **);
static ULONG WINAPI picker_factory_addref(IActivationFactory *);
static ULONG WINAPI picker_factory_release(IActivationFactory *);
static HRESULT WINAPI picker_factory_iids(IActivationFactory *, ULONG *, IID **);
static HRESULT WINAPI picker_factory_name(IActivationFactory *, HSTRING *);
static HRESULT WINAPI picker_factory_trust(IActivationFactory *, TrustLevel *);
static HRESULT WINAPI picker_factory_activate(IActivationFactory *, IInspectable **);
static IActivationFactory file_save_picker_factory = { &(const IActivationFactoryVtbl){
	picker_factory_query, picker_factory_addref, picker_factory_release, picker_factory_iids,
	picker_factory_name, picker_factory_trust, picker_factory_activate
} };

static HRESULT WINAPI folder_factory_query(IActivationFactory *, REFIID, void **);
static ULONG WINAPI folder_factory_addref(IActivationFactory *);
static ULONG WINAPI folder_factory_release(IActivationFactory *);
static HRESULT WINAPI folder_factory_iids(IActivationFactory *, ULONG *, IID **);
static HRESULT WINAPI folder_factory_name(IActivationFactory *, HSTRING *);
static HRESULT WINAPI folder_factory_trust(IActivationFactory *, TrustLevel *);
static HRESULT WINAPI folder_factory_activate(IActivationFactory *, IInspectable **);
static IActivationFactory folder_picker_factory = { &(const IActivationFactoryVtbl){
	folder_factory_query, folder_factory_addref, folder_factory_release, folder_factory_iids,
	folder_factory_name, folder_factory_trust, folder_factory_activate
} };

static struct file_save_picker *picker_owner(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface)
{
	return (struct file_save_picker *)iface;
}

static HRESULT picker_copy_string(HSTRING *destination, HSTRING source)
{
	HSTRING copy = NULL;
	HRESULT result = source ? WindowsDuplicateString(source, &copy) : S_OK;
	if (FAILED(result)) return result;
	if (*destination) WindowsDeleteString(*destination);
	*destination = copy;
	return S_OK;
}

static HRESULT WINAPI picker_query(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) ||
		IsEqualIID(iid, &IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker)) {
		*out = iface;
		picker_addref(iface);
		return S_OK;
	}
	return E_NOINTERFACE;
}

static ULONG WINAPI picker_addref(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface)
{
	return (ULONG)InterlockedIncrement(&picker_owner(iface)->refs);
}

static ULONG WINAPI picker_release(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface)
{
	struct file_save_picker *self = picker_owner(iface);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->settings_identifier) WindowsDeleteString(self->settings_identifier);
		if (self->commit_button_text) WindowsDeleteString(self->commit_button_text);
		if (self->default_extension) WindowsDeleteString(self->default_extension);
		if (self->suggested_file_name) WindowsDeleteString(self->suggested_file_name);
		if (self->suggested_save_file) IUnknown_Release(self->suggested_save_file);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI picker_iids(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	**iids = IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker;
	*count = 1;
	return S_OK;
}

static HRESULT WINAPI picker_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, HSTRING *name)
{
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(file_save_picker_name, ARRAYSIZE(file_save_picker_name) - 1, name);
}

static HRESULT WINAPI picker_trust(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, TrustLevel *level)
{
	(void)iface;
	if (!level) return E_POINTER;
	*level = FullTrust;
	return S_OK;
}

static HRESULT picker_get_string(HSTRING value, uint64_t out)
{
	if (!out) return E_POINTER;
	*(HSTRING *)(uintptr_t)out = NULL;
	return value ? WindowsDuplicateString(value, (HSTRING *)(uintptr_t)out) : S_OK;
}

static HRESULT WINAPI picker_get_settings(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ return picker_get_string(picker_owner(iface)->settings_identifier, out); }
static HRESULT WINAPI picker_put_settings(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ return picker_copy_string(&picker_owner(iface)->settings_identifier, (HSTRING)(uintptr_t)value); }
static HRESULT WINAPI picker_get_location(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ if (!out) return E_POINTER; *(UINT32 *)(uintptr_t)out = picker_owner(iface)->suggested_start_location; return S_OK; }
static HRESULT WINAPI picker_put_location(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ picker_owner(iface)->suggested_start_location = (UINT32)value; return S_OK; }
static HRESULT WINAPI picker_get_commit(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ return picker_get_string(picker_owner(iface)->commit_button_text, out); }
static HRESULT WINAPI picker_put_commit(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ return picker_copy_string(&picker_owner(iface)->commit_button_text, (HSTRING)(uintptr_t)value); }
static HRESULT WINAPI picker_get_file_types(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ (void)iface; if (!out) return E_POINTER; *(void **)(uintptr_t)out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI picker_get_extension(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ return picker_get_string(picker_owner(iface)->default_extension, out); }
static HRESULT WINAPI picker_put_extension(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ return picker_copy_string(&picker_owner(iface)->default_extension, (HSTRING)(uintptr_t)value); }
static HRESULT WINAPI picker_get_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ if (!out) return E_POINTER; *(IUnknown **)(uintptr_t)out = picker_owner(iface)->suggested_save_file; if (picker_owner(iface)->suggested_save_file) IUnknown_AddRef(picker_owner(iface)->suggested_save_file); return S_OK; }
static HRESULT WINAPI picker_put_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ struct file_save_picker *self = picker_owner(iface); IUnknown *file = (IUnknown *)(uintptr_t)value; if (file) IUnknown_AddRef(file); if (self->suggested_save_file) IUnknown_Release(self->suggested_save_file); self->suggested_save_file = file; return S_OK; }
static HRESULT WINAPI picker_get_file_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ return picker_get_string(picker_owner(iface)->suggested_file_name, out); }
static HRESULT WINAPI picker_put_file_name(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t value)
{ return picker_copy_string(&picker_owner(iface)->suggested_file_name, (HSTRING)(uintptr_t)value); }
static HRESULT WINAPI picker_pick_save_file(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *iface, uint64_t out)
{ (void)iface; if (!out) return E_POINTER; *(void **)(uintptr_t)out = NULL; return E_NOTIMPL; }

static struct folder_picker *folder_picker_owner(folder_picker_iface *iface)
{ return (struct folder_picker *)iface; }
static HRESULT WINAPI folder_picker_query(folder_picker_iface *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) || IsEqualIID(iid, &folder_picker_iid)) {
		*out = iface;
		folder_picker_addref(iface);
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI folder_picker_addref(folder_picker_iface *iface)
{ return (ULONG)InterlockedIncrement(&folder_picker_owner(iface)->refs); }
static ULONG WINAPI folder_picker_release(folder_picker_iface *iface)
{
	struct folder_picker *self = folder_picker_owner(iface);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->settings_identifier) WindowsDeleteString(self->settings_identifier);
		if (self->commit_button_text) WindowsDeleteString(self->commit_button_text);
		if (self->file_type_filter) self->file_type_filter->lpVtbl->Release(self->file_type_filter);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI folder_picker_iids(folder_picker_iface *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	**iids = folder_picker_iid;
	*count = 1;
	return S_OK;
}
static HRESULT WINAPI folder_picker_name(folder_picker_iface *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(folder_picker_class_name, ARRAYSIZE(folder_picker_class_name)-1, name); }
static HRESULT WINAPI folder_picker_trust(folder_picker_iface *iface, TrustLevel *level)
{ (void)iface; if (!level) return E_POINTER; *level = FullTrust; return S_OK; }
static HRESULT WINAPI folder_picker_get_view(folder_picker_iface *iface, UINT32 *value)
{ if (!value) return E_POINTER; *value = folder_picker_owner(iface)->view_mode; return S_OK; }
static HRESULT WINAPI folder_picker_put_view(folder_picker_iface *iface, UINT32 value)
{ folder_picker_owner(iface)->view_mode = value; return S_OK; }
static HRESULT WINAPI folder_picker_get_settings(folder_picker_iface *iface, HSTRING *value)
{ return picker_get_string(folder_picker_owner(iface)->settings_identifier, (uint64_t)(uintptr_t)value); }
static HRESULT WINAPI folder_picker_put_settings(folder_picker_iface *iface, HSTRING value)
{ return picker_copy_string(&folder_picker_owner(iface)->settings_identifier, value); }
static HRESULT WINAPI folder_picker_get_location(folder_picker_iface *iface, UINT32 *value)
{ if (!value) return E_POINTER; *value = folder_picker_owner(iface)->suggested_start_location; return S_OK; }
static HRESULT WINAPI folder_picker_put_location(folder_picker_iface *iface, UINT32 value)
{ folder_picker_owner(iface)->suggested_start_location = value; return S_OK; }
static HRESULT WINAPI folder_picker_get_commit(folder_picker_iface *iface, HSTRING *value)
{ return picker_get_string(folder_picker_owner(iface)->commit_button_text, (uint64_t)(uintptr_t)value); }
static HRESULT WINAPI folder_picker_put_commit(folder_picker_iface *iface, HSTRING value)
{ return picker_copy_string(&folder_picker_owner(iface)->commit_button_text, value); }
static HRESULT WINAPI folder_picker_get_file_types(folder_picker_iface *iface, __FIVector_1_HSTRING **value)
{ if (!value) return E_POINTER; *value = folder_picker_owner(iface)->file_type_filter; if (*value) (*value)->lpVtbl->AddRef(*value); return *value ? S_OK : E_OUTOFMEMORY; }

static struct picker_string_vector *picker_vector_owner(__FIVector_1_HSTRING *iface)
{ return (struct picker_string_vector *)iface; }
static struct picker_string_vector *picker_view_owner(__FIVectorView_1_HSTRING *iface)
{ return (struct picker_string_vector *)((char *)iface - offsetof(struct picker_string_vector, view)); }
static HRESULT picker_vector_query_common(struct picker_string_vector *self, REFIID iid, void **out, BOOL view)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable))
		*out = view ? (void *)&self->view : (void *)&self->vector;
	else if (IsEqualIID(iid, &picker_iid_string_vector) && !view) *out = &self->vector;
	else if (IsEqualIID(iid, &picker_iid_string_vector_view)) *out = &self->view;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG picker_vector_addref_common(struct picker_string_vector *self)
{ return (ULONG)InterlockedIncrement(&self->refs); }
static ULONG picker_vector_release_common(struct picker_string_vector *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		for (UINT32 i=0; i<self->count; ++i) if (self->items[i]) WindowsDeleteString(self->items[i]);
		HeapFree(GetProcessHeap(), 0, self->items);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}
static HRESULT picker_vector_iids_common(ULONG *count, IID **iids, REFIID iid)
{ if (!count || !iids) return E_POINTER; *iids=CoTaskMemAlloc(sizeof **iids); if(!*iids){*count=0;return E_OUTOFMEMORY;} **iids=*iid; *count=1; return S_OK; }
static HRESULT picker_vector_name_common(HSTRING *name)
{ static const WCHAR class_name[]=L"Windows.Foundation.Collections.Vector`1<String>"; if(!name)return E_POINTER; return WindowsCreateString(class_name,ARRAYSIZE(class_name)-1,name); }
static HRESULT picker_vector_trust_common(TrustLevel *level)
{ if(!level)return E_POINTER; *level=BaseTrust; return S_OK; }
static HRESULT picker_vector_get_common(struct picker_string_vector *self, UINT32 index, HSTRING *value)
{ if(!value)return E_POINTER; *value=NULL; if(index>=self->count)return E_BOUNDS; return WindowsDuplicateString(self->items[index],value); }
static HRESULT picker_vector_size_common(struct picker_string_vector *self, UINT32 *value)
{ if(!value)return E_POINTER; *value=self->count; return S_OK; }
static HRESULT picker_vector_index_common(struct picker_string_vector *self,HSTRING element,UINT32 *index,boolean *found)
{
	if(!index||!found)return E_POINTER;*index=0;*found=FALSE;
	for(UINT32 i=0;i<self->count;++i){INT32 order=0;if(SUCCEEDED(WindowsCompareStringOrdinal(self->items[i],element,&order))&&!order){*index=i;*found=TRUE;break;}}
	return S_OK;
}
static HRESULT picker_vector_reserve(struct picker_string_vector *self,UINT32 count)
{
	if(count<=self->capacity)return S_OK;
	UINT32 capacity=self->capacity?self->capacity*2:4;
	while(capacity<count){if(capacity>UINT32_MAX/2)return E_OUTOFMEMORY;capacity*=2;}
	HSTRING *items=self->items ? HeapReAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,self->items,capacity*sizeof *items) :
		HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,capacity*sizeof *items);
	if(!items)return E_OUTOFMEMORY;self->items=items;self->capacity=capacity;return S_OK;
}
static HRESULT picker_vector_insert_common(struct picker_string_vector *self,UINT32 index,HSTRING value)
{
	if(index>self->count)return E_BOUNDS;HRESULT hr=picker_vector_reserve(self,self->count+1);if(FAILED(hr))return hr;
	HSTRING copy=NULL;hr=WindowsDuplicateString(value,&copy);if(FAILED(hr))return hr;
	memmove(&self->items[index+1],&self->items[index],(self->count-index)*sizeof *self->items);
	self->items[index]=copy;++self->count;return S_OK;
}
static HRESULT picker_vector_remove_common(struct picker_string_vector *self,UINT32 index)
{
	if(index>=self->count)return E_BOUNDS;if(self->items[index])WindowsDeleteString(self->items[index]);
	memmove(&self->items[index],&self->items[index+1],(self->count-index-1)*sizeof *self->items);self->items[--self->count]=NULL;return S_OK;
}
static HRESULT picker_vector_copy_many(struct picker_string_vector *self,UINT32 start,UINT32 size,HSTRING *items,UINT32 *actual)
{
	UINT32 count=0;if(!actual)return E_POINTER;*actual=0;if(start>self->count)return E_BOUNDS;if(size&&!items)return E_POINTER;
	for(;count<size&&start+count<self->count;++count){HRESULT hr=WindowsDuplicateString(self->items[start+count],&items[count]);if(FAILED(hr)){*actual=count;return hr;}}
	*actual=count;return S_OK;
}
static HRESULT WINAPI picker_vector_query(__FIVector_1_HSTRING *iface,REFIID iid,void **out)
{return picker_vector_query_common(picker_vector_owner(iface),iid,out,FALSE);}
static ULONG WINAPI picker_vector_addref(__FIVector_1_HSTRING *iface)
{return picker_vector_addref_common(picker_vector_owner(iface));}
static ULONG WINAPI picker_vector_release(__FIVector_1_HSTRING *iface)
{return picker_vector_release_common(picker_vector_owner(iface));}
static HRESULT WINAPI picker_vector_iids(__FIVector_1_HSTRING *iface,ULONG *count,IID **iids)
{(void)iface;return picker_vector_iids_common(count,iids,&picker_iid_string_vector);}
static HRESULT WINAPI picker_vector_name(__FIVector_1_HSTRING *iface,HSTRING *name)
{(void)iface;return picker_vector_name_common(name);}
static HRESULT WINAPI picker_vector_trust(__FIVector_1_HSTRING *iface,TrustLevel *level)
{(void)iface;return picker_vector_trust_common(level);}
static HRESULT WINAPI picker_vector_get_at(__FIVector_1_HSTRING *iface,UINT32 index,HSTRING *value)
{return picker_vector_get_common(picker_vector_owner(iface),index,value);}
static HRESULT WINAPI picker_vector_get_size(__FIVector_1_HSTRING *iface,UINT32 *value)
{return picker_vector_size_common(picker_vector_owner(iface),value);}
static HRESULT WINAPI picker_vector_get_view(__FIVector_1_HSTRING *iface,__FIVectorView_1_HSTRING **value)
{if(!value)return E_POINTER;*value=&picker_vector_owner(iface)->view;picker_vector_addref_common(picker_vector_owner(iface));return S_OK;}
static HRESULT WINAPI picker_vector_index_of(__FIVector_1_HSTRING *iface,HSTRING element,UINT32 *index,boolean *found)
{return picker_vector_index_common(picker_vector_owner(iface),element,index,found);}
static HRESULT WINAPI picker_vector_set_at(__FIVector_1_HSTRING *iface,UINT32 index,HSTRING value)
{struct picker_string_vector *self=picker_vector_owner(iface);HSTRING copy=NULL;if(index>=self->count)return E_BOUNDS;HRESULT hr=WindowsDuplicateString(value,&copy);if(FAILED(hr))return hr;if(self->items[index])WindowsDeleteString(self->items[index]);self->items[index]=copy;return S_OK;}
static HRESULT WINAPI picker_vector_insert_at(__FIVector_1_HSTRING *iface,UINT32 index,HSTRING value)
{return picker_vector_insert_common(picker_vector_owner(iface),index,value);}
static HRESULT WINAPI picker_vector_remove_at(__FIVector_1_HSTRING *iface,UINT32 index)
{return picker_vector_remove_common(picker_vector_owner(iface),index);}
static HRESULT WINAPI picker_vector_append(__FIVector_1_HSTRING *iface,HSTRING value)
{struct picker_string_vector *self=picker_vector_owner(iface);return picker_vector_insert_common(self,self->count,value);}
static HRESULT WINAPI picker_vector_remove_end(__FIVector_1_HSTRING *iface)
{struct picker_string_vector *self=picker_vector_owner(iface);return self->count?picker_vector_remove_common(self,self->count-1):E_BOUNDS;}
static HRESULT WINAPI picker_vector_clear(__FIVector_1_HSTRING *iface)
{struct picker_string_vector *self=picker_vector_owner(iface);while(self->count)picker_vector_remove_common(self,self->count-1);return S_OK;}
static HRESULT WINAPI picker_vector_get_many(__FIVector_1_HSTRING *iface,UINT32 start,UINT32 size,HSTRING *items,UINT32 *actual)
{return picker_vector_copy_many(picker_vector_owner(iface),start,size,items,actual);}
static HRESULT WINAPI picker_vector_replace_all(__FIVector_1_HSTRING *iface,UINT32 size,HSTRING *items)
{
	struct picker_string_vector *self=picker_vector_owner(iface);HSTRING *copy=NULL;if(size&&!items)return E_POINTER;
	if(size){copy=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,size*sizeof *copy);if(!copy)return E_OUTOFMEMORY;for(UINT32 i=0;i<size;++i){HRESULT hr=WindowsDuplicateString(items[i],&copy[i]);if(FAILED(hr)){while(i)WindowsDeleteString(copy[--i]);HeapFree(GetProcessHeap(),0,copy);return hr;}}}
	for(UINT32 i=0;i<self->count;++i)if(self->items[i])WindowsDeleteString(self->items[i]);HeapFree(GetProcessHeap(),0,self->items);self->items=copy;self->count=size;self->capacity=size;return S_OK;
}
static HRESULT WINAPI picker_view_query(__FIVectorView_1_HSTRING *iface,REFIID iid,void **out)
{return picker_vector_query_common(picker_view_owner(iface),iid,out,TRUE);}
static ULONG WINAPI picker_view_addref(__FIVectorView_1_HSTRING *iface)
{return picker_vector_addref_common(picker_view_owner(iface));}
static ULONG WINAPI picker_view_release(__FIVectorView_1_HSTRING *iface)
{return picker_vector_release_common(picker_view_owner(iface));}
static HRESULT WINAPI picker_view_iids(__FIVectorView_1_HSTRING *iface,ULONG *count,IID **iids)
{(void)iface;return picker_vector_iids_common(count,iids,&picker_iid_string_vector_view);}
static HRESULT WINAPI picker_view_name(__FIVectorView_1_HSTRING *iface,HSTRING *name)
{(void)iface;return picker_vector_name_common(name);}
static HRESULT WINAPI picker_view_trust(__FIVectorView_1_HSTRING *iface,TrustLevel *level)
{(void)iface;return picker_vector_trust_common(level);}
static HRESULT WINAPI picker_view_get_at(__FIVectorView_1_HSTRING *iface,UINT32 index,HSTRING *value)
{return picker_vector_get_common(picker_view_owner(iface),index,value);}
static HRESULT WINAPI picker_view_get_size(__FIVectorView_1_HSTRING *iface,UINT32 *value)
{return picker_vector_size_common(picker_view_owner(iface),value);}
static HRESULT WINAPI picker_view_index_of(__FIVectorView_1_HSTRING *iface,HSTRING element,UINT32 *index,boolean *found)
{return picker_vector_index_common(picker_view_owner(iface),element,index,found);}
static HRESULT WINAPI picker_view_get_many(__FIVectorView_1_HSTRING *iface,UINT32 start,UINT32 size,HSTRING *items,UINT32 *actual)
{return picker_vector_copy_many(picker_view_owner(iface),start,size,items,actual);}

static struct folder_operation *folder_operation_owner(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface)
{ return (struct folder_operation *)iface; }
static HRESULT WINAPI folder_operation_query(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface, REFIID iid, void **out)
{
	struct folder_operation *self = folder_operation_owner(iface);
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) ||
		IsEqualIID(iid, &IID_IAgileObject) || IsEqualIID(iid, &picker_iid_folder_operation)) *out = iface;
	else if (IsEqualIID(iid, &picker_iid_async_info)) *out = &self->info;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG WINAPI folder_operation_addref(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface)
{ return (ULONG)InterlockedIncrement(&folder_operation_owner(iface)->refs); }
static ULONG WINAPI folder_operation_release(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface)
{
	struct folder_operation *self = folder_operation_owner(iface);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->completed) self->completed->lpVtbl->Release(self->completed);
		DeleteCriticalSection(&self->lock);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI folder_operation_iids(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI folder_operation_name(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(folder_operation_type_name, ARRAYSIZE(folder_operation_type_name)-1, name); }
static HRESULT WINAPI folder_operation_trust(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface, TrustLevel *level)
{ (void)iface; if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI folder_operation_put_completed(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface,
	__FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder *handler)
{
	struct folder_operation *self = folder_operation_owner(iface);
	if (!handler) return E_POINTER;
	EnterCriticalSection(&self->lock);
	if (self->closed) { LeaveCriticalSection(&self->lock); return (HRESULT)0x8000000e; }
	if (self->completed) { LeaveCriticalSection(&self->lock); return (HRESULT)0x80000018; }
	self->completed = handler;
	handler->lpVtbl->AddRef(handler);
	LeaveCriticalSection(&self->lock);
	return handler->lpVtbl->Invoke(handler, iface, Canceled);
}
static HRESULT WINAPI folder_operation_get_completed(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface,
	__FIAsyncOperationCompletedHandler_1_Windows__CStorage__CStorageFolder **handler)
{
	struct folder_operation *self = folder_operation_owner(iface);
	if (!handler) return E_POINTER;
	*handler = NULL;
	EnterCriticalSection(&self->lock);
	if (self->closed) { LeaveCriticalSection(&self->lock); return (HRESULT)0x8000000e; }
	if ((*handler = self->completed)) (*handler)->lpVtbl->AddRef(*handler);
	LeaveCriticalSection(&self->lock);
	return S_OK;
}
static HRESULT WINAPI folder_operation_results(__FIAsyncOperation_1_Windows__CStorage__CStorageFolder *iface,
	__x_ABI_CWindows_CStorage_CIStorageFolder **result)
{
	struct folder_operation *self = folder_operation_owner(iface);
	if (!result) return E_POINTER;
	*result = NULL;
	EnterCriticalSection(&self->lock);
	HRESULT hr = self->closed ? (HRESULT)0x8000000e : E_ABORT;
	LeaveCriticalSection(&self->lock);
	return hr;
}
static struct folder_operation *folder_operation_from_info(IAsyncInfo *iface)
{ return (struct folder_operation *)((char *)iface - offsetof(struct folder_operation, info)); }
static HRESULT WINAPI folder_operation_info_query(IAsyncInfo *iface, REFIID iid, void **out)
{ return folder_operation_query(&folder_operation_from_info(iface)->iface, iid, out); }
static ULONG WINAPI folder_operation_info_addref(IAsyncInfo *iface)
{ return folder_operation_addref(&folder_operation_from_info(iface)->iface); }
static ULONG WINAPI folder_operation_info_release(IAsyncInfo *iface)
{ return folder_operation_release(&folder_operation_from_info(iface)->iface); }
static HRESULT WINAPI folder_operation_info_iids(IAsyncInfo *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count=0; *iids=NULL; return S_OK; }
static HRESULT WINAPI folder_operation_info_name(IAsyncInfo *iface, HSTRING *name)
{ return folder_operation_name(&folder_operation_from_info(iface)->iface, name); }
static HRESULT WINAPI folder_operation_info_trust(IAsyncInfo *iface, TrustLevel *level)
{ return folder_operation_trust(&folder_operation_from_info(iface)->iface, level); }
static HRESULT WINAPI folder_operation_info_id(IAsyncInfo *iface, UINT32 *id)
{ if (!id) return E_POINTER; *id=folder_operation_from_info(iface)->id; return S_OK; }
static HRESULT WINAPI folder_operation_info_status(IAsyncInfo *iface, AsyncStatus *status)
{ (void)iface; if (!status) return E_POINTER; *status=Canceled; return S_OK; }
static HRESULT WINAPI folder_operation_info_error(IAsyncInfo *iface, HRESULT *error)
{ (void)iface; if (!error) return E_POINTER; *error=E_ABORT; return S_OK; }
static HRESULT WINAPI folder_operation_info_cancel(IAsyncInfo *iface) { (void)iface; return S_OK; }
static HRESULT WINAPI folder_operation_info_close(IAsyncInfo *iface)
{
	struct folder_operation *self=folder_operation_from_info(iface);
	EnterCriticalSection(&self->lock); self->closed=TRUE; LeaveCriticalSection(&self->lock); return S_OK;
}
static HRESULT WINAPI folder_picker_pick(folder_picker_iface *iface,
	__FIAsyncOperation_1_Windows__CStorage__CStorageFolder **result)
{
	struct folder_operation *operation;
	(void)iface;
	if (!result) return E_POINTER;
	*result=NULL;
	operation=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *operation);
	if (!operation) return E_OUTOFMEMORY;
	operation->iface.lpVtbl=(const __FIAsyncOperation_1_Windows__CStorage__CStorageFolderVtbl *)&folder_operation_table;
	operation->info.lpVtbl=&folder_operation_info_table;
	operation->refs=1;
	operation->id=(UINT32)InterlockedIncrement(&next_folder_operation_id);
	InitializeCriticalSection(&operation->lock);
	*result=&operation->iface;
	OutputDebugStringA("raven-shell: FolderPicker.PickSingleFolderAsync completed as cancelled\n");
	return S_OK;
}

static HRESULT WINAPI picker_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) || IsEqualIID(iid, &activation_factory)) {
		*out = iface;
		IActivationFactory_AddRef(iface);
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI picker_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI picker_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI picker_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *iids = CoTaskMemAlloc(sizeof **iids); if (!*iids) { *count = 0; return E_OUTOFMEMORY; } **iids = activation_factory; *count = 1; return S_OK; }
static HRESULT WINAPI picker_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(file_save_picker_name, ARRAYSIZE(file_save_picker_name) - 1, name); }
static HRESULT WINAPI picker_factory_trust(IActivationFactory *iface, TrustLevel *level)
{ (void)iface; if (!level) return E_POINTER; *level = FullTrust; return S_OK; }
static HRESULT WINAPI picker_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	struct file_save_picker *self;
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	self = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *self);
	if (!self) return E_OUTOFMEMORY;
	self->iface.lpVtbl = &file_save_picker_vtable;
	self->refs = 1;
	*out = (IInspectable *)&self->iface;
	OutputDebugStringA("raven-shell: activated FileSavePicker compatibility object\n");
	return S_OK;
}

static HRESULT WINAPI folder_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) || IsEqualIID(iid, &activation_factory)) {
		*out = iface;
		IActivationFactory_AddRef(iface);
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI folder_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI folder_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI folder_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *iids=CoTaskMemAlloc(sizeof **iids); if(!*iids){*count=0;return E_OUTOFMEMORY;} **iids=activation_factory; *count=1; return S_OK; }
static HRESULT WINAPI folder_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(folder_picker_class_name, ARRAYSIZE(folder_picker_class_name)-1, name); }
static HRESULT WINAPI folder_factory_trust(IActivationFactory *iface, TrustLevel *level)
{ (void)iface; if (!level) return E_POINTER; *level=FullTrust; return S_OK; }
static HRESULT WINAPI folder_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	struct folder_picker *self;
	(void)iface;
	if (!out) return E_POINTER;
	*out=NULL;
	self=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *self);
	if (!self) return E_OUTOFMEMORY;
	self->iface.lpVtbl=&folder_picker_table;
	self->refs=1;
	self->view_mode=0;
	self->suggested_start_location=9;
	struct picker_string_vector *filter=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *filter);
	if (!filter) { HeapFree(GetProcessHeap(),0,self); return E_OUTOFMEMORY; }
	filter->vector.lpVtbl=&picker_vector_table;
	filter->view.lpVtbl=&picker_view_table;
	filter->refs=1;
	self->file_type_filter=&filter->vector;
	*out=(IInspectable *)&self->iface;
	OutputDebugStringA("raven-shell: activated FolderPicker compatibility object\n");
	return S_OK;
}

struct shapr_account_statics_proxy {
	const void *lpVtbl;
	LONG refs;
	void *target;
};

typedef HRESULT (WINAPI *shapr_make_fn)(void *, HSTRING, IInspectable *, HSTRING, HSTRING, HSTRING, HSTRING,
	HSTRING, HSTRING, HSTRING, HSTRING, boolean, HSTRING, IInspectable *, IInspectable *, IInspectable *, void **);
typedef HRESULT (WINAPI *shapr_login_url_fn)(void *, boolean, HSTRING *);

static HRESULT WINAPI shapr_statics_query(struct shapr_account_statics_proxy *, REFIID, void **);
static ULONG WINAPI shapr_statics_addref(struct shapr_account_statics_proxy *);
static ULONG WINAPI shapr_statics_release(struct shapr_account_statics_proxy *);
static HRESULT WINAPI shapr_statics_iids(struct shapr_account_statics_proxy *, ULONG *, IID **);
static HRESULT WINAPI shapr_statics_name(struct shapr_account_statics_proxy *, HSTRING *);
static HRESULT WINAPI shapr_statics_trust(struct shapr_account_statics_proxy *, TrustLevel *);
static HRESULT WINAPI shapr_statics_make(struct shapr_account_statics_proxy *, HSTRING, IInspectable *, HSTRING, HSTRING,
	HSTRING, HSTRING, HSTRING, HSTRING, HSTRING, HSTRING, boolean, HSTRING, IInspectable *, IInspectable *, IInspectable *, void **);
static HRESULT WINAPI shapr_statics_keys(struct shapr_account_statics_proxy *, HSTRING *);

static const void *const shapr_account_statics_vtable[] = {
	shapr_statics_query, shapr_statics_addref, shapr_statics_release, shapr_statics_iids,
	shapr_statics_name, shapr_statics_trust, shapr_statics_make, shapr_statics_keys
};

static ULONG WINAPI shapr_statics_addref(struct shapr_account_statics_proxy *self)
{
	return InterlockedIncrement(&self->refs);
}

static ULONG WINAPI shapr_statics_release(struct shapr_account_statics_proxy *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		IUnknown_Release((IUnknown *)self->target);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI shapr_statics_query(struct shapr_account_statics_proxy *self, REFIID iid, void **out)
{
	OutputDebugStringA("raven-shell: Shapr statics QI\n");
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &shapr_iid_inspectable) || IsEqualIID(iid, &shapr_account_statics_iid)) {
		*out = self;
		shapr_statics_addref(self);
		return S_OK;
	}
	return ((HRESULT (WINAPI *)(void *, REFIID, void **))(*(void ***)self->target)[0])(self->target, iid, out);
}

static HRESULT WINAPI shapr_statics_iids(struct shapr_account_statics_proxy *self, ULONG *count, IID **iids)
{
	OutputDebugStringA("raven-shell: Shapr statics GetIids\n");
	return ((HRESULT (WINAPI *)(void *, ULONG *, IID **))(*(void ***)self->target)[3])(self->target, count, iids);
}

static HRESULT WINAPI shapr_statics_name(struct shapr_account_statics_proxy *self, HSTRING *name)
{
	OutputDebugStringA("raven-shell: Shapr statics GetRuntimeClassName\n");
	return ((HRESULT (WINAPI *)(void *, HSTRING *))(*(void ***)self->target)[4])(self->target, name);
}

static HRESULT WINAPI shapr_statics_trust(struct shapr_account_statics_proxy *self, TrustLevel *level)
{
	OutputDebugStringA("raven-shell: Shapr statics GetTrustLevel\n");
	return ((HRESULT (WINAPI *)(void *, TrustLevel *))(*(void ***)self->target)[5])(self->target, level);
}

static HRESULT WINAPI shapr_statics_make(struct shapr_account_statics_proxy *self, HSTRING storage, IInspectable *save_teams,
	HSTRING api, HSTRING web, HSTRING language, HSTRING version, HSTRING device, HSTRING tracking, HSTRING session,
	HSTRING install_type, boolean is_beta, HSTRING callback_scheme, IInspectable *user_properties_changed,
	IInspectable *refresh_token_changed, IInspectable *mock_http, void **out)
{
	OutputDebugStringA("raven-shell: Shapr statics Make enter\n");
	shapr_make_fn make = (shapr_make_fn)(*(void ***)self->target)[6];
	HRESULT result = make(self->target, storage, save_teams, api, web, language, version, device, tracking, session,
		install_type, is_beta, callback_scheme, user_properties_changed, refresh_token_changed, mock_http, out);
	OutputDebugStringA(SUCCEEDED(result) ? "raven-shell: Shapr statics Make succeeded\n" : "raven-shell: Shapr statics Make failed\n");
	if (SUCCEEDED(result) && out && *out) {
		IUnknown_AddRef((IUnknown *)*out);
		PVOID previous = InterlockedExchangePointer(&shapr_account_manager, *out);
		if (previous) IUnknown_Release((IUnknown *)previous);
		trace_package_server("shapr: captured app-created account manager");
		OutputDebugStringA("raven-shell: captured Shapr app-created account manager\n");
	}
	return result;
}

static HRESULT WINAPI shapr_statics_keys(struct shapr_account_statics_proxy *self, HSTRING *keys)
{
	OutputDebugStringA("raven-shell: Shapr statics GetProperties\n");
	return ((HRESULT (WINAPI *)(void *, HSTRING *))(*(void ***)self->target)[7])(self->target, keys);
}

static HRESULT shapr_account_statics_wrap(void **out)
{
	struct shapr_account_statics_proxy *proxy;
	void *target;
	if (!out || !(target = *out)) return E_POINTER;
	proxy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*proxy));
	if (!proxy) {
		IUnknown_Release((IUnknown *)target);
		*out = NULL;
		return E_OUTOFMEMORY;
	}
	proxy->lpVtbl = shapr_account_statics_vtable;
	proxy->refs = 1;
	proxy->target = target; /* take the QueryInterface reference */
	*out = proxy;
	return S_OK;
}

/* Called by the XAML compatibility handler on a user click. LoginURL belongs
 * to the manager returned by the app's own Make call, so its auth challenge and
 * callback scheme remain consistent with the normal Shapr flow. */
__declspec(dllexport) HRESULT WINAPI RavenShaprLoginURL(boolean is_signup, HSTRING *url)
{
	void *manager = InterlockedCompareExchangePointer(&shapr_account_manager, NULL, NULL);
	if (!url) return E_POINTER;
	*url = NULL;
	if (!manager) {
		OutputDebugStringA("raven-shell: Shapr LoginURL requested before account manager creation\n");
		return CO_E_NOTINITIALIZED;
	}
	IUnknown_AddRef((IUnknown *)manager);
	shapr_login_url_fn get_url = (shapr_login_url_fn)(*(void ***)manager)[8];
	HRESULT result = get_url(manager, is_signup, url);
	IUnknown_Release((IUnknown *)manager);
	OutputDebugStringA(SUCCEEDED(result) ? "raven-shell: Shapr LoginURL succeeded\n" : "raven-shell: Shapr LoginURL failed\n");
	return result;
}

/* Package-server diagnostics are intentionally separate from the normal activation trace. */
static void trace_package_server(const char *text)
{
	static void (WINAPI *raven_trace)(const char *);
	static int state = -1;
	if (state < 0)
		state = GetEnvironmentVariableW(L"RAVEN_TRACE_PACKAGE_SERVER", NULL, 0) != 0 ? 1 : 0;
	if (!state)
		return;
	if (!raven_trace) {
		raven_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
		if (!raven_trace)
			state = 0;
	}
	if (raven_trace)
		raven_trace(text);
}

static void trace_package_wide(const char *prefix, const WCHAR *text, UINT32 length)
{
	char line[260];
	size_t at = 0;
	while (at < ARRAYSIZE(line) - 1 && prefix[at])
		line[at] = prefix[at], ++at;
	for (UINT32 index = 0; index < length && at < ARRAYSIZE(line) - 1; ++index)
		line[at++] = text[index] < 0x80 ? (char)text[index] : '?';
	line[at] = 0;
	trace_package_server(line);
}

static void trace_package_hresult(HRESULT result)
{
	char line[64];
	wsprintfA(line, "winrt: package server lookup HRESULT 0x%08lx", (unsigned long)result);
	trace_package_server(line);
}

/* A class nobody registered is named in Raven's trace, so the classes a program misses can be found. */
/* The activation diagnosis: what was asked and what came of it, under RAVEN_TRACE_DWRITE. */
static void trace_activation(HSTRING name, const WCHAR *outcome)
{
	static void (WINAPI *raven_trace)(const char *);
	static BOOL looked;
	char line[220] = "winrt: activation ";
	size_t at = 18;
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (!looked) {
		raven_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
		looked = TRUE;
	}
	if (!raven_trace)
		return;
	for (UINT32 index = 0; index < length && at < ARRAYSIZE(line) - 64; ++index)
		line[at++] = text[index] < 0x80 ? (char)text[index] : '?';
	for (const WCHAR *scan = outcome; *scan && at < ARRAYSIZE(line) - 2; ++scan)
		line[at++] = *scan < 0x80 ? (char)*scan : '?';
	line[at] = 0;
	raven_trace(line);
}

/* The interface id the activation asked for, under RAVEN_TRACE_DWRITE. */
static void trace_iid(REFIID iid)
{
	static void (WINAPI *raven_trace)(const char *);
	static BOOL looked;
	char guid[64];
	if (!looked) {
		raven_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
		looked = TRUE;
	}
	if (!raven_trace)
		return;
	wsprintfA(guid, "winrt: activation iid %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
		(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
		iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
	raven_trace(guid);
}

static void trace_unregistered(HSTRING name, REFIID iid)
{
	static void (WINAPI *raven_trace)(const char *);
	static BOOL looked;
	char line[200] = "winrt: no class ";
	size_t at = 16;
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (!looked) {
		raven_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
		looked = TRUE;
	}
	if (!raven_trace)
		return;
	for (UINT32 index = 0; index < length && at < ARRAYSIZE(line) - 1; ++index)
		line[at++] = text[index] < 0x80 ? (char)text[index] : '?';
	line[at] = 0;
	/* OutputDebugString is the launch trace path; the class name is enough to identify this failure. */
	OutputDebugStringA(line);
	raven_trace(line);
	{
		char guid[64];
		wsprintfA(guid, "winrt: requested %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
			iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace(guid);
	}
}

/* The library registered for a class, with environment variables expanded; FALSE when the class is not registered. */
static BOOL class_library(HSTRING name, WCHAR *library, DWORD capacity)
{
	static const WCHAR root[] = L"SOFTWARE\\Microsoft\\WindowsRuntime\\ActivatableClassId\\";
	WCHAR key[MAX_PATH], raw[MAX_PATH];
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (!length || length >= MAX_PATH - ARRAYSIZE(root))
		return FALSE;
	lstrcpyW(key, root);
	lstrcpynW(key + ARRAYSIZE(root) - 1, text, (int)length + 1);
	DWORD type = 0, size = sizeof raw;
	if (RegGetValueW(HKEY_LOCAL_MACHINE, key, L"DllPath", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, raw, &size))
		return FALSE;
	if (type == REG_EXPAND_SZ)
		return ExpandEnvironmentStringsW(raw, library, capacity) != 0;
	lstrcpynW(library, raw, (int)capacity);
	return TRUE;
}

HRESULT WINAPI RoGetActivationFactory(HSTRING name, REFIID iid, void **out)
{
	WCHAR library[MAX_PATH];
	IActivationFactory *factory;
	BOOL registered;
	if (!out)
		return E_INVALIDARG;
	*out = NULL;
	if (!name)
		return E_INVALIDARG;
	{
		UINT32 length = 0;
		const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
		if (length == ARRAYSIZE(file_save_picker_name) - 1 &&
			CompareStringOrdinal(text, (int)length, file_save_picker_name, (int)length, FALSE) == CSTR_EQUAL) {
			OutputDebugStringA("raven-shell: FileSavePicker activation factory matched\n");
			return IActivationFactory_QueryInterface(&file_save_picker_factory, iid, out);
		}
		if (length == ARRAYSIZE(folder_picker_class_name) - 1 &&
			CompareStringOrdinal(text, (int)length, folder_picker_class_name, (int)length, FALSE) == CSTR_EQUAL) {
			OutputDebugStringA("raven-shell: FolderPicker activation factory matched\n");
			return IActivationFactory_QueryInterface(&folder_picker_factory, iid, out);
		}
	}
	registered = class_library(name, library, MAX_PATH);
	trace_package_server(registered ? "winrt: package server class_library matched" : "winrt: package server class_library did not match");
	if (!registered) {
		HMODULE xaml = LoadLibraryW(L"raven-xaml.dll");
		factory_function xaml_get = xaml ? (factory_function)GetProcAddress(xaml, "DllGetActivationFactory") : NULL;
		IActivationFactory *xaml_factory = NULL;
		HRESULT result = xaml_get ? xaml_get(name, &xaml_factory) : CLASS_E_CLASSNOTAVAILABLE;
		trace_package_hresult(result);
		if (result != CLASS_E_CLASSNOTAVAILABLE) {
			if (FAILED(result))
				return result;
			if (!xaml_factory)
				return E_UNEXPECTED;
			result = IActivationFactory_QueryInterface(xaml_factory, iid, out);
			IActivationFactory_Release(xaml_factory);
			return result;
		}
		/* A class the XAML component does not serve may be the guest package's own: the manifest beside the executable declares
		 * its in-process servers, and the component that reads it names the server DLL for the class. */
		HSTRING package_path = NULL;
		package_server_function lookup = xaml ? (package_server_function)GetProcAddress(xaml, "raven_package_winrt_server") : NULL;
		trace_package_server(xaml ? "winrt: package server raven-xaml LoadLibraryW succeeded" : "winrt: package server raven-xaml LoadLibraryW failed");
		trace_package_server(lookup ? "winrt: package server GetProcAddress succeeded" : "winrt: package server GetProcAddress failed");
		HRESULT found = lookup ? lookup(name, &package_path) : S_FALSE;
		trace_package_hresult(found);
		if (package_path) {
			UINT32 path_length = 0;
			const WCHAR *path_text = WindowsGetStringRawBuffer(package_path, &path_length);
			trace_package_wide("winrt: package server returned package path ", path_text, path_length);
		} else {
			trace_package_server("winrt: package server returned package path (null)");
		}
		if (xaml)
			FreeLibrary(xaml);
		if (FAILED(found))
			return found;
		if (found != S_OK || !package_path) {
			trace_package_server(lookup ? "winrt: package server REGDB_E_CLASSNOTREG branch: lookup returned no package" : "winrt: package server REGDB_E_CLASSNOTREG branch: no package server");
			trace_unregistered(name, iid);
			return REGDB_E_CLASSNOTREG;
		}
		trace_activation(name, L"package");
		UINT32 length = 0;
		const WCHAR *path = WindowsGetStringRawBuffer(package_path, &length);
		if (length >= MAX_PATH) {
			WindowsDeleteString(package_path);
			return HRESULT_FROM_WIN32(ERROR_BUFFER_OVERFLOW);
		}
		lstrcpynW(library, path, (int)length + 1);
		WindowsDeleteString(package_path);
	}
	/* The library stays loaded for the objects it makes, as the runtime keeps it until the apartment ends. */
	HMODULE module = LoadLibraryExW(library, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
	if (!module)
		return CO_E_DLLNOTFOUND;
	factory_function get = (factory_function)GetProcAddress(module, "DllGetActivationFactory");
	if (!get)
		return CO_E_ERRORINDLL;
	HRESULT result = get(name, &factory);
	if (FAILED(result)) {
		trace_activation(name, L"dll factory");
		return result;
	}
	trace_iid(iid);
	result = IActivationFactory_QueryInterface(factory, iid, out);
	IActivationFactory_Release(factory);
	if (SUCCEEDED(result) && *out && IsEqualIID(iid, &shapr_account_statics_iid)) {
		UINT32 length = 0;
		const WCHAR *class_name = WindowsGetStringRawBuffer(name, &length);
		if (length == ARRAYSIZE(shapr_account_manager_name) - 1 &&
			CompareStringOrdinal(class_name, (int)length, shapr_account_manager_name, (int)length, FALSE) == CSTR_EQUAL) {
			OutputDebugStringA("raven-shell: Shapr account statics factory matched\n");
			result = shapr_account_statics_wrap(out);
			if (SUCCEEDED(result))
				trace_package_server("shapr: account statics fallback proxy installed");
		}
	}
	trace_activation(name, FAILED(result) ? L"query failed" : (*out ? L"served" : L"null factory"));
	return result;
}

HRESULT WINAPI RoActivateInstance(HSTRING name, IInspectable **out)
{
	IActivationFactory *factory;
	if (!out)
		return E_INVALIDARG;
	*out = NULL;
	HRESULT result = RoGetActivationFactory(name, &activation_factory, (void **)&factory);
	if (FAILED(result))
		return result;
	result = IActivationFactory_ActivateInstance(factory, out);
	IActivationFactory_Release(factory);
	return result;
}
