/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Workaround for Shapr3D 26.220's WelcomePage XBF/connector mismatch.
 * The buttons receive no generated Click handler, although the app's account
 * manager is created normally. These delegates ask that same manager for its
 * app-generated LoginURL and send it through Raven's host-browser launcher. */
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include "windows_ui_xaml_buttonbase.h"
#include "xaml_input.h"
#include <winstring.h>
#include <stddef.h>

#define ALLOC(n) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n))
#define FREE(p) HeapFree(GetProcessHeap(), 0, (p))

typedef HRESULT (WINAPI *shapr_login_url_fn)(boolean, HSTRING *);

struct shapr_login_handler {
	const void *lpVtbl;
	LONG refs;
	boolean is_signup;
};

static HRESULT WINAPI login_query(struct shapr_login_handler *self, REFIID iid, void **out);
static ULONG WINAPI login_addref(struct shapr_login_handler *self);
static ULONG WINAPI login_release(struct shapr_login_handler *self);
static HRESULT WINAPI login_invoke(struct shapr_login_handler *self, IInspectable *sender,
	__x_ABI_CWindows_CUI_CXaml_CRoutedEventArgs *args);

static const void *const login_vtable[] = {
	login_query, login_addref, login_release, login_invoke
};

static LONG auto_login_started;

static BOOL auto_login_enabled(void)
{
	WCHAR enabled[8] = {0};
	return GetEnvironmentVariableW(L"SHAPR_AUTO_LOGIN", enabled, ARRAYSIZE(enabled)) && enabled[0] == L'1';
}

static HRESULT login_url(boolean is_signup, HSTRING *url)
{
	HMODULE shell = GetModuleHandleW(L"raven-shell.dll");
	shapr_login_url_fn get_url;
	BOOL loaded_here = FALSE;
	if (!shell) {
		shell = LoadLibraryW(L"raven-shell.dll");
		loaded_here = shell != NULL;
	}
	get_url = shell ? (shapr_login_url_fn)GetProcAddress(shell, "RavenShaprLoginURL") : NULL;
	if (!get_url) {
		char note[160];
		wsprintfA(note, "raven-xaml: Shapr login shell lookup module=%p loaded_here=%u export=%p\n",
			shell, (unsigned)loaded_here, get_url);
		raven_trace_note(note);
	}
	return get_url ? get_url(is_signup, url) : CO_E_DLLNOTFOUND;
}

static HRESULT WINAPI login_query(struct shapr_login_handler *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown)) {
		*out = self;
		login_addref(self);
		return S_OK;
	}
	return E_NOINTERFACE;
}

static ULONG WINAPI login_addref(struct shapr_login_handler *self)
{
	return InterlockedIncrement(&self->refs);
}

static ULONG WINAPI login_release(struct shapr_login_handler *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) FREE(self);
	return (ULONG)refs;
}

static HRESULT WINAPI login_invoke(struct shapr_login_handler *self, IInspectable *sender,
	__x_ABI_CWindows_CUI_CXaml_CRoutedEventArgs *args)
{
	HSTRING url = NULL;
	HRESULT result;
	char note[128];
	(void)sender;
	(void)args;
	result = login_url(self->is_signup, &url);
	if (SUCCEEDED(result) && url)
		result = raven_xaml_launch_uri_text(url);
	if (url) WindowsDeleteString(url);
	wsprintfA(note, "raven-xaml: Shapr WelcomePage login fallback hr=0x%08lx\n", (unsigned long)result);
	raven_trace_note(note);
	return result;
}

static BOOL is_shapr_connector(IInspectable *connector)
{
	WCHAR path[MAX_PATH];
	HMODULE module = NULL;
	const void *method;
	const WCHAR *base;
	if (!connector) return FALSE;
	method = (*(const void *const *const *)connector)[6];
	if (!method || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
		GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)method, &module) ||
		!GetModuleFileNameW(module, path, ARRAYSIZE(path)))
		return FALSE;
	base = path;
	for (const WCHAR *at = path; *at; ++at)
		if (*at == L'\\' || *at == L'/') base = at + 1;
	return CompareStringOrdinal(base, -1, L"Shapr3D.dll", -1, TRUE) == CSTR_EQUAL;
}

HRESULT raven_xaml_shapr_login_fallback(IInspectable *connector, IInspectable *button, INT32 connection_id)
{
	static const INT32 signup_connection_id = 13;
	static const INT32 login_connection_id = 8;
	__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *base = NULL;
	struct shapr_login_handler *handler;
	EventRegistrationToken token = {0};
	HRESULT result;
	if (connection_id != signup_connection_id && connection_id != login_connection_id)
		return S_FALSE;
	BOOL shapr_connector = is_shapr_connector(connector);
	if (!shapr_connector || !button) return S_FALSE;
	result = IInspectable_QueryInterface(button, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase,
		(void **)&base);
	if (FAILED(result) || !base) return result;
	handler = ALLOC(sizeof(*handler));
	if (!handler) {
		base->lpVtbl->Release(base);
		return E_OUTOFMEMORY;
	}
	handler->lpVtbl = login_vtable;
	handler->refs = 1;
	handler->is_signup = connection_id == signup_connection_id;
	result = (HRESULT)base->lpVtbl->add_Click(base, (uint64_t)(uintptr_t)handler, (uint64_t)(uintptr_t)&token);
	login_release(handler);
	base->lpVtbl->Release(base);
	if (SUCCEEDED(result))
		raven_trace_note(connection_id == signup_connection_id ?
			"raven-xaml: Shapr WelcomePage sign-up fallback bound\n" :
			"raven-xaml: Shapr WelcomePage login fallback bound\n");
	if (SUCCEEDED(result) && connection_id == signup_connection_id && auto_login_enabled() &&
		InterlockedCompareExchange(&auto_login_started, 1, 0) == 0) {
		const HRESULT launched = login_invoke(handler, button, NULL);
		if (FAILED(launched)) InterlockedExchange(&auto_login_started, 0);
	}
	return result;
}
