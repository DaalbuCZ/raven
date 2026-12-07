/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Windows.Foundation.Uri: absolute hierarchical URI construction.
 * shortcut: canonicalization, relative resolution and complex authorities remain unsupported; extend with a complete URI parser. */
#define INITGUID
#define CONST_VTABLE
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include <windows.foundation.h>
#include <winstring.h>
#include <stddef.h>
#include <stdint.h>

#define ALLOC(n) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n))
#define FREE(p) HeapFree(GetProcessHeap(), 0, (p))
typedef __x_ABI_CWindows_CFoundation_CIUriRuntimeClass uri_i;
typedef __x_ABI_CWindows_CFoundation_CIUriRuntimeClassFactory uri_factory_i;
typedef __x_ABI_CWindows_CFoundation_CIUriEscapeStatics uri_escape_i;
typedef __x_ABI_CWindows_CFoundation_CIStringable stringable_i;
typedef __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClass decoder_i;
typedef __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassFactory decoder_factory_i;
typedef __FIVectorView_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry decoder_view_i;
typedef __FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry decoder_iterator_i;
typedef __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderEntry decoder_entry_i;
static const WCHAR class_name[] = L"Windows.Foundation.Uri";
static const WCHAR decoder_class_name[] = L"Windows.Foundation.WwwFormUrlDecoder";
static const WCHAR decoder_entry_class_name[] = L"Windows.Foundation.WwwFormUrlDecoderEntry";
static HRESULT create_decoder(HSTRING input, decoder_i **out);
static int uri_hex_value(WCHAR value);
static void uri_trace(const WCHAR *text, UINT32 length, const char *where)
{
	WCHAR enabled[2];
	WCHAR *safe;
	UINT32 end = 0, authority = 0, userinfo = UINT32_MAX;
	if (!GetEnvironmentVariableW(L"RAVEN_URI_TRACE", enabled, ARRAYSIZE(enabled)) || !text)
		return;
	while (end < length && text[end] != L'?' && text[end] != L'#') ++end;
	while (authority < end && text[authority] != L':') ++authority;
	if (authority + 2 < end && text[authority + 1] == L'/' && text[authority + 2] == L'/') {
		UINT32 authority_start = authority + 3;
		authority = authority_start;
		while (authority < end && text[authority] != L'/') {
			if (text[authority] == L'@' && userinfo == UINT32_MAX) userinfo = authority;
			++authority;
		}
	}
	if ((SIZE_T)end > ((SIZE_T)-1 / sizeof(WCHAR)) - 16)
		return;
	safe = HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)end + 16) * sizeof(WCHAR));
	if (!safe)
		return;
	if (userinfo != UINT32_MAX) {
		static const WCHAR redacted[] = L"[redacted]@";
		UINT32 scheme_end = 0, out = 0;
		while (scheme_end < end && text[scheme_end] != L':') ++scheme_end;
		scheme_end += 3;
		while (out < scheme_end) { safe[out] = text[out]; ++out; }
		for (UINT32 i = 0; i < ARRAYSIZE(redacted) - 1; ++i) safe[out++] = redacted[i];
		for (UINT32 i = userinfo + 1; i < end; ++i) safe[out++] = text[i];
		safe[out] = 0;
	} else {
		for (UINT32 i = 0; i < end; ++i) safe[i] = text[i];
		safe[end] = 0;
	}
	WCHAR line[1024];
	UINT32 out = 0;
	static const WCHAR prefix[] = L"raven-xaml uri ";
	for (UINT32 i = 0; i < ARRAYSIZE(prefix) - 1 && out < ARRAYSIZE(line) - 1; ++i) line[out++] = prefix[i];
	for (const char *p = where; *p && out < ARRAYSIZE(line) - 1; ++p) line[out++] = (WCHAR)*p;
	for (UINT32 i = 0; i < 2 && out < ARRAYSIZE(line) - 1; ++i) line[out++] = i ? L' ' : L':';
	for (UINT32 i = 0; safe[i] && out < ARRAYSIZE(line) - 2; ++i) line[out++] = safe[i];
	line[out++] = L'\n'; line[out] = 0;
	OutputDebugStringW(line);
	HeapFree(GetProcessHeap(), 0, safe);
}
struct uri {
	uri_i iface;
	stringable_i stringable;
	LONG refs;
	HSTRING raw;
	UINT32 scheme_end, path_start, path_end, query_end, length;
	struct raven_weak_source weak;
};
static const __x_ABI_CWindows_CFoundation_CIUriRuntimeClassVtbl uri_table;
static const __x_ABI_CWindows_CFoundation_CIStringableVtbl stringable_table;
static HRESULT WINAPI uri_query(uri_i *iface, REFIID iid, void **out)
{
	struct uri *self = (void *)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) ||
		IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClass) || IsEqualIID(iid, &IID_IAgileObject)) *out = iface;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIStringable)) *out = &self->stringable;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource)) *out = &self->weak;
	else return E_NOINTERFACE;
	if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClass))
		raven_trace_note("raven-xaml: Uri.QueryInterface(IUriRuntimeClass) succeeded\n");
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG WINAPI uri_addref(uri_i *iface) { return InterlockedIncrement(&((struct uri *)iface)->refs); }
static ULONG WINAPI uri_release(uri_i *iface)
{
	struct uri *self = (void *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { raven_weak_source_disconnect(&self->weak); WindowsDeleteString(self->raw); FREE(self); InterlockedDecrement(&raven_xaml_objects); }
	return refs;
}
static HRESULT WINAPI uri_iids(uri_i *iface, ULONG *count, IID **iids)
{
	if (!count || !iids) return E_POINTER;
	*count = 0; *iids = NULL;
	IID *list = ALLOC(2 * sizeof *list);
	if (!list) return E_OUTOFMEMORY;
	list[0] = IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClass;
	list[1] = IID___x_ABI_CWindows_CFoundation_CIStringable;
	*count = 2; *iids = list; return S_OK;
}
static HRESULT WINAPI uri_name(uri_i *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsCreateString(class_name, ARRAYSIZE(class_name)-1, out); }
static HRESULT WINAPI uri_trust(uri_i *iface, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static void uri_trace_callback_caller(struct uri *self, const char *property, const void *caller)
{
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(self->raw, &length);
	if (length >= 8 && CompareStringOrdinal(text, 8, L"shapr3d:", 8, FALSE) == CSTR_EQUAL) {
		char note[128];
		const uintptr_t address = (uintptr_t)caller;
		wsprintfA(note, "raven-xaml: Shapr callback Uri.%s caller=%08lx%08lx\n", property,
			(unsigned long)(address >> 32), (unsigned long)(address & 0xffffffff));
		raven_trace_note(note);
		uintptr_t *frame = (uintptr_t *)__builtin_frame_address(0);
		for (UINT32 depth = 0; frame && depth < 8; ++depth) {
			const uintptr_t ret = frame[1];
			wsprintfA(note, "raven-xaml: Shapr callback frame %u=%08lx%08lx\n", depth,
				(unsigned long)(ret >> 32), (unsigned long)(ret & 0xffffffff));
			raven_trace_note(note);
			uintptr_t *previous = (uintptr_t *)frame[0];
			if (!previous || previous <= frame || (uintptr_t)previous - (uintptr_t)frame > 0x100000)
				break;
			frame = previous;
		}
	}
}
static HRESULT uri_slice(struct uri *self, UINT32 begin, UINT32 end, HSTRING *out)
{
	if (!out) return E_POINTER;
	const WCHAR *text = WindowsGetStringRawBuffer(self->raw, NULL);
	return WindowsCreateString(text + begin, end - begin, out);
}
static HRESULT WINAPI uri_raw(uri_i *iface, HSTRING *out)
{
	struct uri *self = (void *)iface;
	if (!out) return E_POINTER;
	raven_trace_note("raven-xaml: Uri.RawUri getter called\n");
	uri_trace_callback_caller(self, "RawUri", __builtin_return_address(0));
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(self->raw, &length);
	if (length >= 8 && CompareStringOrdinal(text, 8, L"shapr3d:", 8, FALSE) == CSTR_EQUAL)
		uri_trace(text, length, "uri_raw");
	return WindowsDuplicateString(self->raw, out);
}
static HRESULT WINAPI uri_absolute(uri_i *iface, HSTRING *out)
{
	struct uri *self = (void *)iface;
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(self->raw, &length);
	raven_trace_note("raven-xaml: Uri.AbsoluteUri getter called\n");
	uri_trace_callback_caller(self, "AbsoluteUri", __builtin_return_address(0));
	uri_trace(text, length, "uri_absolute");
	return uri_raw(iface, out);
}
static HRESULT WINAPI uri_scheme(uri_i *iface, HSTRING *out)
{
	struct uri *s = (void *)iface;
	raven_trace_note("raven-xaml: Uri.SchemeName getter called\n");
	uri_trace_callback_caller(s, "SchemeName", __builtin_return_address(0));
	return uri_slice(s, 0, s->scheme_end, out);
}
static HRESULT WINAPI uri_path(uri_i *iface, HSTRING *out)
{
	struct uri *s = (void *)iface;
	raven_trace_note("raven-xaml: Uri.Path getter called\n");
	uri_trace_callback_caller(s, "Path", __builtin_return_address(0));
	return uri_slice(s, s->path_start, s->path_end, out);
}
static HRESULT WINAPI uri_query_string(uri_i *iface, HSTRING *out)
{
	struct uri *s = (void *)iface;
	raven_trace_note("raven-xaml: Uri.Query getter called\n");
	uri_trace_callback_caller(s, "Query", __builtin_return_address(0));
	return uri_slice(s, s->path_end, s->query_end, out);
}
static HRESULT WINAPI uri_fragment(uri_i *iface, HSTRING *out)
{ struct uri *s = (void *)iface; return uri_slice(s, s->query_end, s->length, out); }
static HRESULT WINAPI uri_notimpl_string(uri_i *iface, HSTRING *out)
{ if (!out) return E_POINTER;
	*out = NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI uri_notimpl_decoder(uri_i *iface, __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClass **out)
{
	struct uri *self = (void *)iface;
	HSTRING query = NULL;
	HRESULT hr;
	if (!out) return E_POINTER;
	*out = NULL;
	raven_trace_note("raven-xaml: Uri.QueryParsed getter called\n");
	uri_trace_callback_caller(self, "QueryParsed", __builtin_return_address(0));
	/* URI.Query includes the leading question mark, while the decoder constructor accepts the query text. */
	hr = uri_slice(self, self->path_end + (self->path_end < self->query_end), self->query_end, &query);
	if (FAILED(hr)) return hr;
	hr = create_decoder(query, out);
	WindowsDeleteString(query);
	return hr;
}
static HRESULT WINAPI uri_notimpl_port(uri_i *iface, INT32 *out)
{ if (!out) return E_POINTER; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI uri_notimpl_bool(uri_i *iface, boolean *out)
{ if (!out) return E_POINTER; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI uri_notimpl_equal(uri_i *iface, uri_i *other, boolean *out)
{ if (!out || !other) return E_POINTER; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI uri_notimpl_combine(uri_i *iface, HSTRING relative, uri_i **out)
{ if (!out) return E_POINTER;
	*out = NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static const __x_ABI_CWindows_CFoundation_CIUriRuntimeClassVtbl uri_table = {
	uri_query, uri_addref, uri_release, uri_iids, uri_name, uri_trust,
	uri_absolute, uri_absolute, uri_notimpl_string, uri_notimpl_string, uri_fragment,
	uri_notimpl_string, uri_notimpl_string, uri_path, uri_query_string, uri_notimpl_decoder,
	uri_raw, uri_scheme, uri_notimpl_string, uri_notimpl_port, uri_notimpl_bool, uri_notimpl_equal, uri_notimpl_combine
};

/* WwwFormUrlDecoder is the query collection returned by Uri.QueryParsed and used by
 * protocol activation. Keep entries in source order and preserve duplicate names. */
struct decoder_entry {
	decoder_entry_i iface;
	LONG refs;
	HSTRING name, value;
	struct raven_weak_source weak;
};
struct decoder_iterator {
	decoder_iterator_i iface;
	LONG refs;
	struct decoder *owner;
	UINT32 index;
	struct raven_weak_source weak;
};
struct decoder {
	decoder_i iface;
	decoder_view_i view;
	__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry iterable;
	LONG refs;
	UINT32 count;
	struct decoder_entry **items;
	struct raven_weak_source weak;
};
struct decoder_factory {
	IActivationFactory activation;
	decoder_factory_i factory;
	LONG refs;
};
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassVtbl decoder_table;
static const __FIVectorView_1_Windows__CFoundation__CIWwwFormUrlDecoderEntryVtbl decoder_view_table;
static const __FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntryVtbl decoder_iterator_table;
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderEntryVtbl decoder_entry_table;
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassFactoryVtbl decoder_factory_table;
static const IActivationFactoryVtbl decoder_activation_table;
static struct decoder_factory decoder_factory = {{&decoder_activation_table}, {&decoder_factory_table}, 1};

#define DECODER_OWNER(p) CONTAINING_RECORD((p), struct decoder, iface)
#define DECODER_VIEW_OWNER(p) CONTAINING_RECORD((p), struct decoder, view)
#define DECODER_ITER_OWNER(p) CONTAINING_RECORD((p), struct decoder, iterable)
#define DECODER_ENTRY_OWNER(p) CONTAINING_RECORD((p), struct decoder_entry, iface)
#define DECODER_ITERATOR_OWNER(p) CONTAINING_RECORD((p), struct decoder_iterator, iface)
static HRESULT WINAPI decoder_query(decoder_i *p, REFIID iid, void **out);
static ULONG WINAPI decoder_addref(decoder_i *p) { return InterlockedIncrement(&DECODER_OWNER(p)->refs); }
static ULONG WINAPI decoder_release(decoder_i *p)
{
	struct decoder *self = DECODER_OWNER(p);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		raven_weak_source_disconnect(&self->weak);
		for (UINT32 i = 0; i < self->count; ++i) decoder_entry_table.Release(&self->items[i]->iface);
		if (self->items) FREE(self->items);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return refs;
}
static HRESULT WINAPI decoder_iids(decoder_i *p, ULONG *count, IID **iids)
{
	if (!count || !iids) return E_POINTER;
	*iids = ALLOC(3 * sizeof(IID)); if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = IID___x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClass;
	(*iids)[1] = IID___FIVectorView_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry;
	(*iids)[2] = IID___FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry;
	*count = 3; return S_OK;
}
static HRESULT WINAPI decoder_name(decoder_i *p, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsCreateString(decoder_class_name, ARRAYSIZE(decoder_class_name)-1, out); }
static HRESULT WINAPI decoder_trust(decoder_i *p, TrustLevel *out)
{ if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI decoder_first_value(decoder_i *p, HSTRING name, HSTRING *out)
{
	struct decoder *self = DECODER_OWNER(p);
	UINT32 name_len = 0; const WCHAR *name_text = WindowsGetStringRawBuffer(name, &name_len);
	if (!out) return E_POINTER; *out = NULL;
	if (GetEnvironmentVariableW(L"RAVEN_URI_TRACE", NULL, 0))
		raven_trace_note("raven-xaml: WwwFormUrlDecoder.GetFirstValueByName called\n");
	for (UINT32 i = 0; i < self->count; ++i) {
		UINT32 item_len = 0; const WCHAR *item = WindowsGetStringRawBuffer(self->items[i]->name, &item_len);
		if (item_len == name_len && CompareStringOrdinal(item, item_len, name_text, name_len, TRUE) == CSTR_EQUAL)
			return WindowsDuplicateString(self->items[i]->value, out);
	}
	return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
static HRESULT WINAPI decoder_query(decoder_i *p, REFIID iid, void **out)
{
	struct decoder *self = DECODER_OWNER(p);
	if (!out) return E_POINTER; *out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) ||
		IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClass)) *out = &self->iface;
	else if (IsEqualIID(iid, &IID___FIVectorView_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry)) *out = &self->view;
	else if (IsEqualIID(iid, &IID___FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry)) *out = &self->iterable;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource)) *out = &self->weak;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs); return S_OK;
}
static ULONG WINAPI decoder_view_addref(decoder_view_i *p) { return decoder_addref(&DECODER_VIEW_OWNER(p)->iface); }
static ULONG WINAPI decoder_view_release(decoder_view_i *p) { return decoder_release(&DECODER_VIEW_OWNER(p)->iface); }
static HRESULT WINAPI decoder_view_query(decoder_view_i *p, REFIID iid, void **out) { return decoder_query(&DECODER_VIEW_OWNER(p)->iface, iid, out); }
static HRESULT WINAPI decoder_view_iids(decoder_view_i *p, ULONG *c, IID **i) { return decoder_iids(&DECODER_VIEW_OWNER(p)->iface, c, i); }
static HRESULT WINAPI decoder_view_name(decoder_view_i *p, HSTRING *n) { return decoder_name(&DECODER_VIEW_OWNER(p)->iface, n); }
static HRESULT WINAPI decoder_view_trust(decoder_view_i *p, TrustLevel *t) { return decoder_trust(&DECODER_VIEW_OWNER(p)->iface, t); }
static HRESULT WINAPI decoder_view_at(decoder_view_i *p, UINT32 index, decoder_entry_i **out)
{
	struct decoder *self = DECODER_VIEW_OWNER(p);
	if (!out) return E_POINTER; *out = NULL;
	if (index >= self->count) return E_BOUNDS;
	decoder_entry_table.AddRef(&self->items[index]->iface); *out = &self->items[index]->iface; return S_OK;
}
static HRESULT WINAPI decoder_view_size(decoder_view_i *p, UINT32 *out)
{ if (!out) return E_POINTER; *out = DECODER_VIEW_OWNER(p)->count; return S_OK; }
static HRESULT WINAPI decoder_view_index(decoder_view_i *p, decoder_entry_i *entry, UINT32 *index, boolean *found)
{
	struct decoder *self = DECODER_VIEW_OWNER(p);
	if (!index || !found) return E_POINTER; *index = 0; *found = FALSE;
	for (UINT32 i = 0; i < self->count; ++i) if (&self->items[i]->iface == entry) { *index = i; *found = TRUE; break; }
	return S_OK;
}
static HRESULT WINAPI decoder_view_many(decoder_view_i *p, UINT32 start, UINT32 size, decoder_entry_i **items, UINT32 *actual)
{
	struct decoder *self = DECODER_VIEW_OWNER(p);
	if (!actual || (size && !items)) return E_POINTER; *actual = 0;
	if (start > self->count) return E_BOUNDS;
	while (*actual < size && start + *actual < self->count) { items[*actual] = &self->items[start + *actual]->iface; decoder_entry_table.AddRef(items[*actual]); ++*actual; }
	return S_OK;
}
static HRESULT WINAPI decoder_iter_query(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p, REFIID iid, void **out) { return decoder_query(&DECODER_ITER_OWNER(p)->iface, iid, out); }
static ULONG WINAPI decoder_iter_addref(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p) { return decoder_addref(&DECODER_ITER_OWNER(p)->iface); }
static ULONG WINAPI decoder_iter_release(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p) { return decoder_release(&DECODER_ITER_OWNER(p)->iface); }
static HRESULT WINAPI decoder_iter_iids(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p, ULONG *c, IID **i) { return decoder_iids(&DECODER_ITER_OWNER(p)->iface, c, i); }
static HRESULT WINAPI decoder_iter_name(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p, HSTRING *n) { return decoder_name(&DECODER_ITER_OWNER(p)->iface, n); }
static HRESULT WINAPI decoder_iter_trust(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p, TrustLevel *t) { return decoder_trust(&DECODER_ITER_OWNER(p)->iface, t); }
static HRESULT WINAPI decoder_iter_first(__FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry *p, __FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry **out)
{
	struct decoder *owner = DECODER_ITER_OWNER(p);
	struct decoder_iterator *iterator;
	if (!out) return E_POINTER; *out = NULL;
	iterator = ALLOC(sizeof(*iterator)); if (!iterator) return E_OUTOFMEMORY;
	iterator->iface.lpVtbl = &decoder_iterator_table; iterator->refs = 1; iterator->owner = owner;
	decoder_addref(&owner->iface);
	raven_weak_source_init(&iterator->weak, iterator, &iterator->refs, (raven_weak_query_fn)decoder_iterator_table.QueryInterface);
	InterlockedIncrement(&raven_xaml_objects); *out = &iterator->iface; return S_OK;
}
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassVtbl decoder_table = {
	decoder_query, decoder_addref, decoder_release, decoder_iids, decoder_name, decoder_trust, decoder_first_value
};
static const __FIVectorView_1_Windows__CFoundation__CIWwwFormUrlDecoderEntryVtbl decoder_view_table = {
	decoder_view_query, decoder_view_addref, decoder_view_release, decoder_view_iids, decoder_view_name, decoder_view_trust,
	decoder_view_at, decoder_view_size, decoder_view_index, decoder_view_many
};
static const __FIIterable_1_Windows__CFoundation__CIWwwFormUrlDecoderEntryVtbl decoder_iter_table = {
	decoder_iter_query, decoder_iter_addref, decoder_iter_release, decoder_iter_iids, decoder_iter_name, decoder_iter_trust, decoder_iter_first
};

static HRESULT WINAPI decoder_iterator_query(decoder_iterator_i *p, REFIID iid, void **out)
{
	struct decoder_iterator *self = DECODER_ITERATOR_OWNER(p);
	if (!out) return E_POINTER; *out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) ||
		IsEqualIID(iid, &IID___FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry)) *out = &self->iface;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource)) *out = &self->weak;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs); return S_OK;
}
static ULONG WINAPI decoder_iterator_addref(decoder_iterator_i *p) { return InterlockedIncrement(&DECODER_ITERATOR_OWNER(p)->refs); }
static ULONG WINAPI decoder_iterator_release(decoder_iterator_i *p)
{
	struct decoder_iterator *self = DECODER_ITERATOR_OWNER(p); LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { raven_weak_source_disconnect(&self->weak); decoder_release(&self->owner->iface); FREE(self); InterlockedDecrement(&raven_xaml_objects); }
	return refs;
}
static HRESULT WINAPI decoder_iterator_iids(decoder_iterator_i *p, ULONG *count, IID **iids)
{ if (!count || !iids) return E_POINTER; *iids = ALLOC(sizeof(IID)); if (!*iids) { *count = 0; return E_OUTOFMEMORY; } **iids = IID___FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntry; *count = 1; return S_OK; }
static HRESULT WINAPI decoder_iterator_name(decoder_iterator_i *p, HSTRING *name)
{ if (!name) return E_POINTER; return WindowsCreateString(decoder_class_name, ARRAYSIZE(decoder_class_name)-1, name); }
static HRESULT WINAPI decoder_iterator_trust(decoder_iterator_i *p, TrustLevel *trust)
{ if (!trust) return E_POINTER; *trust = BaseTrust; return S_OK; }
static HRESULT WINAPI decoder_iterator_current(decoder_iterator_i *p, decoder_entry_i **out)
{
	struct decoder_iterator *self = DECODER_ITERATOR_OWNER(p);
	if (!out) return E_POINTER; *out = NULL;
	if (self->index >= self->owner->count) return E_BOUNDS;
	decoder_entry_table.AddRef(&self->owner->items[self->index]->iface); *out = &self->owner->items[self->index]->iface; return S_OK;
}
static HRESULT WINAPI decoder_iterator_has_current(decoder_iterator_i *p, boolean *out)
{ if (!out) return E_POINTER; *out = DECODER_ITERATOR_OWNER(p)->index < DECODER_ITERATOR_OWNER(p)->owner->count; return S_OK; }
static HRESULT WINAPI decoder_iterator_next(decoder_iterator_i *p, boolean *out)
{
	struct decoder_iterator *self = DECODER_ITERATOR_OWNER(p);
	if (!out) return E_POINTER;
	if (self->index < self->owner->count) ++self->index;
	*out = self->index < self->owner->count; return S_OK;
}
static HRESULT WINAPI decoder_iterator_many(decoder_iterator_i *p, UINT32 size, decoder_entry_i **items, UINT32 *actual)
{
	struct decoder_iterator *self = DECODER_ITERATOR_OWNER(p);
	if (!actual || (size && !items)) return E_POINTER; *actual = 0;
	while (*actual < size && self->index < self->owner->count) {
		items[*actual] = &self->owner->items[self->index++]->iface;
		decoder_entry_table.AddRef(items[*actual]); ++*actual;
	}
	return S_OK;
}
static const __FIIterator_1_Windows__CFoundation__CIWwwFormUrlDecoderEntryVtbl decoder_iterator_table = {
	decoder_iterator_query, decoder_iterator_addref, decoder_iterator_release, decoder_iterator_iids,
	decoder_iterator_name, decoder_iterator_trust, decoder_iterator_current, decoder_iterator_has_current,
	decoder_iterator_next, decoder_iterator_many
};

static HRESULT WINAPI decoder_entry_query(decoder_entry_i *p, REFIID iid, void **out)
{
	struct decoder_entry *self = DECODER_ENTRY_OWNER(p);
	if (!out) return E_POINTER; *out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) || IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderEntry)) *out = &self->iface;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource)) *out = &self->weak;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs); return S_OK;
}
static ULONG WINAPI decoder_entry_addref(decoder_entry_i *p) { return InterlockedIncrement(&DECODER_ENTRY_OWNER(p)->refs); }
static ULONG WINAPI decoder_entry_release(decoder_entry_i *p)
{
	struct decoder_entry *self = DECODER_ENTRY_OWNER(p); LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { raven_weak_source_disconnect(&self->weak); WindowsDeleteString(self->name); WindowsDeleteString(self->value); FREE(self); InterlockedDecrement(&raven_xaml_objects); }
	return refs;
}
static HRESULT WINAPI decoder_entry_iids(decoder_entry_i *p, ULONG *c, IID **i)
{ if (!c || !i) return E_POINTER; *i = ALLOC(sizeof(IID)); if (!*i) { *c = 0; return E_OUTOFMEMORY; } **i = IID___x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderEntry; *c = 1; return S_OK; }
static HRESULT WINAPI decoder_entry_name(decoder_entry_i *p, HSTRING *n)
{ if (!n) return E_POINTER; return WindowsCreateString(decoder_entry_class_name, ARRAYSIZE(decoder_entry_class_name)-1, n); }
static HRESULT WINAPI decoder_entry_trust(decoder_entry_i *p, TrustLevel *t) { if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }
static HRESULT WINAPI decoder_entry_get_name(decoder_entry_i *p, HSTRING *v) { if (!v) return E_POINTER; return WindowsDuplicateString(DECODER_ENTRY_OWNER(p)->name, v); }
static HRESULT WINAPI decoder_entry_get_value(decoder_entry_i *p, HSTRING *v) { if (!v) return E_POINTER; return WindowsDuplicateString(DECODER_ENTRY_OWNER(p)->value, v); }
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderEntryVtbl decoder_entry_table = {
	decoder_entry_query, decoder_entry_addref, decoder_entry_release, decoder_entry_iids, decoder_entry_name, decoder_entry_trust, decoder_entry_get_name, decoder_entry_get_value
};

static HRESULT form_decode(HSTRING input, UINT32 start, UINT32 length, HSTRING *out)
{
	UINT32 n = 0; const WCHAR *text = WindowsGetStringRawBuffer(input, &n);
	BYTE *bytes; WCHAR *wide; UINT32 used = 0;
	if (!out) return E_POINTER; *out = NULL;
	bytes = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)length * 4 + 1);
	wide = HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)length * 2 + 1) * sizeof(WCHAR));
	if (!bytes || !wide) { if (bytes) HeapFree(GetProcessHeap(), 0, bytes); if (wide) HeapFree(GetProcessHeap(), 0, wide); return E_OUTOFMEMORY; }
	for (UINT32 i = 0; i < length; ++i) {
		WCHAR c = text[start + i];
		if (c == L'+' ) bytes[used++] = ' ';
		else if (c == L'%') {
			if (i + 2 >= length) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, wide); return E_INVALIDARG; }
			int hi = uri_hex_value(text[start+i+1]), lo = uri_hex_value(text[start+i+2]);
			if (hi < 0 || lo < 0) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, wide); return E_INVALIDARG; }
			bytes[used++] = (BYTE)((hi << 4) | lo); i += 2;
		} else if (c <= 0x7f) bytes[used++] = (BYTE)c;
		else if (c <= 0x7ff) bytes[used++] = (BYTE)(0xc0 | (c >> 6)), bytes[used++] = (BYTE)(0x80 | (c & 0x3f));
		else if (c >= 0xd800 && c <= 0xdbff && i + 1 < length && text[start+i+1] >= 0xdc00 && text[start+i+1] <= 0xdfff) {
			uint32_t cp = 0x10000 + (((uint32_t)c - 0xd800) << 10) + ((uint32_t)text[start+ ++i] - 0xdc00);
			bytes[used++] = (BYTE)(0xf0 | (cp >> 18)); bytes[used++] = (BYTE)(0x80 | ((cp >> 12) & 0x3f)); bytes[used++] = (BYTE)(0x80 | ((cp >> 6) & 0x3f)); bytes[used++] = (BYTE)(0x80 | (cp & 0x3f));
		} else if (c >= 0xdc00 && c <= 0xdfff) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, wide); return E_INVALIDARG; }
		else bytes[used++] = (BYTE)(0xe0 | (c >> 12)), bytes[used++] = (BYTE)(0x80 | ((c >> 6) & 0x3f)), bytes[used++] = (BYTE)(0x80 | (c & 0x3f));
	}
	int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)bytes, used, wide, length * 2);
	if (!chars && used) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, wide); return E_INVALIDARG; }
	HRESULT hr = WindowsCreateString(wide, chars, out);
	HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, wide); return hr;
}
static HRESULT create_decoder(HSTRING input, decoder_i **out)
{
	UINT32 length = 0; const WCHAR *text = WindowsGetStringRawBuffer(input, &length);
	struct decoder *self;
	if (!out) return E_POINTER; *out = NULL;
	if (length && text[0] == L'?') { ++text; --length; }
	self = ALLOC(sizeof(*self)); if (!self) return E_OUTOFMEMORY;
	self->iface.lpVtbl = &decoder_table; self->view.lpVtbl = &decoder_view_table; self->iterable.lpVtbl = &decoder_iter_table; self->refs = 1;
	raven_weak_source_init(&self->weak, self, &self->refs, (raven_weak_query_fn)decoder_query);
	InterlockedIncrement(&raven_xaml_objects);
	/* Count fields before allocating so a malformed percent escape can unwind a complete prefix. */
	UINT32 count = 0; for (UINT32 i = 0; i < length; ++i) if (text[i] == L'&') ++count;
	if (length) ++count;
	if (count) { self->items = ALLOC((SIZE_T)count * sizeof(*self->items)); if (!self->items) { decoder_release(&self->iface); return E_OUTOFMEMORY; } }
	UINT32 pos = 0;
	while (pos < length) {
		UINT32 end = pos; while (end < length && text[end] != L'&') ++end;
		UINT32 equals = pos; while (equals < end && text[equals] != L'=') ++equals;
		HSTRING name = NULL, value = NULL;
		HRESULT hr = form_decode(input, (UINT32)(text - WindowsGetStringRawBuffer(input, NULL)) + pos, equals - pos, &name);
		if (SUCCEEDED(hr) && equals < end) hr = form_decode(input, (UINT32)(text - WindowsGetStringRawBuffer(input, NULL)) + equals + 1, end - equals - 1, &value);
		else if (SUCCEEDED(hr)) hr = WindowsCreateString(L"", 0, &value);
		if (FAILED(hr)) { if (name) WindowsDeleteString(name); if (value) WindowsDeleteString(value); decoder_release(&self->iface); return hr; }
		struct decoder_entry *entry = ALLOC(sizeof(*entry));
		if (!entry) { WindowsDeleteString(name); WindowsDeleteString(value); decoder_release(&self->iface); return E_OUTOFMEMORY; }
		entry->iface.lpVtbl = &decoder_entry_table; entry->refs = 1; entry->name = name; entry->value = value;
		raven_weak_source_init(&entry->weak, entry, &entry->refs, (raven_weak_query_fn)decoder_entry_query);
		InterlockedIncrement(&raven_xaml_objects); self->items[self->count++] = entry;
		pos = end + 1;
	}
	*out = &self->iface; return S_OK;
}

static HRESULT decoder_factory_query(REFIID iid, void **out)
{
	if (!out) return E_POINTER; *out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IActivationFactory)) *out = &decoder_factory.activation;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassFactory)) *out = &decoder_factory.factory;
	else return E_NOINTERFACE;
	InterlockedIncrement(&decoder_factory.refs); return S_OK;
}
static HRESULT WINAPI decoder_factory_part_query(decoder_factory_i *p, REFIID i, void **o) { return decoder_factory_query(i,o); }
static ULONG WINAPI decoder_factory_addref(decoder_factory_i *p) { return InterlockedIncrement(&decoder_factory.refs); }
static ULONG WINAPI decoder_factory_release(decoder_factory_i *p) { return InterlockedDecrement(&decoder_factory.refs); }
static HRESULT WINAPI decoder_factory_iids(decoder_factory_i *p, ULONG *c, IID **i) { if (!c || !i) return E_POINTER; *c=0; *i=NULL; return S_OK; }
static HRESULT WINAPI decoder_factory_name(decoder_factory_i *p, HSTRING *n) { if (!n) return E_POINTER; return WindowsCreateString(decoder_class_name, ARRAYSIZE(decoder_class_name)-1, n); }
static HRESULT WINAPI decoder_factory_trust(decoder_factory_i *p, TrustLevel *t) { if (!t) return E_POINTER; *t=BaseTrust; return S_OK; }
static HRESULT WINAPI decoder_factory_create(decoder_factory_i *p, HSTRING q, decoder_i **out) { return create_decoder(q, out); }
static HRESULT WINAPI decoder_activation_query(IActivationFactory *p, REFIID i, void **o) { return decoder_factory_query(i,o); }
static ULONG WINAPI decoder_activation_addref(IActivationFactory *p) { return InterlockedIncrement(&decoder_factory.refs); }
static ULONG WINAPI decoder_activation_release(IActivationFactory *p) { return InterlockedDecrement(&decoder_factory.refs); }
static HRESULT WINAPI decoder_activation_iids(IActivationFactory *p, ULONG *c, IID **i) { return decoder_factory_iids(NULL,c,i); }
static HRESULT WINAPI decoder_activation_name(IActivationFactory *p, HSTRING *n) { return decoder_factory_name(NULL,n); }
static HRESULT WINAPI decoder_activation_trust(IActivationFactory *p, TrustLevel *t) { return decoder_factory_trust(NULL,t); }
static HRESULT WINAPI decoder_activation_create(IActivationFactory *p, IInspectable **out)
{
	HSTRING empty = NULL;
	HRESULT hr;
	if (!out) return E_POINTER; *out = NULL;
	hr = WindowsCreateString(L"", 0, &empty);
	if (SUCCEEDED(hr)) hr = create_decoder(empty, (decoder_i **)out);
	if (empty) WindowsDeleteString(empty);
	return hr;
}
static const __x_ABI_CWindows_CFoundation_CIWwwFormUrlDecoderRuntimeClassFactoryVtbl decoder_factory_table = {
	decoder_factory_part_query, decoder_factory_addref, decoder_factory_release, decoder_factory_iids, decoder_factory_name, decoder_factory_trust, decoder_factory_create
};
static const IActivationFactoryVtbl decoder_activation_table = {
	decoder_activation_query, decoder_activation_addref, decoder_activation_release, decoder_activation_iids, decoder_activation_name, decoder_activation_trust, decoder_activation_create
};

#define STRING_OWNER(p) CONTAINING_RECORD(p, struct uri, stringable)
static HRESULT WINAPI str_query(stringable_i *p, REFIID iid, void **out) { return uri_query(&STRING_OWNER(p)->iface, iid, out); }
static ULONG WINAPI str_addref(stringable_i *p) { return uri_addref(&STRING_OWNER(p)->iface); }
static ULONG WINAPI str_release(stringable_i *p) { return uri_release(&STRING_OWNER(p)->iface); }
static HRESULT WINAPI str_iids(stringable_i *p, ULONG *count, IID **iids) { return uri_iids(&STRING_OWNER(p)->iface, count, iids); }
static HRESULT WINAPI str_name(stringable_i *p, HSTRING *out) { return uri_name(&STRING_OWNER(p)->iface, out); }
static HRESULT WINAPI str_trust(stringable_i *p, TrustLevel *out) { return uri_trust(&STRING_OWNER(p)->iface, out); }
static HRESULT WINAPI str_string(stringable_i *p, HSTRING *out) { return uri_absolute(&STRING_OWNER(p)->iface, out); }
static const __x_ABI_CWindows_CFoundation_CIStringableVtbl stringable_table = {
	str_query, str_addref, str_release, str_iids, str_name, str_trust, str_string
};
static HRESULT create_uri(HSTRING input, uri_i **out)
{
	UINT32 length = 0, scheme = 0, authority, path, end, query;
	const WCHAR *text = WindowsGetStringRawBuffer(input, &length);
	struct uri *self;
	uri_trace(text, length, "create_uri");
	if (!out) return E_POINTER;
	*out = NULL;
	if (!length || !((text[0] >= L'a' && text[0] <= L'z') || (text[0] >= L'A' && text[0] <= L'Z'))) { OutputDebugStringA("raven-xaml: uri scheme refused\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	while (scheme < length && ((text[scheme] >= L'a' && text[scheme] <= L'z') ||
		(text[scheme] >= L'0' && text[scheme] <= L'9') || text[scheme] == L'+' || text[scheme] == L'-' || text[scheme] == L'.')) ++scheme;
	if (scheme < length && text[scheme] >= L'A' && text[scheme] <= L'Z') return 0x80004011; /* PROBE */
	if (scheme >= length || text[scheme] != L':') { OutputDebugStringA("raven-xaml: uri colon refused\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (scheme + 2 >= length || text[scheme+1] != L'/' || text[scheme+2] != L'/') return 0x80004012; /* PROBE */
	authority = scheme + 3; path = authority;
	while (path < length && text[path] != L'/' && text[path] != L'?' && text[path] != L'#') ++path;
	/* An authority that names a package — ms-appx://Microsoft.UI.Xaml.2.8/... — carries the dots and upper case a host
	 * form keeps, so the host form lifts the lower-case-only rule for the authority segment. */
	const UINT32 host_form = path > authority && text[authority] != L'/';
	/* Only canonical ASCII without escapes or dot segments is represented until full IRI support exists. */
	for (UINT32 i = authority; i < length; ++i)
		if (text[i] <= 0x20 || text[i] >= 0x7f || text[i] == L'%' || text[i] == L'\\' || text[i] == L'@' ||
			(!host_form && i < path && ((text[i] >= L'A' && text[i] <= L'Z') || text[i] == L':'))) return 0x80004013; /* PROBE */
	for (UINT32 i = path; i < length && text[i] != L'?' && text[i] != L'#'; ++i)
		if (text[i] == L'/' && i+1 < length && text[i+1] == L'.' &&
			(i+2 == length || text[i+2] == L'/' || text[i+2] == L'?' || text[i+2] == L'#' ||
			(text[i+2] == L'.' && (i+3 == length || text[i+3] == L'/' || text[i+3] == L'?' || text[i+3] == L'#')))) return 0x80004014; /* PROBE */
	end = path; while (end < length && text[end] != L'?' && text[end] != L'#') ++end;
	query = end; if (query < length && text[query] == L'?') { while (query < length && text[query] != L'#') ++query; }
	if (scheme == 7 && CompareStringOrdinal(text, scheme, L"shapr3d", scheme, FALSE) == CSTR_EQUAL &&
		GetEnvironmentVariableW(L"RAVEN_URI_TRACE", NULL, 0)) {
		UINT32 fields = query > end ? 1 : 0;
		for (UINT32 i = end; i < query; ++i) if (text[i] == L'&') ++fields;
		char note[128];
		wsprintfA(note, "raven-xaml: Shapr callback URI length=%u query_chars=%u query_fields=%u\n",
			(unsigned)length, (unsigned)(query - end), (unsigned)fields);
		raven_trace_note(note);
	}
	if (path == length || text[path] != L'/') return 0x80004015; /* PROBE */
	self = ALLOC(sizeof *self); if (!self) return E_OUTOFMEMORY;
	self->iface.lpVtbl = &uri_table; self->stringable.lpVtbl = &stringable_table; self->refs = 1;
	self->scheme_end = scheme; self->path_start = path; self->path_end = end; self->query_end = query; self->length = length;
	HRESULT result = WindowsDuplicateString(input, &self->raw);
	if (FAILED(result)) { FREE(self); return result; }
	raven_weak_source_init(&self->weak, self, &self->refs, (raven_weak_query_fn)uri_query);
	InterlockedIncrement(&raven_xaml_objects); *out = &self->iface; return S_OK;
}
struct factory { IActivationFactory activation; uri_factory_i factory; uri_escape_i escape; LONG refs; };
static struct factory factory;
static HRESULT factory_query(REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IActivationFactory)) *out = &factory.activation;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClassFactory)) *out = &factory.factory;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIUriEscapeStatics)) *out = &factory.escape;
	else return E_NOINTERFACE;
	InterlockedIncrement(&factory.refs); return S_OK;
}
static HRESULT WINAPI activation_query(IActivationFactory *p, REFIID i, void **out) { return factory_query(i, out); }
static ULONG WINAPI activation_addref(IActivationFactory *p) { return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI activation_release(IActivationFactory *p) { return InterlockedDecrement(&factory.refs); }
static HRESULT WINAPI activation_iids(IActivationFactory *p, ULONG *n, IID **i) { if (!n || !i) return E_POINTER; *n=0; *i=NULL; return S_OK; }
static HRESULT WINAPI activation_name(IActivationFactory *p, HSTRING *n) { return uri_name(NULL,n); }
static HRESULT WINAPI activation_trust(IActivationFactory *p, TrustLevel *t) { return uri_trust(NULL,t); }
static HRESULT WINAPI activation_create(IActivationFactory *p, IInspectable **out) { if (!out) return E_POINTER; *out=NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI factory_part_query(uri_factory_i *p, REFIID i, void **out) { return factory_query(i,out); }
static ULONG WINAPI factory_addref(uri_factory_i *p) { return activation_addref(NULL); }
static ULONG WINAPI factory_release(uri_factory_i *p) { return activation_release(NULL); }
static HRESULT WINAPI factory_iids(uri_factory_i *p, ULONG *n, IID **i) { return activation_iids(NULL,n,i); }
static HRESULT WINAPI factory_name(uri_factory_i *p, HSTRING *n) { return uri_name(NULL,n); }
static HRESULT WINAPI factory_trust(uri_factory_i *p, TrustLevel *t) { return uri_trust(NULL,t); }
static HRESULT WINAPI factory_create(uri_factory_i *p, HSTRING value, uri_i **out) { return create_uri(value,out); }
static HRESULT WINAPI factory_relative(uri_factory_i *p, HSTRING base, HSTRING relative, uri_i **out)
{ if (!out) return E_POINTER; *out=NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI escape_part_query(uri_escape_i *p, REFIID iid, void **out) { return factory_query(iid,out); }
static ULONG WINAPI escape_part_addref(uri_escape_i *p) { return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI escape_part_release(uri_escape_i *p) { return InterlockedDecrement(&factory.refs); }
static HRESULT WINAPI escape_part_iids(uri_escape_i *p, ULONG *n, IID **i) { return activation_iids(NULL,n,i); }
static HRESULT WINAPI escape_part_name(uri_escape_i *p, HSTRING *n) { return uri_name(NULL,n); }
static HRESULT WINAPI escape_part_trust(uri_escape_i *p, TrustLevel *t) { return uri_trust(NULL,t); }

static int uri_hex_value(WCHAR value)
{
	if (value >= L'0' && value <= L'9') return value - L'0';
	if (value >= L'A' && value <= L'F') return value - L'A' + 10;
	if (value >= L'a' && value <= L'f') return value - L'a' + 10;
	return -1;
}

/* URI component escaping works on UTF-8 bytes and leaves only RFC 3986 unreserved
 * characters literal. It deliberately does not translate '+' to space. */
static HRESULT WINAPI escape_component(uri_escape_i *iface, HSTRING input, HSTRING *out)
{
	static const WCHAR hex[] = L"0123456789ABCDEF";
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	UINT32 length = 0;
	const WCHAR *text = input ? WindowsGetStringRawBuffer(input, &length) : NULL;
	if (!text && length) return E_INVALIDARG;
	if (length > (UINT32_MAX - 1) / 12) return E_OUTOFMEMORY;
	WCHAR *encoded = HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)length * 12 + 1) * sizeof(WCHAR));
	if (!encoded) return E_OUTOFMEMORY;
	UINT32 used = 0;
	for (UINT32 i = 0; i < length; ++i) {
		uint32_t point = text[i];
		if (point >= 0xd800 && point <= 0xdbff) {
			if (i + 1 >= length || text[i + 1] < 0xdc00 || text[i + 1] > 0xdfff) { HeapFree(GetProcessHeap(), 0, encoded); return E_INVALIDARG; }
			point = 0x10000 + ((point - 0xd800) << 10) + (text[++i] - 0xdc00);
		} else if (point >= 0xdc00 && point <= 0xdfff) { HeapFree(GetProcessHeap(), 0, encoded); return E_INVALIDARG; }
		BYTE bytes[4]; UINT32 count;
		if (point <= 0x7f) bytes[0] = (BYTE)point, count = 1;
		else if (point <= 0x7ff) bytes[0] = (BYTE)(0xc0 | (point >> 6)), bytes[1] = (BYTE)(0x80 | (point & 0x3f)), count = 2;
		else if (point <= 0xffff) bytes[0] = (BYTE)(0xe0 | (point >> 12)), bytes[1] = (BYTE)(0x80 | ((point >> 6) & 0x3f)), bytes[2] = (BYTE)(0x80 | (point & 0x3f)), count = 3;
		else bytes[0] = (BYTE)(0xf0 | (point >> 18)), bytes[1] = (BYTE)(0x80 | ((point >> 12) & 0x3f)), bytes[2] = (BYTE)(0x80 | ((point >> 6) & 0x3f)), bytes[3] = (BYTE)(0x80 | (point & 0x3f)), count = 4;
		for (UINT32 j = 0; j < count; ++j) {
			BYTE byte = bytes[j];
			if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' || byte == '.' || byte == '~')
				encoded[used++] = (WCHAR)byte;
			else { encoded[used++] = L'%'; encoded[used++] = hex[byte >> 4]; encoded[used++] = hex[byte & 15]; }
		}
	}
	HRESULT result = WindowsCreateString(encoded, used, out);
	HeapFree(GetProcessHeap(), 0, encoded);
	return result;
}

static HRESULT WINAPI unescape_component(uri_escape_i *iface, HSTRING input, HSTRING *out)
{
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	UINT32 length = 0;
	const WCHAR *text = input ? WindowsGetStringRawBuffer(input, &length) : NULL;
	if (!text && length) return E_INVALIDARG;
	if (length > UINT32_MAX / 4) return E_OUTOFMEMORY;
	BYTE *bytes = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)length * 4 + 1);
	WCHAR *decoded = HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)length + 1) * sizeof(WCHAR));
	if (!bytes || !decoded) { if (bytes) HeapFree(GetProcessHeap(), 0, bytes); if (decoded) HeapFree(GetProcessHeap(), 0, decoded); return E_OUTOFMEMORY; }
	UINT32 used = 0;
	for (UINT32 i = 0; i < length; ++i) {
		if (text[i] == L'%') {
			if (i + 2 >= length) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
			int high = uri_hex_value(text[i + 1]), low = uri_hex_value(text[i + 2]);
			if (high < 0 || low < 0) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
			bytes[used++] = (BYTE)((high << 4) | low); i += 2;
		} else if (text[i] <= 0x7f) bytes[used++] = (BYTE)text[i];
		else {
			uint32_t point = text[i];
			if (point >= 0xd800 && point <= 0xdbff) {
				if (i + 1 >= length || text[i + 1] < 0xdc00 || text[i + 1] > 0xdfff) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
				point = 0x10000 + ((point - 0xd800) << 10) + (text[++i] - 0xdc00);
			} else if (point >= 0xdc00 && point <= 0xdfff) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
			if (point <= 0x7ff) bytes[used++] = (BYTE)(0xc0 | (point >> 6)), bytes[used++] = (BYTE)(0x80 | (point & 0x3f));
			else if (point <= 0xffff) bytes[used++] = (BYTE)(0xe0 | (point >> 12)), bytes[used++] = (BYTE)(0x80 | ((point >> 6) & 0x3f)), bytes[used++] = (BYTE)(0x80 | (point & 0x3f));
			else bytes[used++] = (BYTE)(0xf0 | (point >> 18)), bytes[used++] = (BYTE)(0x80 | ((point >> 12) & 0x3f)), bytes[used++] = (BYTE)(0x80 | ((point >> 6) & 0x3f)), bytes[used++] = (BYTE)(0x80 | (point & 0x3f));
		}
	}
	UINT32 i = 0, written = 0;
	while (i < used) {
		uint32_t point;
		BYTE first = bytes[i++];
		UINT32 extra;
		if (first <= 0x7f) point = first, extra = 0;
		else if (first >= 0xc2 && first <= 0xdf) point = first & 0x1f, extra = 1;
		else if (first >= 0xe0 && first <= 0xef) point = first & 0x0f, extra = 2;
		else if (first >= 0xf0 && first <= 0xf4) point = first & 0x07, extra = 3;
		else { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
		if (extra > used - i) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
		for (UINT32 j = 0; j < extra; ++j) { BYTE next = bytes[i++]; if ((next & 0xc0) != 0x80) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; } point = (point << 6) | (next & 0x3f); }
		if ((extra == 1 && point < 0x80) || (extra == 2 && point < 0x800) || (extra == 3 && point < 0x10000) || point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff)) { HeapFree(GetProcessHeap(), 0, bytes); HeapFree(GetProcessHeap(), 0, decoded); return E_INVALIDARG; }
		if (point <= 0xffff) decoded[written++] = (WCHAR)point;
		else { point -= 0x10000; decoded[written++] = (WCHAR)(0xd800 | (point >> 10)); decoded[written++] = (WCHAR)(0xdc00 | (point & 0x3ff)); }
	}
	HRESULT result = WindowsCreateString(decoded, written, out);
	HeapFree(GetProcessHeap(), 0, bytes);
	HeapFree(GetProcessHeap(), 0, decoded);
	return result;
}
static const __x_ABI_CWindows_CFoundation_CIUriEscapeStaticsVtbl escape_table = {
	escape_part_query, escape_part_addref, escape_part_release, escape_part_iids,
	escape_part_name, escape_part_trust, unescape_component, escape_component,
};
static const IActivationFactoryVtbl activation_table = {
	activation_query, activation_addref, activation_release, activation_iids, activation_name, activation_trust, activation_create
};
static const __x_ABI_CWindows_CFoundation_CIUriRuntimeClassFactoryVtbl factory_table = {
	factory_part_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_create, factory_relative
};
static struct factory factory = {{&activation_table}, {&factory_table}, {&escape_table}, 1};

/* The engine-internal creation a compiled document or a dictionary's Source uses: the factory's parser and object, reached
 * without the catalog. */
__declspec(dllexport) HRESULT raven_xaml_uri_create(const WCHAR *text, UINT32 length, IInspectable **out)
{
	HSTRING input = NULL;
	uri_i *uri = NULL;
	HRESULT result;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!text && length)
		return E_POINTER;
	uri_trace(text, length, "raven_xaml_uri_create");
	result = WindowsCreateString(text, length, &input);
	if (FAILED(result))
		return result;
	result = create_uri(input, &uri);
	WindowsDeleteString(input);
	if (SUCCEEDED(result))
		*out = (IInspectable *)uri;
	return result;
}

HRESULT raven_uri_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0; const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (!out) return E_POINTER;
	*out = NULL;
	if (length == ARRAYSIZE(decoder_class_name)-1 && CompareStringOrdinal(text, length, decoder_class_name, -1, FALSE) == CSTR_EQUAL) {
		*out = &decoder_factory.activation; InterlockedIncrement(&decoder_factory.refs); return S_OK;
	}
	if (length != ARRAYSIZE(class_name)-1 || CompareStringOrdinal(text, length, class_name, -1, FALSE) != CSTR_EQUAL) return CLASS_E_CLASSNOTAVAILABLE;
	*out = &factory.activation; InterlockedIncrement(&factory.refs); return S_OK;
}
