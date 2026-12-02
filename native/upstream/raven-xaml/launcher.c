/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Windows.System.Launcher: open a URI with the user's registered host browser. */
#define INITGUID
#define CONST_VTABLE
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include <windows.foundation.h>
#include <shellapi.h>
#include <winstring.h>
#include <stddef.h>

#define ALLOC(n) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n))
#define FREE(p) HeapFree(GetProcessHeap(), 0, (p))

typedef struct __FIAsyncOperation_1_boolean launcher_operation_i;
typedef struct __FIAsyncOperationCompletedHandler_1_boolean launcher_completed_i;

typedef struct launcher_statics launcher_statics_i;
typedef struct launcher_statics_vtbl {
	HRESULT (WINAPI *QueryInterface)(launcher_statics_i *, REFIID, void **);
	ULONG (WINAPI *AddRef)(launcher_statics_i *);
	ULONG (WINAPI *Release)(launcher_statics_i *);
	HRESULT (WINAPI *GetIids)(launcher_statics_i *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(launcher_statics_i *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(launcher_statics_i *, TrustLevel *);
	HRESULT (WINAPI *LaunchFileAsync)(launcher_statics_i *, IInspectable *, launcher_operation_i **);
	HRESULT (WINAPI *LaunchFileWithOptionsAsync)(launcher_statics_i *, IInspectable *, IInspectable *, launcher_operation_i **);
	HRESULT (WINAPI *LaunchUriAsync)(launcher_statics_i *, __x_ABI_CWindows_CFoundation_CIUriRuntimeClass *, launcher_operation_i **);
	HRESULT (WINAPI *LaunchUriWithOptionsAsync)(launcher_statics_i *, __x_ABI_CWindows_CFoundation_CIUriRuntimeClass *, IInspectable *, launcher_operation_i **);
} launcher_statics_vtbl;
struct launcher_statics { const launcher_statics_vtbl *lpVtbl; };

typedef struct launcher_operation_vtbl {
	HRESULT (WINAPI *QueryInterface)(launcher_operation_i *, REFIID, void **);
	ULONG (WINAPI *AddRef)(launcher_operation_i *);
	ULONG (WINAPI *Release)(launcher_operation_i *);
	HRESULT (WINAPI *GetIids)(launcher_operation_i *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(launcher_operation_i *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(launcher_operation_i *, TrustLevel *);
	HRESULT (WINAPI *put_Completed)(launcher_operation_i *, launcher_completed_i *);
	HRESULT (WINAPI *get_Completed)(launcher_operation_i *, launcher_completed_i **);
	HRESULT (WINAPI *GetResults)(launcher_operation_i *, boolean *);
} launcher_operation_vtbl;
struct launcher_operation { launcher_operation_i iface; IAsyncInfo info; LONG refs; CRITICAL_SECTION lock; launcher_completed_i *completed; boolean result; BOOL closed; UINT32 id; };

typedef struct launcher_factory_vtbl {
	HRESULT (WINAPI *QueryInterface)(IActivationFactory *, REFIID, void **);
	ULONG (WINAPI *AddRef)(IActivationFactory *);
	ULONG (WINAPI *Release)(IActivationFactory *);
	HRESULT (WINAPI *GetIids)(IActivationFactory *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(IActivationFactory *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(IActivationFactory *, TrustLevel *);
	HRESULT (WINAPI *ActivateInstance)(IActivationFactory *, IInspectable **);
} launcher_factory_vtbl;
struct launcher_factory { IActivationFactory activation; launcher_statics_i statics; LONG refs; };

static const WCHAR launcher_name[] = L"Windows.System.Launcher";
static const WCHAR operation_class_name[] = L"Windows.Foundation.IAsyncOperation`1<Boolean>";
#ifndef E_ILLEGAL_METHOD_CALL
#define E_ILLEGAL_METHOD_CALL ((HRESULT)0x8000000e)
#endif
#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018)
#endif
static const IID IID_ILauncherStatics = {0x277151c3,0x9e3e,0x42f6,{0x91,0xa4,0x5d,0xfd,0xeb,0x23,0x24,0x51}};
static LONG next_operation_id;
static HRESULT WINAPI operation_query(launcher_operation_i *, REFIID, void **);
static const launcher_operation_vtbl operation_table;
static const IAsyncInfoVtbl operation_info_table;

static HRESULT WINAPI operation_query(launcher_operation_i *iface, REFIID iid, void **out)
{
	struct launcher_operation *self = (void *)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) ||
		IsEqualIID(iid, &IID___FIAsyncOperation_1_boolean)) *out = iface;
	else if (IsEqualIID(iid, &IID_IAsyncInfo)) *out = &self->info;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG WINAPI operation_addref(launcher_operation_i *iface) { return InterlockedIncrement(&((struct launcher_operation *)iface)->refs); }
static ULONG WINAPI operation_release(launcher_operation_i *iface)
{
	struct launcher_operation *self = (void *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { if (self->completed) self->completed->lpVtbl->Release(self->completed); DeleteCriticalSection(&self->lock); FREE(self); }
	return refs;
}
static HRESULT WINAPI operation_iids(launcher_operation_i *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI operation_name(launcher_operation_i *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(operation_class_name, ARRAYSIZE(operation_class_name)-1, name); }
static HRESULT WINAPI operation_trust(launcher_operation_i *iface, TrustLevel *level)
{ (void)iface; if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI operation_completed_put(launcher_operation_i *iface, launcher_completed_i *handler)
{
	struct launcher_operation *self = (void *)iface;
	if (!handler) return E_POINTER;
	EnterCriticalSection(&self->lock);
	if (self->closed) { LeaveCriticalSection(&self->lock); return E_ILLEGAL_METHOD_CALL; }
	if (self->completed) { LeaveCriticalSection(&self->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
	self->completed = handler;
	handler->lpVtbl->AddRef(handler);
	LeaveCriticalSection(&self->lock);
	return handler->lpVtbl->Invoke(handler, iface, Completed);
}
static HRESULT WINAPI operation_completed_get(launcher_operation_i *iface, launcher_completed_i **handler)
{
	struct launcher_operation *self = (void *)iface;
	if (!handler) return E_POINTER;
	*handler = NULL;
	EnterCriticalSection(&self->lock);
	if (self->closed) { LeaveCriticalSection(&self->lock); return E_ILLEGAL_METHOD_CALL; }
	if ((*handler = self->completed)) (*handler)->lpVtbl->AddRef(*handler);
	LeaveCriticalSection(&self->lock);
	return S_OK;
}
static HRESULT WINAPI operation_results(launcher_operation_i *iface, boolean *result)
{
	struct launcher_operation *self = (void *)iface;
	if (!result) return E_POINTER;
	EnterCriticalSection(&self->lock);
	if (self->closed) { LeaveCriticalSection(&self->lock); return E_ILLEGAL_METHOD_CALL; }
	*result = self->result;
	LeaveCriticalSection(&self->lock);
	return S_OK;
}
static struct launcher_operation *operation_owner(IAsyncInfo *iface)
{ return (struct launcher_operation *)((char *)iface - offsetof(struct launcher_operation, info)); }
static HRESULT WINAPI info_query(IAsyncInfo *iface, REFIID iid, void **out) { return operation_query(&operation_owner(iface)->iface, iid, out); }
static ULONG WINAPI info_addref(IAsyncInfo *iface) { return operation_addref(&operation_owner(iface)->iface); }
static ULONG WINAPI info_release(IAsyncInfo *iface) { return operation_release(&operation_owner(iface)->iface); }
static HRESULT WINAPI info_iids(IAsyncInfo *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count=0; *iids=NULL; return S_OK; }
static HRESULT WINAPI info_name(IAsyncInfo *iface, HSTRING *name) { return operation_name(&operation_owner(iface)->iface, name); }
static HRESULT WINAPI info_trust(IAsyncInfo *iface, TrustLevel *level) { return operation_trust(&operation_owner(iface)->iface, level); }
static HRESULT WINAPI info_id(IAsyncInfo *iface, UINT32 *id) { if (!id) return E_POINTER; *id=operation_owner(iface)->id; return S_OK; }
static HRESULT WINAPI info_status(IAsyncInfo *iface, AsyncStatus *status) { (void)iface; if (!status) return E_POINTER; *status=Completed; return S_OK; }
static HRESULT WINAPI info_error(IAsyncInfo *iface, HRESULT *error) { (void)iface; if (!error) return E_POINTER; *error=S_OK; return S_OK; }
static HRESULT WINAPI info_cancel(IAsyncInfo *iface) { (void)iface; return S_OK; }
static HRESULT WINAPI info_close(IAsyncInfo *iface) { struct launcher_operation *self=operation_owner(iface); EnterCriticalSection(&self->lock); self->closed=TRUE; LeaveCriticalSection(&self->lock); return S_OK; }
static const launcher_operation_vtbl operation_table = {operation_query,operation_addref,operation_release,operation_iids,operation_name,operation_trust,operation_completed_put,operation_completed_get,operation_results};
static const IAsyncInfoVtbl operation_info_table = {info_query,info_addref,info_release,info_iids,info_name,info_trust,info_id,info_status,info_error,info_cancel,info_close};

static HRESULT launcher_result(BOOL success, launcher_operation_i **out)
{
	struct launcher_operation *operation;
	if (!out) return E_POINTER;
	*out = NULL;
	operation = ALLOC(sizeof(*operation));
	if (!operation) return E_OUTOFMEMORY;
	operation->iface.lpVtbl = (const __FIAsyncOperation_1_booleanVtbl *)&operation_table;
	operation->info.lpVtbl = &operation_info_table;
	operation->refs = 1;
	operation->result = success ? TRUE : FALSE;
	operation->id = (UINT32)InterlockedIncrement(&next_operation_id);
	InitializeCriticalSection(&operation->lock);
	*out = &operation->iface;
	return S_OK;
}
static HRESULT WINAPI launch_uri(launcher_statics_i *iface, __x_ABI_CWindows_CFoundation_CIUriRuntimeClass *uri, launcher_operation_i **out)
{
	HSTRING text = NULL;
	HRESULT result;
	BOOL success = FALSE;
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!uri) return E_POINTER;
	result = uri->lpVtbl->get_AbsoluteUri(uri, &text);
	if (SUCCEEDED(result)) {
		/* Launch the original URI through the existing ShellExecuteW host path, which hands URLs to xdg-open. */
		const INT_PTR opened = (INT_PTR)ShellExecuteW(NULL, L"open", WindowsGetStringRawBuffer(text, NULL), NULL, NULL, SW_SHOWNORMAL);
		success = opened > 32;
		WindowsDeleteString(text);
	}
	return FAILED(result) ? result : launcher_result(success, out);
}
static HRESULT WINAPI launch_uri_options(launcher_statics_i *iface, __x_ABI_CWindows_CFoundation_CIUriRuntimeClass *uri, IInspectable *options, launcher_operation_i **out)
{ (void)options; return launch_uri(iface, uri, out); }
static HRESULT WINAPI launch_file(launcher_statics_i *iface, IInspectable *file, launcher_operation_i **out)
{ (void)iface; (void)file; return launcher_result(FALSE, out); }
static HRESULT WINAPI launch_file_options(launcher_statics_i *iface, IInspectable *file, IInspectable *options, launcher_operation_i **out)
{ (void)options; return launch_file(iface, file, out); }

static struct launcher_factory factory;
static HRESULT factory_query(REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid,&IID_IUnknown) || IsEqualIID(iid,&IID_IInspectable) || IsEqualIID(iid,&IID_IActivationFactory)) *out=&factory.activation;
	else if (IsEqualIID(iid,&IID_ILauncherStatics)) *out=&factory.statics;
	else return E_NOINTERFACE;
	InterlockedIncrement(&factory.refs);
	return S_OK;
}
static HRESULT WINAPI factory_activation_query(IActivationFactory *iface, REFIID iid, void **out) { (void)iface; return factory_query(iid,out); }
static ULONG WINAPI factory_activation_addref(IActivationFactory *iface) { (void)iface; return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI factory_activation_release(IActivationFactory *iface) { (void)iface; return InterlockedDecrement(&factory.refs); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { (void)iface; if (!count || !iids) return E_POINTER; *count=0; *iids=NULL; return S_OK; }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name) { (void)iface; if (!name) return E_POINTER; return WindowsCreateString(launcher_name, ARRAYSIZE(launcher_name)-1, name); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level) { (void)iface; if (!level) return E_POINTER; *level=BaseTrust; return S_OK; }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out) { (void)iface; if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
static HRESULT WINAPI statics_query(launcher_statics_i *iface, REFIID iid, void **out) { (void)iface; return factory_query(iid,out); }
static ULONG WINAPI statics_addref(launcher_statics_i *iface) { (void)iface; return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI statics_release(launcher_statics_i *iface) { (void)iface; return InterlockedDecrement(&factory.refs); }
static HRESULT WINAPI statics_iids(launcher_statics_i *iface, ULONG *count, IID **iids) { return factory_iids(NULL,count,iids); }
static HRESULT WINAPI statics_name(launcher_statics_i *iface, HSTRING *name) { return factory_name(NULL,name); }
static HRESULT WINAPI statics_trust(launcher_statics_i *iface, TrustLevel *level) { return factory_trust(NULL,level); }
static const launcher_factory_vtbl factory_table={factory_activation_query,factory_activation_addref,factory_activation_release,factory_iids,factory_name,factory_trust,factory_activate};
static const launcher_statics_vtbl statics_table={statics_query,statics_addref,statics_release,statics_iids,statics_name,statics_trust,launch_file,launch_file_options,launch_uri,launch_uri_options};
static struct launcher_factory factory={{(const IActivationFactoryVtbl *)&factory_table},{(const launcher_statics_vtbl *)&statics_table},1};

HRESULT raven_launcher_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length=0;
	const WCHAR *text=WindowsGetStringRawBuffer(name,&length);
	if (!out) return E_POINTER;
	*out=NULL;
	if (length != ARRAYSIZE(launcher_name)-1 || CompareStringOrdinal(text,(int)length,launcher_name,-1,FALSE) != CSTR_EQUAL)
		return CLASS_E_CLASSNOTAVAILABLE;
	*out=&factory.activation;
	InterlockedIncrement(&factory.refs);
	return S_OK;
}

HRESULT raven_xaml_launch_uri_text(HSTRING text)
{
	static const WCHAR uri_class[] = L"Windows.Foundation.Uri";
	HSTRING name = NULL;
	IActivationFactory *uri_activation = NULL;
	__x_ABI_CWindows_CFoundation_CIUriRuntimeClassFactory *uri_factory = NULL;
	__x_ABI_CWindows_CFoundation_CIUriRuntimeClass *uri = NULL;
	launcher_operation_i *operation = NULL;
	boolean opened = FALSE;
	HRESULT result;
	if (!text) return E_POINTER;
	result = WindowsCreateString(uri_class, ARRAYSIZE(uri_class) - 1, &name);
	if (SUCCEEDED(result)) result = raven_uri_factory(name, &uri_activation);
	if (name) WindowsDeleteString(name);
	if (SUCCEEDED(result)) result = IActivationFactory_QueryInterface(uri_activation,
		&IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClassFactory, (void **)&uri_factory);
	if (uri_activation) IActivationFactory_Release(uri_activation);
	if (SUCCEEDED(result)) result = uri_factory->lpVtbl->CreateUri(uri_factory, text, &uri);
	if (uri_factory) uri_factory->lpVtbl->Release(uri_factory);
	if (SUCCEEDED(result)) result = launch_uri(&factory.statics, uri, &operation);
	if (uri) uri->lpVtbl->Release(uri);
	if (SUCCEEDED(result) && operation) result = operation->lpVtbl->GetResults(operation, &opened);
	if (operation) operation->lpVtbl->Release(operation);
	if (SUCCEEDED(result) && !opened) return E_FAIL;
	return result;
}
