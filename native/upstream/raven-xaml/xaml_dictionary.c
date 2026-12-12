/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven XAML component: the Windows.UI.Xaml.ResourceDictionary class.
 *
 * A ResourceDictionary is what an application's App.xaml compiles to and what Application.Resources holds: a map of keys to
 * resources, plus the dictionaries merged into it. The class answers IResourceDictionary, whose own members are the merged
 * dictionary vector and the Source and ThemeDictionaries properties, and the parameterized interface
 * Windows.Foundation.Collections.IMap`2<IInspectable, IInspectable> it derives from — the interface the compiled markup and a
 * WinRT caller use to Insert and Lookup. The object is one COM identity: every part answers for the others, the way the
 * application and element classes do; ThemeDictionaries is the one member that hands out a second object, because a map that
 * is not the dictionary itself is what the property returns.
 *
 * The interface declarations come from Windows.UI.Xaml.winmd by scripts/generate-winrt-header.py; the parameterized
 * instantiations are the hand-derived declarations in windows_ui_xaml_dictionary.h, whose IIDs follow the signature rule and
 * appear in the real Windows.UI.Xaml.dll. The map's vtable carries the seven methods of the generic definition without the
 * inherited IIterable`1.First, the same rule the children vector of xaml_elements.c follows, so no IIterable part exists here
 * yet; enumeration of the contents arrives with the style stage that walks it.
 *
 * Keys: the compiled markup passes string keys, which a WinRT caller sees boxed, so a key that answers
 * IReference`1<HSTRING> compares by its string content (WindowsCompareStringOrdinal) and every other key compares by IUnknown
 * identity. Values are IInspectable references the dictionary owns; Insert replaces an existing key's value and reports the
 * replacement, Lookup and Remove of a missing key fail with E_BOUNDS per the IMap contract, and Clear empties the map. Reads
 * fall through to the merged dictionaries when the own store misses — newest-first, the order the loader's resource
 * resolution documents — while Insert, Remove, Clear and Size stay on the own store, because a merged dictionary is read
 * through the one that merged it and never mutated by it.
 * Mutations do not re-render yet: nothing in the render pass reads resources until the style stage arrives.
 *
 * Source is the one member that loads contents the caller did not Insert: setting it resolves the Uri's local package path
 * through the resource index (the same PRI path Application.LoadComponent uses), loads the compiled dictionary document into
 * a fresh dictionary and adopts its entries. The load is atomic — a document that fails leaves this dictionary as it was —
 * and a Source that resolves back into itself is refused at a bounded recursion depth instead of looping. The Windows
 * behavior of clearing Source with NULL is not reproduced: the setter refuses NULL, because whether the contents clear with
 * it cannot be verified here. */
#define INITGUID
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include "windows_ui_xaml_dictionary.h"
#include "windows_ui_xaml_application.h"
#include <windows.foundation.h>

#define ALLOC(size) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define FREE(block) HeapFree(GetProcessHeap(), 0, (block))

typedef __x_ABI_CWindows_CUI_CXaml_CIApplication application_i;

typedef __x_ABI_CWindows_CUI_CXaml_CIResourceDictionary resource1;
typedef __x_ABI_CWindows_CFoundation_CIUriRuntimeClass uri1;
typedef __FIReference_1_HSTRING boxed_string;

static const WCHAR class_name[] = L"Windows.UI.Xaml.ResourceDictionary";
static const WCHAR controls_resources_name[] = L"Microsoft.UI.Xaml.Controls.XamlControlsResources";
static const WCHAR map_class_name[] =
	L"Windows.Foundation.Collections.IMap`2<Windows.Foundation.IInspectable, Windows.Foundation.IInspectable>";
static const WCHAR map_view_class_name[] =
	L"Windows.Foundation.Collections.IMapView`2<Windows.Foundation.IInspectable, Windows.Foundation.IInspectable>";
static const WCHAR merged_class_name[] =
	L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.ResourceDictionary>";

static HRESULT inspectable_iids(ULONG *count, IID **iids)
{
	if (!count || !iids)
		return E_POINTER;
	*count = 0;
	*iids = NULL;
	return S_OK;
}

static HRESULT inspectable_trust(TrustLevel *level)
{
	if (!level)
		return E_POINTER;
	*level = BaseTrust;
	return S_OK;
}

static int equal_iid(REFIID left, const IID *right)
{
	return left->Data1 == right->Data1 && left->Data2 == right->Data2 && left->Data3 == right->Data3 &&
		left->Data4[0] == right->Data4[0] && left->Data4[1] == right->Data4[1] &&
		left->Data4[2] == right->Data4[2] && left->Data4[3] == right->Data4[3] &&
		left->Data4[4] == right->Data4[4] && left->Data4[5] == right->Data4[5] &&
		left->Data4[6] == right->Data4[6] && left->Data4[7] == right->Data4[7];
}

static HRESULT make_name(const WCHAR *text, HSTRING *name)
{
	if (!name)
		return E_POINTER;
	return WindowsCreateString(text, (UINT32)lstrlenW(text), name);
}

/* The dictionary */

struct dictionary;
struct merged_vector;
struct dictionary_store;

struct resource_part { const __x_ABI_CWindows_CUI_CXaml_CIResourceDictionaryVtbl *lpVtbl; struct dictionary *owner; };
struct inner_part { const IInspectableVtbl *lpVtbl; struct dictionary *owner; };
struct map_part {
	const __FIMap_2_IInspectable_IInspectableVtbl *lpVtbl;
	struct dictionary *owner;
	struct dictionary_store *store;
};

struct dictionary_entry {
	IInspectable *key;
	IInspectable *value;
	UINT32 string_hash;
	UINT32 next; /* the next entry of its hash bucket, when the store's bucket index is built */
	void *deferred;
	UINT32 token;
	raven_resource_realize_fn realize;
	raven_resource_release_fn release;
};

/* One map's storage. The dictionary owns two: its own contents — the IMap it derives from — and ThemeDictionaries, whose
 * keys ("Default", "Dark", "Light", "HighContrast") select the dictionary a theme stage reads. The flat entry array stays
 * the storage and the iteration order; a bucket index over it, built once a store outgrows the linear-scan threshold,
 * makes each find walk only the entries its hash names instead of the whole store. */
#define STORE_INDEX_NONE 0xFFFFFFFFu
#define STORE_INDEX_MIN 64 /* the entry count the first bucket table is built at */
struct dictionary_store {
	struct dictionary_entry *entries;
	UINT32 count, capacity;
	UINT32 *bucket_heads; /* each bucket's first entry, STORE_INDEX_NONE when empty; NULL until the index is built */
	UINT32 *bucket_tails; /* each bucket's last entry, so entries link in insertion order */
	UINT32 bucket_count;  /* a power of two, or 0 while the store scans flat */
};

/* The merged dictionaries: the vector IResourceDictionary.MergedDictionaries hands out, appended to by the compiled App.xaml
 * (XamlControlsResources and the theme dictionaries). The same subset the children vector implements is real; the slots the
 * loader does not need yet answer E_NOTIMPL at their exact signatures. */
struct merged_vector {
	const __FIVector_1_Windows__CUI__CXaml__CResourceDictionaryVtbl *lpVtbl;
	LONG refs;
	resource1 **items;
	UINT32 count, capacity;
};

struct dictionary {
	struct resource_part resource;
	struct map_part map;
	struct map_part theme;
	struct inner_part inner;
	struct raven_weak_source weak;
	IInspectable *outer;
	LONG refs;
	struct dictionary_store store;
	struct dictionary_store themes;
	IInspectable *source;
	struct merged_vector *merged;
	const WCHAR *name_override;
};

static struct dictionary *create_dictionary(void);
static const __FIMap_2_IInspectable_IInspectableVtbl map_table;
static HRESULT dictionary_query_any(struct dictionary *self, REFIID iid, void **out);
static ULONG dictionary_addref(struct dictionary *self);
static ULONG dictionary_release(struct dictionary *self);
ULONG merged_release(struct merged_vector *self);

/* Two boxed strings compare by their content; anything else compares by IUnknown identity, since one object can arrive through
 * different interfaces. A boxed string never matches a non-string key by content. This component's own string boxes compare
 * through their stored handle — the keys stay alive for the duration of the call, so the duplicate get_Value hands out is
 * unnecessary here — while any other Reference`1<HSTRING> keeps the copy path with the same comparison. */
static int key_matches(IInspectable *stored, IInspectable *probe)
{
	HSTRING borrowed_one = NULL, borrowed_other = NULL;
	int matches = 0;
	const int left_borrowed = SUCCEEDED(raven_xaml_string_box_handle(stored, &borrowed_one)) && borrowed_one;
	const int right_borrowed = left_borrowed &&
		SUCCEEDED(raven_xaml_string_box_handle(probe, &borrowed_other)) && borrowed_other;
	if (left_borrowed && right_borrowed) {
		INT32 order = 1;
		if (WindowsCompareStringOrdinal(borrowed_one, borrowed_other, &order) == S_OK)
			matches = order == 0;
		return matches;
	}
	{
		boxed_string *left = NULL, *right = NULL;
		const int left_string = SUCCEEDED(stored->lpVtbl->QueryInterface(stored, &IID___FIReference_1_HSTRING,
			(void **)&left)) && left;
		if (left_string &&
			SUCCEEDED(probe->lpVtbl->QueryInterface(probe, &IID___FIReference_1_HSTRING, (void **)&right)) && right) {
			HSTRING one = NULL, other = NULL;
			INT32 order = 1;
			if (left->lpVtbl->get_Value(left, &one) == S_OK && right->lpVtbl->get_Value(right, &other) == S_OK &&
				WindowsCompareStringOrdinal(one, other, &order) == S_OK)
				matches = order == 0;
			if (one)
				WindowsDeleteString(one);
			if (other)
				WindowsDeleteString(other);
		} else {
			IUnknown *one = NULL, *other = NULL;
			if (SUCCEEDED(stored->lpVtbl->QueryInterface(stored, &IID_IUnknown, (void **)&one)) && one &&
				SUCCEEDED(probe->lpVtbl->QueryInterface(probe, &IID_IUnknown, (void **)&other)) && other)
				matches = one == other;
			if (one)
				one->lpVtbl->Release(one);
			if (other)
				other->lpVtbl->Release(other);
		}
		if (left)
			left->lpVtbl->Release(left);
		if (right)
			right->lpVtbl->Release(right);
	}
	return matches;
}

/* Avoid COM string comparisons for unequal resource keys while retaining full equality checks for collisions. This
 * component's own string boxes hash their stored handle's buffer; any other Reference`1<HSTRING> hashes the duplicate
 * get_Value hands out. Both paths read the same buffer, so the value does not depend on the box's kind. */
static UINT32 key_string_hash(IInspectable *key)
{
	HSTRING handle = NULL;
	UINT32 hash = 0;
	if (!key)
		return 0;
	if (SUCCEEDED(raven_xaml_string_box_handle(key, &handle)) && handle) {
		UINT32 length = 0;
		const WCHAR *text = WindowsGetStringRawBuffer(handle, &length);
		hash = 2166136261u;
		for (UINT32 i = 0; i < length; ++i) hash = (hash ^ text[i]) * 16777619u;
		return hash;
	}
	{
		__FIReference_1_HSTRING *reference = NULL;
		if (SUCCEEDED(key->lpVtbl->QueryInterface(key, &IID___FIReference_1_HSTRING, (void **)&reference)) && reference) {
			HSTRING value = NULL;
			if (SUCCEEDED(reference->lpVtbl->get_Value(reference, &value))) {
				UINT32 length = 0;
				const WCHAR *text = WindowsGetStringRawBuffer(value, &length);
				hash = 2166136261u;
				for (UINT32 i = 0; i < length; ++i) hash = (hash ^ text[i]) * 16777619u;
			}
			WindowsDeleteString(value);
			reference->lpVtbl->Release(reference);
		}
	}
	return hash;
}

/* The bucket index over one store's entries: every entry whose key hashed non-zero (a string key; a non-string key
 * hashes zero and can only match another identity-equal non-string key, which hashes zero too) links into the bucket its
 * stored hash names, at the tail, so a bucket's chain walks in insertion order — the order the flat scan answers in. The
 * table is built once the store outgrows the flat-scan threshold and rehashed at twice its size; any mutation that moves
 * entries (a Remove) drops it, and the next insert rebuilds it whole. */
static void store_index_link(struct dictionary_store *store, UINT32 index)
{
	const UINT32 bucket = store->entries[index].string_hash & (store->bucket_count - 1);
	store->entries[index].next = STORE_INDEX_NONE;
	if (store->bucket_tails[bucket] != STORE_INDEX_NONE)
		store->entries[store->bucket_tails[bucket]].next = index;
	else
		store->bucket_heads[bucket] = index;
	store->bucket_tails[bucket] = index;
}

static void store_index_drop(struct dictionary_store *store)
{
	if (store->bucket_heads) {
		FREE(store->bucket_heads);
		store->bucket_heads = NULL;
	}
	if (store->bucket_tails) {
		FREE(store->bucket_tails);
		store->bucket_tails = NULL;
	}
	store->bucket_count = 0;
}

static void store_index_build(struct dictionary_store *store, UINT32 bucket_count)
{
	store_index_drop(store);
	if (!(store->bucket_heads = ALLOC(sizeof(UINT32) * (SIZE_T)bucket_count)) ||
		!(store->bucket_tails = ALLOC(sizeof(UINT32) * (SIZE_T)bucket_count))) {
		store_index_drop(store);
		return; /* the store keeps the flat scan it ran before the index existed */
	}
	store->bucket_count = bucket_count;
	for (UINT32 bucket = 0; bucket < bucket_count; ++bucket) {
		store->bucket_heads[bucket] = STORE_INDEX_NONE;
		store->bucket_tails[bucket] = STORE_INDEX_NONE;
	}
	for (UINT32 index = 0; index < store->count; ++index)
		if (store->entries[index].string_hash)
			store_index_link(store, index);
}

/* A store scan: with a bucket table and a hash-carrying probe (a string key), the walk visits only the entries whose
 * stored hash names the probe's bucket, and the full-hash check — the flat scan's filter — leaves key_matches for the
 * entries whose whole stored hash equals the probe's, so a mask collision costs a word compare instead of a string
 * comparison and the walk answers the same entry the flat scan would, in the same order (a bucket chain walks in
 * insertion order). A probe without a hash (a non-string key) and a store without a table keep the flat scan. */
static struct dictionary_entry *store_find_hash(struct dictionary_store *store, IInspectable *key, UINT32 hash)
{
	if (hash && store->bucket_count) {
		for (UINT32 index = store->bucket_heads[hash & (store->bucket_count - 1)]; index != STORE_INDEX_NONE;
			index = store->entries[index].next)
			if (store->entries[index].string_hash == hash &&
				key_matches(store->entries[index].key, key))
				return &store->entries[index];
		return NULL;
	}
	for (UINT32 index = 0; index < store->count; ++index)
		if ((!hash || !store->entries[index].string_hash || hash == store->entries[index].string_hash) &&
			key_matches(store->entries[index].key, key))
			return &store->entries[index];
	return NULL;
}

static struct dictionary_entry *store_find(struct dictionary_store *store, IInspectable *key)
{
	return store_find_hash(store, key, key_string_hash(key));
}

static void entry_release_deferred(struct dictionary_entry *entry)
{
	void *context = entry->deferred;
	raven_resource_release_fn release = entry->release;
	entry->deferred = NULL; entry->realize = NULL; entry->release = NULL;
	if (release) release(context);
}

static BOOL trace_framework_resources(void);
static int key_is_string(IInspectable *key, HSTRING *text);

static BOOL trace_dashboard_key(const WCHAR *text)
{
	static const WCHAR *prefixes[] = {L"Dashboard", L"ProjectsGridView", L"ContentSection", L"WrapGrid", L"NavigationView"};
	if (!text) return FALSE;
	for (UINT32 i = 0; i < ARRAYSIZE(prefixes); ++i) {
		const WCHAR *left = text, *right = prefixes[i];
		while (*right && *left == *right) { ++left; ++right; }
		if (!*right) return TRUE;
	}
	return FALSE;
}

static HRESULT entry_read(struct dictionary *owner, struct dictionary_store *store, IInspectable *key,
	struct dictionary_entry *entry, IInspectable **out)
{
	*out = NULL;
	if (!entry) return E_BOUNDS;
	if (entry->realize) {
		HRESULT result = entry->realize(entry->deferred, (IInspectable *)&owner->resource, entry->token);
		if (trace_framework_resources()) {
			HSTRING text = NULL;
			char note[384];
			UINT32 length = 0;
			const WCHAR *raw = NULL;
			if (key_is_string(key, &text)) raw = WindowsGetStringRawBuffer(text, &length);
			if (trace_dashboard_key(raw)) {
				wsprintfA(note, "entry_read owner=%08lx%08lx result=0x%08lx key=<%.*S>\r\n",
					(unsigned long)((uintptr_t)owner >> 32), (unsigned long)(uintptr_t)owner, (unsigned long)result,
					length < 100 ? (int)length : 100, raw);
				raven_trace_resource_note(note);
			}
			WindowsDeleteString(text);
		}
		if (FAILED(result)) return result;
		/* Realization may grow the store or replace several aliases. */
		entry = store_find(store, key);
		if (!entry || entry->realize) return E_UNEXPECTED;
	}
	*out = entry->value;
	if (*out) (*out)->lpVtbl->AddRef(*out);
	return S_OK;
}

static void store_clear(struct dictionary_store *store)
{
	for (UINT32 index = 0; index < store->count; ++index) {
		entry_release_deferred(&store->entries[index]);
		if (store->entries[index].key)
			entry_release_deferred(&store->entries[index]);
		store->entries[index].key->lpVtbl->Release(store->entries[index].key);
		if (store->entries[index].value)
			store->entries[index].value->lpVtbl->Release(store->entries[index].value);
	}
	if (store->entries)
		FREE(store->entries);
	store_index_drop(store);
	store->entries = NULL;
	store->count = 0;
	store->capacity = 0;
}

/* The entries of one store move into another: Source adoption and its rollback both need the transfer, never a copy. */
static void store_adopt(struct dictionary_store *into, struct dictionary_store *from)
{
	store_clear(into);
	*into = *from;
	from->entries = NULL;
	from->count = 0;
	from->capacity = 0;
	from->bucket_heads = NULL; /* the bucket index moves with the entries it indexes */
	from->bucket_tails = NULL;
	from->bucket_count = 0;
}

static ULONG dictionary_addref(struct dictionary *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG dictionary_release(struct dictionary *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		raven_weak_source_disconnect(&self->weak);
		store_clear(&self->store);
		store_clear(&self->themes);
		if (self->source)
			self->source->lpVtbl->Release(self->source);
		if (self->merged)
			merged_release(self->merged);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

/* The value ProvideStaticResourceValue (node 34) and ProvideThemeResourceValue (node 35) put in a dictionary: a keyed
 * reference, not the resource itself, because a compiled App.xaml names resources another dictionary in the same tree
 * defines — a merged dictionary that loads later, or an enclosing scope. The loader follows the reference when the entry
 * is read, through the same scope stack and with a hop limit, so a chain of references terminates. A WinRT caller never
 * sees one: the object answers IInspectable only. */
struct resource_reference {
	const IInspectableVtbl *lpVtbl;
	LONG refs;
	WCHAR *key;
	UINT32 length;
	BOOL theme;
};

static const WCHAR reference_class_name[] = L"Windows.UI.Xaml.ResourceReference";

static HRESULT WINAPI reference_query(IInspectable *This, REFIID iid, void **out)
{
	struct resource_reference *self = (struct resource_reference *)This;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = self;
	return S_OK;
}

static ULONG WINAPI reference_addref(IInspectable *This)
{
	return (ULONG)InterlockedIncrement(&((struct resource_reference *)This)->refs);
}

static ULONG WINAPI reference_release(IInspectable *This)
{
	struct resource_reference *self = (struct resource_reference *)This;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->key)
			FREE(self->key);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI reference_iids(IInspectable *This, ULONG *count, IID **iids)
{
	(void)This;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI reference_name(IInspectable *This, HSTRING *name)
{
	(void)This;
	return make_name(reference_class_name, name);
}

static HRESULT WINAPI reference_trust(IInspectable *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

static const IInspectableVtbl reference_table = {
	reference_query, reference_addref, reference_release, reference_iids, reference_name, reference_trust
};

HRESULT raven_xaml_resource_reference_create(const WCHAR *key, UINT32 length, BOOL theme, IInspectable **out)
{
	struct resource_reference *self;
	if (!out || !key || !length)
		return E_POINTER;
	*out = NULL;
	if (!(self = ALLOC(sizeof *self)))
		return E_OUTOFMEMORY;
	if (!(self->key = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)length * sizeof(WCHAR)))) {
		FREE(self);
		return E_OUTOFMEMORY;
	}
	memcpy(self->key, key, (SIZE_T)length * sizeof(WCHAR));
	self->length = length;
	self->theme = theme;
	self->refs = 1;
	self->lpVtbl = &reference_table;
	InterlockedIncrement(&raven_xaml_objects);
	*out = (IInspectable *)self;
	return S_OK;
}

BOOL raven_xaml_resource_reference_key(IInspectable *object, const WCHAR **key, UINT32 *length, BOOL *theme)
{
	struct resource_reference *self;
	if (!object || object->lpVtbl != &reference_table)
		return FALSE;
	self = (struct resource_reference *)object;
	if (key)
		*key = self->key;
	if (length)
		*length = self->length;
	if (theme)
		*theme = self->theme;
	return TRUE;
}

/* The IResourceDictionary part */

static HRESULT WINAPI resource_query(resource1 *iface, REFIID iid, void **out)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	return self->outer ? IInspectable_QueryInterface(self->outer, iid, out) : dictionary_query_any(self, iid, out);
}

static ULONG WINAPI resource_addref(resource1 *iface)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	return self->outer ? IInspectable_AddRef(self->outer) : dictionary_addref(self);
}

static ULONG WINAPI resource_release(resource1 *iface)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	return self->outer ? IInspectable_Release(self->outer) : dictionary_release(self);
}

static HRESULT WINAPI resource_iids(resource1 *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI resource_name(resource1 *iface, HSTRING *name)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	return make_name(self->name_override ? self->name_override : class_name, name);
}

static HRESULT WINAPI resource_trust(resource1 *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

/* The source document a WinRT caller sets: the Uri rides back out unchanged, and the entries arrive through a nested load
 * of the compiled dictionary document. The nested load is bounded, because a document whose Source names itself would
 * otherwise recurse without end; the Windows behavior of setting NULL is not reproduced (see the file comment). */
#define SOURCE_DEPTH 16
static LONG source_depth;

extern const WCHAR *raven_xaml_get_current_theme(UINT32 *length);
extern void raven_xaml_set_pending_theme(const WCHAR *theme, UINT32 length);

/* The framework merge adopts its documents tolerantly: the app's own Source loads refuse what the engine cannot apply,
 * the framework dictionary keeps what it can. The loaders run on the calling thread only. */
static int g_tolerant_adopt;

static BOOL trace_framework_resources(void);

static HRESULT adopt_source(struct dictionary *self, IInspectable *locator)
{
	static const WCHAR scheme[] = L"ms-appx://";
	static const WCHAR files[] = L"/Files";
	static const WCHAR xaml_suffix[] = L".xaml";
	WCHAR path[1024];
	WCHAR package[128];
	const WCHAR *text, *rest;
	UINT32 rest_length, package_length = 0;
	uri1 *uri = NULL;
	HSTRING absolute = NULL;
	const BYTE *blob = NULL;
	UINT32 length = 0, path_length, bytes = 0;
	struct dictionary *loaded = NULL;
	HRESULT result;
	const char *trace_stage = "query";
	if (!locator)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_dictionary.c:468\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	result = IInspectable_QueryInterface(locator, &IID___x_ABI_CWindows_CFoundation_CIUriRuntimeClass, (void **)&uri);
	if (FAILED(result))
		return result;
	trace_stage = "absolute-uri";
	result = uri->lpVtbl->get_AbsoluteUri(uri, &absolute);
	uri->lpVtbl->Release(uri);
	if (FAILED(result))
		return result;
	text = WindowsGetStringRawBuffer(absolute, &length);
	if (length < ARRAYSIZE(scheme) - 1 + 2 + ARRAYSIZE(xaml_suffix) - 1 ||
		length + ARRAYSIZE(files) >= ARRAYSIZE(path) ||
		CompareStringOrdinal(text, ARRAYSIZE(scheme) - 1, scheme, -1, TRUE) != CSTR_EQUAL ||
		CompareStringOrdinal(text + length - (ARRAYSIZE(xaml_suffix) - 1), ARRAYSIZE(xaml_suffix) - 1, xaml_suffix, -1, TRUE) != CSTR_EQUAL) {
		result = E_NOTIMPL;
		goto done;
	}
	/* Shortcut: only local package XAML without escaping or URI qualifiers is resolved here; the query, fragment, escape
	 * and backslash forms answer E_NOTIMPL the way Application.LoadComponent refuses them. */
	for (UINT32 index = ARRAYSIZE(scheme) - 1; index < length; ++index)
		if (!text[index] || text[index] == L'?' || text[index] == L'#' || text[index] == L'%' || text[index] == L'\\') {
			result = E_NOTIMPL;
			goto done;
		}
	rest = text + ARRAYSIZE(scheme) - 1;
	rest_length = length - (ARRAYSIZE(scheme) - 1);
	if (rest[0] != L'/') {
		/* The host form names another package: ms-appx://Microsoft.UI.Xaml.2.8/Microsoft.UI.Xaml/Themes/... The path that
		 * follows the host reads that package's own index, the way MRT's AllResourceMaps carries one map per package. */
		const WCHAR *slash = rest;
		while (slash < rest + rest_length && *slash != L'/')
			++slash;
		if (slash == rest || slash == rest + rest_length || (size_t)(slash - rest) >= ARRAYSIZE(package)) {
			result = E_NOTIMPL;
			goto done;
		}
		package_length = (UINT32)(slash - rest);
		memcpy(package, rest, (SIZE_T)package_length * sizeof(WCHAR));
		package[package_length] = 0;
		rest_length -= package_length;
		rest = slash;
	}
	memcpy(path, files, (ARRAYSIZE(files) - 1) * sizeof(WCHAR));
	path_length = ARRAYSIZE(files) - 1 + rest_length;
	memcpy(path + ARRAYSIZE(files) - 1, rest, (rest_length - 5) * sizeof(WCHAR));
	path_length -= 1; /* .xaml becomes .xbf */
	memcpy(path + path_length - 4, L".xbf", 4 * sizeof(WCHAR));
	if (package_length)
		result = raven_pri_get_blob_from(package, package_length, path, path_length, &blob, &bytes);
	else
		result = raven_pri_get_blob(path, path_length, &blob, &bytes);
	if (FAILED(result))
		goto done;
	trace_stage = "allocate-dictionary";
	if (!(loaded = create_dictionary())) {
		result = E_OUTOFMEMORY;
		goto done;
	}
	UINT32 current_theme_length = 0;
	const WCHAR *current_theme = raven_xaml_get_current_theme(&current_theme_length);
	raven_xaml_set_pending_theme(current_theme, current_theme_length);
	trace_stage = "load-xbf";
	if (g_tolerant_adopt)
		result = raven_xaml_load_into_tolerant(blob, bytes, (IInspectable *)&loaded->resource);
	else
		result = raven_xaml_load_into(blob, bytes, (IInspectable *)&loaded->resource);
	raven_xaml_set_pending_theme(NULL, 0);
	if (FAILED(result))
		goto done;
	trace_stage = "adopt";
	/* Adoption replaces the contents: the compiled markup sets Source on a fresh dictionary, and a WinRT caller that wants
	 * to keep earlier entries can merge them in later. Both maps move — a document's ThemeDictionaries is as much part of it
	 * as its own entries. The Uri becomes the Source only once the document landed. */
	store_adopt(&self->store, &loaded->store);
	store_adopt(&self->themes, &loaded->themes);
	if (self->source)
		self->source->lpVtbl->Release(self->source);
	self->source = locator;
	locator->lpVtbl->AddRef(locator);
done:
	if (trace_framework_resources()) {
		char note[1200], uri_text[768] = "<unavailable>";
		if (absolute) {
			const WCHAR *raw = WindowsGetStringRawBuffer(absolute, NULL);
			if (raw)
				WideCharToMultiByte(CP_UTF8, 0, raw, -1, uri_text, ARRAYSIZE(uri_text), NULL, NULL);
		}
		wsprintfA(note, "source self=%08lx%08lx loaded=%08lx%08lx resource=%08lx%08lx stage=%s hr=0x%08lx entries=%u themes=%u uri=<%s>\r\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
			(unsigned long)((uintptr_t)loaded >> 32), (unsigned long)(uintptr_t)loaded,
			(unsigned long)((uintptr_t)(loaded ? &loaded->resource : NULL) >> 32),
			(unsigned long)(uintptr_t)(loaded ? &loaded->resource : NULL), trace_stage, (unsigned long)result,
			loaded ? loaded->store.count : 0, loaded ? loaded->themes.count : 0, uri_text);
		raven_trace_resource_note(note);
	}
	if (loaded)
		dictionary_release(loaded);
	WindowsDeleteString(absolute);
	return result;
}

static HRESULT WINAPI resource_get_source(resource1 *iface, uint64_t out)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	IInspectable **value = (IInspectable **)(uintptr_t)out;
	if (!value)
		return E_POINTER;
	*value = self->source;
	if (*value)
		(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

static HRESULT WINAPI resource_put_source(resource1 *iface, uint64_t value)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	HRESULT result;
	if (InterlockedIncrement(&source_depth) > SOURCE_DEPTH) {
		InterlockedDecrement(&source_depth);
		/* A Source graph that names itself compiles to no usable dictionary; the document is refused, not followed. */
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_dictionary.c:569\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	result = adopt_source(self, (IInspectable *)(uintptr_t)value);
	InterlockedDecrement(&source_depth);
	return result;
}

static HRESULT WINAPI resource_get_merged(resource1 *iface, void **out)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	InterlockedIncrement(&self->merged->refs);
	*out = self->merged;
	return S_OK;
}

/* ThemeDictionaries is a map of its own: the property hands out the same live storage a WinRT caller fills, and the loader
 * inserts into it when a compiled document names the property. */
static HRESULT WINAPI resource_get_theme(resource1 *iface, uint64_t out)
{
	struct dictionary *self = ((struct resource_part *)iface)->owner;
	__FIMap_2_IInspectable_IInspectable **value = (__FIMap_2_IInspectable_IInspectable **)(uintptr_t)out;
	if (!value)
		return E_POINTER;
	*value = (__FIMap_2_IInspectable_IInspectable *)&self->theme;
	dictionary_addref(self);
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CIResourceDictionaryVtbl resource_table = {
	.QueryInterface = resource_query,
	.AddRef = resource_addref,
	.Release = resource_release,
	.GetIids = resource_iids,
	.GetRuntimeClassName = resource_name,
	.GetTrustLevel = resource_trust,
	.get_Source = resource_get_source,
	.put_Source = resource_put_source,
	.get_MergedDictionaries = resource_get_merged,
	.get_ThemeDictionaries = resource_get_theme,
};

/* The IMap<Object, Object> part: the slots the compiled markup and a WinRT caller use. */

static HRESULT WINAPI map_query(__FIMap_2_IInspectable_IInspectable *iface, REFIID iid, void **out)
{
	struct dictionary *self = ((struct map_part *)iface)->owner;
	return self->outer ? IInspectable_QueryInterface(self->outer, iid, out) : dictionary_query_any(self, iid, out);
}

static ULONG WINAPI map_addref(__FIMap_2_IInspectable_IInspectable *iface)
{
	struct dictionary *self = ((struct map_part *)iface)->owner;
	return self->outer ? IInspectable_AddRef(self->outer) : dictionary_addref(self);
}

static ULONG WINAPI map_release(__FIMap_2_IInspectable_IInspectable *iface)
{
	struct dictionary *self = ((struct map_part *)iface)->owner;
	return self->outer ? IInspectable_Release(self->outer) : dictionary_release(self);
}

static HRESULT WINAPI map_iids(__FIMap_2_IInspectable_IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI map_name(__FIMap_2_IInspectable_IInspectable *iface, HSTRING *name)
{
	(void)iface;
	return make_name(map_class_name, name);
}

static HRESULT WINAPI map_trust(__FIMap_2_IInspectable_IInspectable *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

/* One store's content lookup: the key a compiled document names resolves through the same boxed-string comparison the map
 * uses, so a resource key and an entry inserted by the document meet in the middle. */
static HRESULT store_lookup(struct dictionary *owner, struct dictionary_store *store, const WCHAR *text, UINT32 length, IInspectable **out)
{
	IInspectable *key;
	struct dictionary_entry *entry;
	HRESULT result = E_BOUNDS;
	if (!out || !text)
		return E_POINTER;
	*out = NULL;
	key = raven_xaml_boxed_string(text, length);
	if (!key)
		return E_OUTOFMEMORY;
	entry = store_find(store, key);
	if (entry && (entry->value || entry->realize)) result = entry_read(owner, store, key, entry, out);
	key->lpVtbl->Release(key);
	return result;
}

/* The dictionary a QI handed back is one identity: its map part names the owner and the store that part reads. */
static struct dictionary *dictionary_of(IInspectable *object)
{
	__FIMap_2_IInspectable_IInspectable *map = NULL;
	struct dictionary *self = NULL;
	if (!object)
		return NULL;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID___FIMap_2_IInspectable_IInspectable, (void **)&map)) || !map)
		return NULL;
	if (map->lpVtbl == &map_table)
		self = ((struct map_part *)map)->owner;
	map->lpVtbl->Release(map);
	return self;
}

#define LOOKUP_DEPTH 16

/* Resource lookup in one dictionary: its own entries first, then its merged dictionaries newest-first, the same precedence
 * the real lookup gives a merged dictionary appended later. Theme dictionaries are a separate stage (see below). */
static HRESULT dictionary_lookup_depth(struct dictionary *self, const WCHAR *text, UINT32 length, IInspectable **out,
	int depth)
{
	HRESULT result = store_lookup(self, &self->store, text, length, out);
	if (SUCCEEDED(result) || depth >= LOOKUP_DEPTH)
		return result;
	for (UINT32 index = self->merged->count; index; ) {
		struct dictionary *merged = dictionary_of((IInspectable *)self->merged->items[--index]);
		if (!merged)
			continue;
		result = dictionary_lookup_depth(merged, text, length, out, depth + 1);
		if (SUCCEEDED(result))
			return result;
	}
	return E_BOUNDS;
}

HRESULT raven_xaml_dictionary_lookup(IInspectable *object, const WCHAR *text, UINT32 length, IInspectable **out)
{
	struct dictionary *self;
	if (!out)
		return E_POINTER;
	*out = NULL;
	self = dictionary_of(object);
	if (!self)
		return E_NOINTERFACE;
	return dictionary_lookup_depth(self, text, length, out, 0);
}

/* Each dictionary's own entries and selected theme precede its merged dictionaries, newest first. */
static HRESULT dictionary_lookup_theme_depth(struct dictionary *self, const WCHAR *text, UINT32 length,
	const WCHAR *theme, UINT32 theme_length, IInspectable **out, int depth)
{
	static const WCHAR fallback[] = L"Default";
	IInspectable *selected = NULL;
	if (trace_framework_resources() && trace_dashboard_key(text)) {
		char note[256];
		wsprintfA(note, "lookup key=<%.*S> owner=%08lx%08lx merged_vector=%08lx%08lx depth=%d entries=%u themes=%u merged=%u\r\n",
			length < 100 ? (int)length : 100, text,
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
			(unsigned long)((uintptr_t)self->merged >> 32), (unsigned long)(uintptr_t)self->merged,
			depth, self->store.count, self->themes.count, self->merged ? self->merged->count : 0);
		raven_trace_resource_note(note);
	}
	HRESULT result = store_lookup(self, &self->store, text, length, out);
	if (SUCCEEDED(result) || depth >= LOOKUP_DEPTH) return result;
	if (theme && theme_length)
		result = store_lookup(self, &self->themes, theme, theme_length, &selected);
	if (FAILED(result))
		result = store_lookup(self, &self->themes, fallback, ARRAYSIZE(fallback) - 1, &selected);
	if (SUCCEEDED(result) && selected) {
		struct dictionary *child = dictionary_of(selected);
		result = child ? dictionary_lookup_depth(child, text, length, out, depth + 1) : E_NOINTERFACE;
		selected->lpVtbl->Release(selected);
		if (result != E_BOUNDS) return result;
	}
	for (UINT32 index = self->merged->count; index; ) {
		IInspectable *item = (IInspectable *)self->merged->items[--index];
		struct dictionary *child = dictionary_of(item);
		if (trace_framework_resources() && trace_dashboard_key(text)) {
			char note[192];
			wsprintfA(note, "lookup merge owner=%08lx%08lx child=%08lx%08lx index=%u valid=%u\r\n",
				(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
				(unsigned long)((uintptr_t)child >> 32), (unsigned long)(uintptr_t)child,
				index, child != NULL);
			raven_trace_resource_note(note);
		}
		if (!child) continue;
		result = dictionary_lookup_theme_depth(child, text, length, theme, theme_length, out, depth + 1);
		if (result != E_BOUNDS) return result;
	}
	return E_BOUNDS;
}

/* A projected Page can hand FrameworkElement.Resources to the loader as a managed ResourceDictionary wrapper. Its IMap
 * answers direct entries, while its merged dictionaries are exposed only through IResourceDictionary.MergedDictionaries.
 * Walk those children newest-first, then let each native dictionary apply its own theme and merged-resource rules. */
static HRESULT dictionary_lookup_object_theme(IInspectable *object, const WCHAR *text, UINT32 length,
	const WCHAR *theme, UINT32 theme_length, IInspectable **out, int depth, BOOL force_projected_walk)
{
	struct dictionary *native;
	__FIMap_2_IInspectable_IInspectable *map = NULL;
	resource1 *resource = NULL;
	__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *merged = NULL;
	IInspectable *key = NULL;
	HRESULT result;
	UINT32 size = 0;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!object || !text) return E_POINTER;
	if (depth >= LOOKUP_DEPTH) return E_BOUNDS;
	native = dictionary_of(object);
	if (native && !force_projected_walk)
		return dictionary_lookup_theme_depth(native, text, length, theme, theme_length, out, 0);
	result = IInspectable_QueryInterface(object, &IID___FIMap_2_IInspectable_IInspectable, (void **)&map);
	if (trace_framework_resources() && trace_dashboard_key(text)) {
		HSTRING runtime_name = NULL;
		UINT32 runtime_length = 0;
		const WCHAR *runtime_text = NULL;
		char note[384];
		if (SUCCEEDED(object->lpVtbl->GetRuntimeClassName(object, &runtime_name)) && runtime_name)
			runtime_text = WindowsGetStringRawBuffer(runtime_name, &runtime_length);
		wsprintfA(note, "object map query key=<%.*S> object=%08lx%08lx native=%08lx%08lx class=<%.*S> hr=0x%08lx map=%08lx%08lx\r\n",
			length < 80 ? (int)length : 80, text,
			(unsigned long)((uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
			(unsigned long)((uintptr_t)native >> 32), (unsigned long)(uintptr_t)native,
			runtime_text ? (runtime_length < 80 ? (int)runtime_length : 80) : 1, runtime_text ? runtime_text : L"?",
			(unsigned long)result, (unsigned long)((uintptr_t)map >> 32), (unsigned long)(uintptr_t)map);
		raven_trace_resource_note(note);
		if (runtime_name) WindowsDeleteString(runtime_name);
	}
	if (SUCCEEDED(result) && map) {
		key = raven_xaml_boxed_string(text, length);
		if (!key) {
			map->lpVtbl->Release(map);
			return E_OUTOFMEMORY;
		}
		result = map->lpVtbl->Lookup(map, key, out);
		key->lpVtbl->Release(key);
		if (result == S_OK && *out) {
			map->lpVtbl->Release(map);
			return S_OK;
		}
		if (*out) { IInspectable_Release(*out); *out = NULL; }
		map->lpVtbl->Release(map);
		map = NULL;
		if (result != E_BOUNDS && FAILED(result))
			return result;
	} else if (map) {
		map->lpVtbl->Release(map);
		map = NULL;
	}
	result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&resource);
	if (trace_framework_resources() && trace_dashboard_key(text)) {
		char note[256];
		wsprintfA(note, "object resource query key=<%.*S> object=%08lx%08lx hr=0x%08lx resource=%08lx%08lx\r\n",
			length < 100 ? (int)length : 100, text,
			(unsigned long)((uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
			(unsigned long)result, (unsigned long)((uintptr_t)resource >> 32), (unsigned long)(uintptr_t)resource);
		raven_trace_resource_note(note);
	}
	if (FAILED(result) || !resource)
		return E_BOUNDS;
	result = resource->lpVtbl->get_MergedDictionaries(resource, (void **)&merged);
	resource->lpVtbl->Release(resource);
	if (FAILED(result) || !merged) return E_BOUNDS;
	result = merged->lpVtbl->get_Size(merged, &size);
	if (trace_framework_resources() && trace_dashboard_key(text)) {
		char note[256];
		wsprintfA(note, "object merged key=<%.*S> object=%08lx%08lx merged=%08lx%08lx size_hr=0x%08lx size=%u depth=%d\r\n",
			length < 100 ? (int)length : 100, text,
			(unsigned long)((uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
			(unsigned long)((uintptr_t)merged >> 32), (unsigned long)(uintptr_t)merged,
			(unsigned long)result, size, depth);
		raven_trace_resource_note(note);
	}
	if (FAILED(result)) {
		merged->lpVtbl->Release(merged);
		return E_BOUNDS;
	}
	for (UINT32 index = size; index; ) {
		__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *child = NULL;
		result = merged->lpVtbl->GetAt(merged, --index, &child);
		if (FAILED(result) || !child) continue;
		if (trace_framework_resources() && trace_dashboard_key(text)) {
			char note[192];
			wsprintfA(note, "object child key=<%.*S> parent=%08lx%08lx child=%08lx%08lx index=%u depth=%d\r\n",
				length < 100 ? (int)length : 100, text,
				(unsigned long)((uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
				(unsigned long)((uintptr_t)child >> 32), (unsigned long)(uintptr_t)child, index, depth);
			raven_trace_resource_note(note);
		}
		result = dictionary_lookup_object_theme((IInspectable *)child, text, length, theme, theme_length,
			out, depth + 1, FALSE);
		child->lpVtbl->Release(child);
		if (result != E_BOUNDS) {
			merged->lpVtbl->Release(merged);
			return result;
		}
	}
	merged->lpVtbl->Release(merged);
	return E_BOUNDS;
}

HRESULT raven_xaml_dictionary_lookup_theme(IInspectable *object, const WCHAR *text, UINT32 length,
	const WCHAR *theme, UINT32 theme_length, IInspectable **out)
{
	struct dictionary *self;
	if (!out) return E_POINTER;
	*out = NULL;
	self = dictionary_of(object);
	if (!self)
		return dictionary_lookup_object_theme(object, text, length, theme, theme_length, out, 0, FALSE);
	HRESULT result = dictionary_lookup_theme_depth(self, text, length, theme, theme_length, out, 0);
	/* Some managed ResourceDictionary wrappers delegate IMap to their app dictionary while exposing the page-local
	 * merged list through IResourceDictionary. A native miss is not final until that wrapper list is checked. */
	if (result == E_BOUNDS || result == E_NOINTERFACE) {
		BOOL native_identity = object == (IInspectable *)&self->resource ||
			object == (IInspectable *)&self->map || object == (IInspectable *)&self->theme ||
			object == (IInspectable *)&self->inner;
		/* Native dictionary misses are common during style loading. Only perform the projected collection walk when
		 * the original projected object is distinct from the native map owner's interfaces. */
		if (trace_framework_resources() && trace_dashboard_key(text)) {
			char note[256];
			wsprintfA(note, "lookup wrapper key=<%.*S> object=%08lx%08lx native=%08lx%08lx hr=0x%08lx native_identity=%u\r\n",
				length < 100 ? (int)length : 100, text,
				(unsigned long)((uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
				(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
				(unsigned long)result, native_identity);
			raven_trace_resource_note(note);
		}
		if (!native_identity)
			result = dictionary_lookup_object_theme(object, text, length, theme, theme_length, out, 0, TRUE);
	}
	return result;
}

/* A key that answers IReference`1<HSTRING>: its text is what matches a merged dictionary's entries, the way a compiled
 * document's keys arrive boxed. */
static int key_is_string(IInspectable *key, HSTRING *text)
{
	boxed_string *box = NULL;
	int is_string = SUCCEEDED(key->lpVtbl->QueryInterface(key, &IID___FIReference_1_HSTRING, (void **)&box)) && box;
	*text = NULL;
	if (is_string && box->lpVtbl->get_Value(box, text) != S_OK) {
		*text = NULL;
		is_string = 0;
	}
	if (box)
		box->lpVtbl->Release(box);
	return is_string;
}

/* One map read: the own store first, then — for the dictionary's own map only — the merged dictionaries newest-first, the
 * documented lookup order the loader's resource resolution follows. Only a string key crosses a dictionary boundary, since
 * merged entries compare by string content; writes, Size and Remove stay on the own store, because a merged dictionary is
 * read through the one that merged it and never mutated by it. The theme map shares this code but reads the theme store,
 * which never falls through. */

/* The framework theme dictionary. The WinUI framework package the application itself depends on carries the theme
 * documents Windows serves behind every ResourceDictionary lookup — the named styles and theme resources
 * ("AccentButtonStyle", the ButtonStyle family, the system colours) that live in the framework's generic.xaml and
 * ThemeDictionaries, not in the application's own documents. This engine serves exactly those documents: the same
 * construction XamlControlsResources performs (the package's own index, the theme XBFs it registers), built once as a
 * process-wide dictionary and consulted after an application dictionary's own chain misses. A key the framework
 * documents do not define still misses — the fallback answers only what the shipped documents genuinely carry. */
static IInspectable *g_framework_dictionary;
static LONG g_framework_ready;
static DWORD g_framework_builder;

/* The application's requested theme name, the way the loader's resource resolution reads it: Light for the default 0,
 * Dark for 1. The framework documents keep their theme resources under these dictionary names. */
static void requested_theme_name(const WCHAR **name, UINT32 *length)
{
	static const WCHAR light[] = L"Light";
	static const WCHAR dark[] = L"Dark";
	IInspectable *current = NULL;
	application_i *app = NULL;
	INT32 theme = 0;
	*name = light;
	*length = ARRAYSIZE(light) - 1;
	if (FAILED(raven_xaml_application_current(&current)) || !current)
		return;
	if (SUCCEEDED(IInspectable_QueryInterface(current, &IID__x_ABI_CWindows_CUI_CXaml_CIApplication, (void **)&app)) && app) {
		if (FAILED(app->lpVtbl->get_RequestedTheme(app, &theme)))
			theme = 0;
		app->lpVtbl->Release(app);
	}
	IInspectable_Release(current);
	/* ApplicationTheme: Light is 0, Dark is 1. */
	if (theme == 1) {
		*name = dark;
		*length = ARRAYSIZE(dark) - 1;
	}
}

static struct dictionary *framework_dictionary_data(void)
{
	if (InterlockedCompareExchange(&g_framework_ready, 1, 0) == 0) {
		IInspectable *object = NULL;
		g_framework_builder = GetCurrentThreadId();
		if (raven_xaml_dictionary_create_controls_resources(&object) == S_OK && object) {
			struct dictionary *built = dictionary_of(object);
			/* keep the built dictionary for the process lifetime — the fallback backs every read — but only when the
			 * framework package actually contributed content; without one the dictionary stays unbuilt (an
			 * environment with no framework package keeps the component unloadable exactly as before) */
			if (built && (built->store.count || (built->merged && built->merged->count))) {
				g_framework_dictionary = object;
				object = NULL;
			}
		}
		if (object)
			object->lpVtbl->Release(object);
		g_framework_builder = 0;
		InterlockedExchange(&g_framework_ready, 2);
	} else if (g_framework_builder == GetCurrentThreadId()) {
		/* the build itself consults dictionaries (the merge's Source loads resolve resources) and must not fall
		 * through the half-built fallback it is constructing: answer nothing this early */
		return NULL;
	} else {
		while (InterlockedCompareExchange(&g_framework_ready, 2, 2) != 2)
			Sleep(0);
	}
	return g_framework_dictionary ? dictionary_of(g_framework_dictionary) : NULL;
}

static HRESULT framework_dictionary_lookup(const WCHAR *text, UINT32 length, IInspectable **out)
{
	struct dictionary *framework = framework_dictionary_data();
	const WCHAR *theme = NULL;
	UINT32 theme_length = 0;
	HRESULT result;
	if (!framework)
		return E_BOUNDS;
	/* Theme-aware: the framework documents keep the colour and brush resources in their ThemeDictionaries, selected
	 * by the application's requested theme the way the loader's ThemeResource resolution selects. */
	requested_theme_name(&theme, &theme_length);
	result = dictionary_lookup_theme_depth(framework, text, length, theme, theme_length, out, 0);
	if (SUCCEEDED(result))
		return result;
	/* The framework level continues below the WinUI documents exactly as the loader's resolution does: the OS's
	 * system colours, then the platform's named default styles. A key none of them define still misses. */
	result = raven_xaml_system_color(text, length, theme, theme_length, out);
	if (result != S_FALSE)
		return result;
	result = raven_xaml_platform_resource(text, length, out);
	return result == S_FALSE ? E_BOUNDS : result;
}

static BOOL framework_dictionary_contains(const WCHAR *text, UINT32 length)
{
	/* The contains check goes through the same lookup the map face serves, so an absent key and a present-but-deferred
	 * one behave identically to Lookup. */
	IInspectable *found = NULL;
	const BOOL present = SUCCEEDED(framework_dictionary_lookup(text, length, &found)) && found;
	if (found)
		found->lpVtbl->Release(found);
	return present;
}

HRESULT raven_xaml_dictionary_lookup_framework(const WCHAR *text, UINT32 length, IInspectable **out)
{
	if (!text || !out)
		return E_POINTER;
	*out = NULL;
	return framework_dictionary_lookup(text, length, out);
}

BOOL raven_xaml_dictionary_framework_contains(const WCHAR *text, UINT32 length)
{
	if (!text)
		return FALSE;
	return framework_dictionary_contains(text, length);
}

static HRESULT map_read(struct map_part *part, IInspectable *key, IInspectable **value)
{
	struct dictionary_entry *entry = store_find(part->store, key);
	if (entry) return entry_read(part->owner, part->store, key, entry, value);
	*value = NULL;
	if (part->store == &part->owner->store) {
		HSTRING text = NULL;
		if (key_is_string(key, &text)) {
			UINT32 length = 0;
			const WCHAR *raw = WindowsGetStringRawBuffer(text, &length);
			HRESULT result;
			result = dictionary_lookup_depth(part->owner, raw, length, value, 0);
			if (FAILED(result)) {
				/* The application dictionary's chain missed: the framework theme dictionary gets one read before the
				 * miss is answered, the way Windows serves the framework's theme resources behind every dictionary. */
				result = framework_dictionary_lookup(raw, length, value);
			}
			if (FAILED(result)) {
				if (trace_framework_resources() && trace_dashboard_key(raw)) {
					char note[256];
					wsprintfA(note, "map miss owner=%08lx%08lx result=0x%08lx key=<%.*S> size=%u merged=%u\r\n",
						(unsigned long)((uintptr_t)part->owner >> 32), (unsigned long)(uintptr_t)part->owner,
						(unsigned long)result, length < 100 ? (int)length : 100, raw,
						part->owner->store.count, part->owner->merged ? part->owner->merged->count : 0);
					raven_trace_resource_note(note);
				}
			}
			WindowsDeleteString(text);
			return result;
		}
	}
	{
		char note[192];
		wsprintfA(note, "raven-xaml: map Lookup E_BOUNDS key=<non-string %p>\n", (void *)(uintptr_t)key);
		raven_trace_note(note);
	}
	return E_BOUNDS;
}

static HRESULT WINAPI map_lookup(__FIMap_2_IInspectable_IInspectable *iface, IInspectable *key, IInspectable **value)
{
	struct map_part *part = (struct map_part *)iface;
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (!key)
		return E_POINTER;
	return map_read(part, key, value);
}

static HRESULT WINAPI map_size(__FIMap_2_IInspectable_IInspectable *iface, UINT32 *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct map_part *)iface)->store->count;
	return S_OK;
}

static BOOL dictionary_contains(struct dictionary *self, IInspectable *key, unsigned depth)
{
	if (store_find(&self->store, key)) return TRUE;
	if (depth >= LOOKUP_DEPTH) return FALSE;
	for (UINT32 i = self->merged->count; i; ) {
		struct dictionary *child = dictionary_of((IInspectable *)self->merged->items[--i]);
		if (child && dictionary_contains(child, key, depth + 1)) return TRUE;
	}
	return FALSE;
}

static HRESULT WINAPI map_has_key(__FIMap_2_IInspectable_IInspectable *iface, IInspectable *key, boolean *found)
{
	struct map_part *part = (struct map_part *)iface;
	HSTRING text = NULL;
	if (!found) return E_POINTER;
	*found = FALSE;
	if (!key) return E_POINTER;
	if (store_find(part->store, key)) *found = TRUE;
	else if (part->store == &part->owner->store && key_is_string(key, &text)) {
		UINT32 length = 0;
		const WCHAR *raw = WindowsGetStringRawBuffer(text, &length);
		if (dictionary_contains(part->owner, key, 0))
			*found = TRUE;
		else
			*found = framework_dictionary_contains(raw, length) ? TRUE : FALSE;
		WindowsDeleteString(text);
	}
	return S_OK;
}

static HRESULT WINAPI map_get_view(__FIMap_2_IInspectable_IInspectable *iface,
	__FIMapView_2_IInspectable_IInspectable **view);

/* One insert pass: the entry whose key matches is replaced, otherwise the key appends; either way the caller receives the
 * entry and the key's hash is computed once for the scan and the record both. The scan answers the same entry store_find
 * would, so a caller that continues to use the entry (the deferred loads) needs no second find. */
static struct dictionary_entry *map_insert_entry(struct dictionary_store *store, IInspectable *key,
	IInspectable *value, boolean *replaced, HRESULT *result)
{
	struct dictionary_entry *entry = NULL;
	*result = S_OK;
	if (replaced)
		*replaced = FALSE;
	if (!key) {
		*result = E_POINTER;
		return NULL;
	}
	{
		const UINT32 hash = key_string_hash(key);
		entry = store_find_hash(store, key, hash);
		if (entry) {
			if (replaced)
				*replaced = TRUE;
			if (value)
				value->lpVtbl->AddRef(value);
			if (entry->value)
				entry->value->lpVtbl->Release(entry->value);
			entry_release_deferred(entry);
			entry->value = value;
			return entry;
		}
		if (store->count == store->capacity) {
			const UINT32 capacity = store->capacity ? store->capacity * 2 : 4;
			struct dictionary_entry *entries =
				HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)capacity * sizeof *entries);
			if (!entries) {
				*result = E_OUTOFMEMORY;
				return NULL;
			}
			if (store->entries) {
				for (UINT32 index = 0; index < store->count; ++index)
					entries[index] = store->entries[index];
				FREE(store->entries);
			}
			store->entries = entries;
			store->capacity = capacity;
		}
		{
			const UINT32 appended = store->count;
			memset(&store->entries[appended], 0, sizeof store->entries[appended]);
			store->entries[appended].string_hash = hash;
			store->entries[appended].key = key;
			store->entries[appended].value = value;
			key->lpVtbl->AddRef(key);
			if (value)
				value->lpVtbl->AddRef(value);
			++store->count;
			/* the bucket index follows the append: built once the store is worth indexing, rehashed at twice its
			 * size, otherwise — a table existing — the new entry joins its bucket at the tail (a key without a
			 * string hash joins no bucket; nothing with a hash can match it) */
			if (!store->bucket_count && store->count >= STORE_INDEX_MIN)
				store_index_build(store, STORE_INDEX_MIN);
			else if (store->bucket_count && store->count > store->bucket_count * 2)
				store_index_build(store, store->bucket_count * 2);
			else if (hash && store->bucket_count)
				store_index_link(store, appended);
			return &store->entries[appended];
		}
	}
}

static HRESULT WINAPI map_insert(__FIMap_2_IInspectable_IInspectable *iface, IInspectable *key, IInspectable *value,
	boolean *replaced)
{
	struct map_part *part = (struct map_part *)iface;
	HRESULT result;
	map_insert_entry(part->store, key, value, replaced, &result);
	return result;
}

HRESULT raven_xaml_dictionary_defer(IInspectable *object, const WCHAR *text, UINT32 length, void *context,
	UINT32 token, raven_resource_realize_fn realize, raven_resource_release_fn release)
{
	struct dictionary *self = dictionary_of(object);
	IInspectable *key;
	struct dictionary_entry *entry;
	HRESULT result;
	if (!self || !realize || !release) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	key = raven_xaml_boxed_string(text, length);
	if (!key) return E_OUTOFMEMORY;
	/* The insert pass hands back the entry it found or appended, so the deferred state lands on it directly — the second
	 * find the old shape ran answered exactly this entry, with the whole store scanned twice for it. */
	entry = map_insert_entry(&self->store, key, NULL, NULL, &result);
	if (trace_framework_resources() && trace_dashboard_key(text)) {
		char note[160];
		wsprintfA(note, "defer owner=%08lx%08lx resource=%08lx%08lx result=0x%08lx count=%u key=<%.*S>\r\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
			(unsigned long)((uintptr_t)&self->resource >> 32), (unsigned long)(uintptr_t)&self->resource,
			(unsigned long)result, self->store.count, length < 100 ? (int)length : 100, text);
		raven_trace_resource_note(note);
	}
	if (SUCCEEDED(result) && entry) {
		entry->deferred = context; entry->token = token; entry->realize = realize; entry->release = release;
	}
	key->lpVtbl->Release(key);
	return result;
}

static HRESULT WINAPI map_remove(__FIMap_2_IInspectable_IInspectable *iface, IInspectable *key)
{
	struct dictionary_store *store = ((struct map_part *)iface)->store;
	if (!key)
		return E_POINTER;
	for (UINT32 index = 0; index < store->count; ++index) {
		if (!key_matches(store->entries[index].key, key))
			continue;
		entry_release_deferred(&store->entries[index]);
		store->entries[index].key->lpVtbl->Release(store->entries[index].key);
		if (store->entries[index].value)
			store->entries[index].value->lpVtbl->Release(store->entries[index].value);
		for (UINT32 rest = index; rest + 1 < store->count; ++rest)
			store->entries[rest] = store->entries[rest + 1];
		--store->count;
		/* the shift moves every entry above the removed one; the chains name the old positions, so the index is
		 * dropped and the next insert rebuilds it whole */
		store_index_drop(store);
		return S_OK;
	}
	return E_BOUNDS;
}

static HRESULT WINAPI map_clear(__FIMap_2_IInspectable_IInspectable *iface)
{
	struct dictionary_store *store = ((struct map_part *)iface)->store;
	for (UINT32 index = 0; index < store->count; ++index) {
		entry_release_deferred(&store->entries[index]);
		store->entries[index].key->lpVtbl->Release(store->entries[index].key);
		if (store->entries[index].value)
			store->entries[index].value->lpVtbl->Release(store->entries[index].value);
	}
	store->count = 0;
	store_index_drop(store);
	return S_OK;
}

static const __FIMap_2_IInspectable_IInspectableVtbl map_table = {
	.QueryInterface = map_query,
	.AddRef = map_addref,
	.Release = map_release,
	.GetIids = map_iids,
	.GetRuntimeClassName = map_name,
	.GetTrustLevel = map_trust,
	.Lookup = map_lookup,
	.get_Size = map_size,
	.HasKey = map_has_key,
	.GetView = map_get_view,
	.Insert = map_insert,
	.Remove = map_remove,
	.Clear = map_clear,
};

/* The ThemeDictionaries map: its own COM identity, because it is not the dictionary. QI(IUnknown) on it answers the map,
 * while the dictionary's own IMap part answers the dictionary; the reference count is still the dictionary's, since the
 * storage the map reads lives and dies with it. */
static HRESULT WINAPI theme_query(__FIMap_2_IInspectable_IInspectable *iface, REFIID iid, void **out)
{
	struct dictionary *self = ((struct map_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID___FIMap_2_IInspectable_IInspectable))
		return E_NOINTERFACE;
	dictionary_addref(self);
	*out = iface;
	return S_OK;
}
static ULONG WINAPI theme_addref(__FIMap_2_IInspectable_IInspectable *iface) { return dictionary_addref(((struct map_part *)iface)->owner); }
static ULONG WINAPI theme_release(__FIMap_2_IInspectable_IInspectable *iface) { return dictionary_release(((struct map_part *)iface)->owner); }

static const __FIMap_2_IInspectable_IInspectableVtbl theme_table = {
	.QueryInterface = theme_query,
	.AddRef = theme_addref,
	.Release = theme_release,
	.GetIids = map_iids,
	.GetRuntimeClassName = map_name,
	.GetTrustLevel = map_trust,
	.Lookup = map_lookup,
	.get_Size = map_size,
	.HasKey = map_has_key,
	.GetView = map_get_view,
	.Insert = map_insert,
	.Remove = map_remove,
	.Clear = map_clear,
};

/* The IMapView<Object, Object> GetView hands out: it reads the dictionary's storage, so it sees later mutations the way the
 * live map does. Split, which a real view offers on oversized maps, is not implemented yet. */

struct map_view {
	const __FIMapView_2_IInspectable_IInspectableVtbl *lpVtbl;
	struct dictionary *owner;
	struct dictionary_store *store;
	LONG refs;
};

static HRESULT WINAPI view_query(__FIMapView_2_IInspectable_IInspectable *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID___FIMapView_2_IInspectable_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct map_view *)iface)->refs);
	*out = iface;
	return S_OK;
}

static ULONG WINAPI view_addref(__FIMapView_2_IInspectable_IInspectable *iface)
{
	return (ULONG)InterlockedIncrement(&((struct map_view *)iface)->refs);
}

static ULONG WINAPI view_release(__FIMapView_2_IInspectable_IInspectable *iface)
{
	struct map_view *self = (struct map_view *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		dictionary_release(self->owner);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI view_iids(__FIMapView_2_IInspectable_IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI view_name(__FIMapView_2_IInspectable_IInspectable *iface, HSTRING *name)
{
	(void)iface;
	return make_name(map_view_class_name, name);
}

static HRESULT WINAPI view_trust(__FIMapView_2_IInspectable_IInspectable *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI view_lookup(__FIMapView_2_IInspectable_IInspectable *iface, IInspectable *key, IInspectable **value)
{
	struct dictionary_store *store = ((struct map_view *)iface)->store;
	struct dictionary_entry *entry;
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (!key)
		return E_POINTER;
	entry = store_find(store, key);
	if (!entry) {
		char note[192];
		HSTRING text = NULL;
		if (key_is_string(key, &text)) {
			UINT32 length = 0;
			const WCHAR *raw = WindowsGetStringRawBuffer(text, &length);
			wsprintfA(note, "raven-xaml: map view Lookup E_BOUNDS key=<%.*S>\n", length < 96 ? (int)length : 96, raw);
			WindowsDeleteString(text);
		} else {
			wsprintfA(note, "raven-xaml: map view Lookup E_BOUNDS key=<non-string %p>\n", (void *)(uintptr_t)key);
		}
		raven_trace_note(note);
		return E_BOUNDS;
	}
	return entry_read(((struct map_view *)iface)->owner, store, key, entry, value);
}

static HRESULT WINAPI view_size(__FIMapView_2_IInspectable_IInspectable *iface, UINT32 *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct map_view *)iface)->store->count;
	return S_OK;
}

static HRESULT WINAPI view_has_key(__FIMapView_2_IInspectable_IInspectable *iface, IInspectable *key, boolean *found)
{
	struct dictionary_store *store = ((struct map_view *)iface)->store;
	if (!found)
		return E_POINTER;
	*found = FALSE;
	if (!key)
		return E_POINTER;
	*found = store_find(store, key) ? TRUE : FALSE;
	return S_OK;
}

static HRESULT WINAPI view_split(__FIMapView_2_IInspectable_IInspectable *iface,
	__FIMapView_2_IInspectable_IInspectable **first, __FIMapView_2_IInspectable_IInspectable **second)
{
	(void)iface;
	if (first)
		*first = NULL;
	if (second)
		*second = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static const __FIMapView_2_IInspectable_IInspectableVtbl map_view_table = {
	.QueryInterface = view_query,
	.AddRef = view_addref,
	.Release = view_release,
	.GetIids = view_iids,
	.GetRuntimeClassName = view_name,
	.GetTrustLevel = view_trust,
	.Lookup = view_lookup,
	.get_Size = view_size,
	.HasKey = view_has_key,
	.Split = view_split,
};

static HRESULT WINAPI map_get_view(__FIMap_2_IInspectable_IInspectable *iface,
	__FIMapView_2_IInspectable_IInspectable **view)
{
	struct map_part *part = (struct map_part *)iface;
	struct map_view *instance;
	if (!view)
		return E_POINTER;
	*view = NULL;
	if (!(instance = ALLOC(sizeof *instance)))
		return E_OUTOFMEMORY;
	instance->lpVtbl = &map_view_table;
	instance->owner = part->owner;
	instance->store = part->store;
	instance->refs = 1;
	dictionary_addref(part->owner);
	InterlockedIncrement(&raven_xaml_objects);
	*view = (__FIMapView_2_IInspectable_IInspectable *)instance;
	return S_OK;
}

/* The merged dictionary vector's methods. */

static HRESULT WINAPI merged_query(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, REFIID iid, void **out)
{
	struct merged_vector *self = (struct merged_vector *)iface;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID___FIVector_1_Windows__CUI__CXaml__CResourceDictionary))
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = self;
	return S_OK;
}

ULONG merged_release(struct merged_vector *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		for (UINT32 index = 0; index < self->count; ++index)
			if (self->items[index])
				self->items[index]->lpVtbl->Release(self->items[index]);
		if (self->items)
			FREE(self->items);
		FREE(self);
	}
	return (ULONG)refs;
}

/* The release the vector's own vtable carries; the dictionary's release reaches merged_release directly. */
static ULONG WINAPI merged_vector_release(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface)
{
	return merged_release((struct merged_vector *)iface);
}

static ULONG WINAPI merged_addref(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface)
{
	return (ULONG)InterlockedIncrement(&((struct merged_vector *)iface)->refs);
}

static HRESULT WINAPI merged_iids(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI merged_name(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, HSTRING *name)
{
	(void)iface;
	return make_name(merged_class_name, name);
}

static HRESULT WINAPI merged_trust(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI merged_get_at(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 index,
	resource1 **value)
{
	struct merged_vector *self = (struct merged_vector *)iface;
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (index >= self->count)
		return E_BOUNDS;
	*value = self->items[index];
	(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

static HRESULT WINAPI merged_size(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct merged_vector *)iface)->count;
	return S_OK;
}

static HRESULT WINAPI merged_get_view(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, void **value)
{
	(void)iface;
	if (value)
		*value = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_index_of(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, resource1 *element,
	UINT32 *index, boolean *value)
{
	struct merged_vector *self = (struct merged_vector *)iface;
	if (!index || !value)
		return E_POINTER;
	*value = FALSE;
	*index = 0;
	/* Collection identity is IUnknown identity, as in the children vector. */
	IUnknown *unknown = NULL;
	if (!element || FAILED(((IInspectable *)element)->lpVtbl->QueryInterface((IInspectable *)element, &IID_IUnknown,
		(void **)&unknown)))
		return S_OK;
	for (UINT32 position = 0; position < self->count; ++position) {
		IUnknown *other = NULL;
		if (FAILED(((IInspectable *)self->items[position])->lpVtbl->QueryInterface((IInspectable *)self->items[position],
			&IID_IUnknown, (void **)&other)))
			continue;
		const int same = other == unknown;
		other->lpVtbl->Release(other);
		if (same) {
			*index = position;
			*value = TRUE;
			break;
		}
	}
	unknown->lpVtbl->Release(unknown);
	return S_OK;
}

static HRESULT WINAPI merged_set_at(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 index,
	resource1 *value)
{
	(void)iface;
	(void)index;
	(void)value;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_insert_at(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 index,
	resource1 *value)
{
	(void)iface;
	(void)index;
	(void)value;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_remove_at(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 index)
{
	(void)iface;
	(void)index;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_append(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, resource1 *value)
{
	struct merged_vector *self = (struct merged_vector *)iface;
	if (!value)
		return E_POINTER;
	if (self->count == self->capacity) {
		const UINT32 capacity = self->capacity ? self->capacity * 2 : 4;
		resource1 **items = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)capacity * sizeof *items);
		if (!items)
			return E_OUTOFMEMORY;
		if (self->items) {
			for (UINT32 index = 0; index < self->count; ++index)
				items[index] = self->items[index];
			FREE(self->items);
		}
		self->items = items;
		self->capacity = capacity;
	}
	self->items[self->count] = value;
	value->lpVtbl->AddRef(value);
	++self->count;
	if (trace_framework_resources()) {
		char note[192];
		wsprintfA(note, "merged append vector=%08lx%08lx item=%08lx%08lx count=%u\r\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
			(unsigned long)((uintptr_t)value >> 32), (unsigned long)(uintptr_t)value, self->count);
		raven_trace_resource_note(note);
	}
	return S_OK;
}

static HRESULT WINAPI merged_remove_at_end(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface)
{
	(void)iface;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_clear(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface)
{
	struct merged_vector *self = (struct merged_vector *)iface;
	for (UINT32 index = 0; index < self->count; ++index)
		if (self->items[index])
			self->items[index]->lpVtbl->Release(self->items[index]);
	self->count = 0;
	return S_OK;
}

static HRESULT WINAPI merged_get_many(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 start_index,
	UINT32 items_size, resource1 **items, UINT32 *value)
{
	(void)iface;
	(void)start_index;
	(void)items_size;
	(void)items;
	if (value)
		*value = 0;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI merged_replace_all(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *iface, UINT32 count,
	resource1 **items)
{
	(void)iface;
	(void)count;
	(void)items;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static const __FIVector_1_Windows__CUI__CXaml__CResourceDictionaryVtbl merged_table = {
	.QueryInterface = merged_query,
	.AddRef = merged_addref,
	.Release = merged_vector_release,
	.GetIids = merged_iids,
	.GetRuntimeClassName = merged_name,
	.GetTrustLevel = merged_trust,
	.GetAt = merged_get_at,
	.get_Size = merged_size,
	.GetView = merged_get_view,
	.IndexOf = merged_index_of,
	.SetAt = merged_set_at,
	.InsertAt = merged_insert_at,
	.RemoveAt = merged_remove_at,
	.Append = merged_append,
	.RemoveAtEnd = merged_remove_at_end,
	.Clear = merged_clear,
	.GetMany = merged_get_many,
	.ReplaceAll = merged_replace_all,
};

static struct merged_vector *create_merged(void)
{
	struct merged_vector *vector = ALLOC(sizeof *vector);
	if (!vector)
		return NULL;
	vector->lpVtbl = &merged_table;
	vector->refs = 1;
	return vector;
}

/* One COM identity: the resource and map parts answer for the whole object. */

static HRESULT dictionary_query_any(struct dictionary *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable)) {
		*out = self->outer ? (void *)&self->inner : (void *)&self->resource;
		dictionary_addref(self);
		return S_OK;
	} else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary))
		*out = &self->resource;
	else if (equal_iid(iid, &IID___FIMap_2_IInspectable_IInspectable))
		*out = &self->map;
	else if (!self->outer && equal_iid(iid, &IID_IWeakReferenceSource))
		*out = &self->weak;
	else return E_NOINTERFACE;
	if (self->outer) IInspectable_AddRef(self->outer);
	else dictionary_addref(self);
	return S_OK;
}

static HRESULT WINAPI inner_query(IInspectable *iface, REFIID iid, void **out) { return dictionary_query_any(((struct inner_part *)iface)->owner, iid, out); }
static ULONG WINAPI inner_addref(IInspectable *iface) { return dictionary_addref(((struct inner_part *)iface)->owner); }
static ULONG WINAPI inner_release(IInspectable *iface) { return dictionary_release(((struct inner_part *)iface)->owner); }
static HRESULT WINAPI inner_iids(IInspectable *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI inner_name(IInspectable *iface, HSTRING *name) { (void)iface; return make_name(class_name, name); }
static HRESULT WINAPI inner_trust(IInspectable *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static const IInspectableVtbl inner_table = {inner_query,inner_addref,inner_release,inner_iids,inner_name,inner_trust};

static struct dictionary *create_dictionary(void)
{
	struct dictionary *dictionary = ALLOC(sizeof *dictionary);
	if (!dictionary)
		return NULL;
	dictionary->resource.lpVtbl = &resource_table;
	dictionary->resource.owner = dictionary;
	dictionary->map.lpVtbl = &map_table;
	dictionary->map.owner = dictionary;
	dictionary->map.store = &dictionary->store;
	dictionary->theme.lpVtbl = &theme_table;
	dictionary->theme.owner = dictionary;
	dictionary->theme.store = &dictionary->themes;
	dictionary->inner.lpVtbl = &inner_table;
	dictionary->inner.owner = dictionary;
	dictionary->refs = 1;
	raven_weak_source_init(&dictionary->weak, dictionary, &dictionary->refs, (raven_weak_query_fn)dictionary_query_any);
	dictionary->merged = create_merged();
	if (!dictionary->merged) {
		raven_weak_source_disconnect(&dictionary->weak);
		FREE(dictionary);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return dictionary;
}

/* The factory, reached by name through the catalog like every class of the component. */

struct dictionary_factory;
struct composable_factory_part { const raven_resource_dictionary_factory_vtbl *lpVtbl; struct dictionary_factory *owner; };
struct dictionary_factory {
	const IActivationFactoryVtbl *lpVtbl;
	LONG refs;
	struct composable_factory_part composable;
};
static struct dictionary_factory factory_instance;

static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	struct dictionary_factory *self = (struct dictionary_factory *)iface;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (self == &factory_instance && equal_iid(iid, &IID_raven_resource_dictionary_factory))
		*out = &self->composable;
	else if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory))
		*out = self;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

static ULONG WINAPI factory_addref(IActivationFactory *iface)
{
	return (ULONG)InterlockedIncrement(&((struct dictionary_factory *)iface)->refs);
}

static ULONG WINAPI factory_release(IActivationFactory *iface)
{
	return (ULONG)InterlockedDecrement(&((struct dictionary_factory *)iface)->refs);
}

static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{
	(void)iface;
	return make_name(class_name, name);
}

static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
	struct dictionary *dictionary;
	(void)iface;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!(dictionary = create_dictionary()))
		return E_OUTOFMEMORY;
	*out = (IInspectable *)&dictionary->resource;
	return S_OK;
}

static const IActivationFactoryVtbl factory_table = {
	.QueryInterface = factory_query,
	.AddRef = factory_addref,
	.Release = factory_release,
	.GetIids = factory_iids,
	.GetRuntimeClassName = factory_name,
	.GetTrustLevel = factory_trust,
	.ActivateInstance = factory_activate,
};

static HRESULT WINAPI composable_query(raven_resource_dictionary_factory *iface, REFIID iid, void **out) { return factory_query((IActivationFactory *)((struct composable_factory_part *)iface)->owner, iid, out); }
static ULONG WINAPI composable_addref(raven_resource_dictionary_factory *iface) { return factory_addref((IActivationFactory *)((struct composable_factory_part *)iface)->owner); }
static ULONG WINAPI composable_release(raven_resource_dictionary_factory *iface) { return factory_release((IActivationFactory *)((struct composable_factory_part *)iface)->owner); }
static HRESULT WINAPI composable_iids(raven_resource_dictionary_factory *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count,iids); }
static HRESULT WINAPI composable_name(raven_resource_dictionary_factory *iface, HSTRING *name) { return factory_name((IActivationFactory *)((struct composable_factory_part *)iface)->owner,name); }
static HRESULT WINAPI composable_trust(raven_resource_dictionary_factory *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI composable_create(raven_resource_dictionary_factory *iface, IInspectable *outer, IInspectable **inner, resource1 **out)
{
	(void)iface;
	if (!out || (outer && !inner)) return E_POINTER;
	*out = NULL;
	if (inner) *inner = NULL;
	struct dictionary *dictionary = create_dictionary();
	if (!dictionary) return E_OUTOFMEMORY;
	dictionary->outer = outer;
	if (outer) { *inner = (IInspectable *)&dictionary->inner; IInspectable_AddRef(outer); }
	*out = (resource1 *)&dictionary->resource;
	return S_OK;
}
static const raven_resource_dictionary_factory_vtbl composable_table = {composable_query,composable_addref,composable_release,composable_iids,composable_name,composable_trust,composable_create};
static struct dictionary_factory factory_instance = {&factory_table, 1, {&composable_table, &factory_instance}};

/* The WinUI controls dictionary activates under its own runtime class name: the factory reports the Microsoft.UI name and
 * every instance it builds carries the name override, while the plumbing (queries, references, trust) is the base factory's. */

static HRESULT WINAPI factory_name_controls(IActivationFactory *iface, HSTRING *name)
{
	(void)iface;
	return make_name(controls_resources_name, name);
}

static HRESULT WINAPI factory_activate_controls(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	return raven_xaml_dictionary_create_controls_resources(out);
}

static const IActivationFactoryVtbl controls_factory_table = {
	.QueryInterface = factory_query,
	.AddRef = factory_addref,
	.Release = factory_release,
	.GetIids = factory_iids,
	.GetRuntimeClassName = factory_name_controls,
	.GetTrustLevel = factory_trust,
	.ActivateInstance = factory_activate_controls,
};

static struct dictionary_factory controls_factory_instance = {&controls_factory_table, 1, {&composable_table, &controls_factory_instance}};

HRESULT raven_dictionary_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text;
	if (!out)
		return E_POINTER;
	*out = NULL;
	text = WindowsGetStringRawBuffer(name, &length);
	if (length == ARRAYSIZE(class_name) - 1 &&
		CompareStringOrdinal(text, (int)length, class_name, -1, FALSE) == CSTR_EQUAL) {
		InterlockedIncrement(&factory_instance.refs);
		*out = (IActivationFactory *)&factory_instance;
		return S_OK;
	}
	if (length == ARRAYSIZE(controls_resources_name) - 1 &&
		CompareStringOrdinal(text, (int)length, controls_resources_name, -1, FALSE) == CSTR_EQUAL) {
		InterlockedIncrement(&controls_factory_instance.refs);
		*out = (IActivationFactory *)&controls_factory_instance;
		return S_OK;
	}
	return CLASS_E_CLASSNOTAVAILABLE;
}

/* The WinUI 2.x controls dictionary: a ResourceDictionary of the right runtime class whose default content is the WinUI
 * framework's own, which this runtime does not ship. The engine serves the class so a compiled App.xaml that merges it
 * (and the application, whose stage asks for the type by name) gets a real dictionary; the missing WinUI default
 * resources behave exactly like the missing keys they are. */
/* The WinUI framework package's theme documents: the files XamlControlsResources merges on Windows, read from the
 * framework package's own index through the host form of the ms-appx URI. A load that fails (a file the index does not
 * carry, a document the loader refuses) leaves that dictionary out of the merge — the missing keys then behave like the
 * missing keys they are, the way an absent framework package would. */
static const WCHAR framework_themes[][64] = {
	L"Microsoft.UI.Xaml/Themes/21h1_themeresources.xaml",
	L"Microsoft.UI.Xaml/Themes/21h1_generic.xaml",
};

static BOOL trace_framework_resources(void)
{
	char value[2];
	return GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", value, ARRAYSIZE(value)) != 0;
}

static void merge_framework_dictionaries(struct dictionary *dictionary, const WCHAR *package, UINT32 package_length)
{
	g_tolerant_adopt = 1;
	for (UINT32 file = 0; file < ARRAYSIZE(framework_themes); ++file) {
		static const WCHAR head[] = L"ms-appx://";
		static const WCHAR tail[] = L"/";
		WCHAR text[192];
		UINT32 at = 0;
		const UINT32 filename_length = (UINT32)lstrlenW(framework_themes[file]);
		struct dictionary *loaded = NULL;
		IInspectable *uri = NULL;
		HRESULT result;
		if (package_length + ARRAYSIZE(head) - 1 + ARRAYSIZE(tail) - 1 +
			filename_length + 1 > ARRAYSIZE(text))
			break;
		memcpy(text, head, (ARRAYSIZE(head) - 1) * sizeof(WCHAR));
		at = ARRAYSIZE(head) - 1;
		memcpy(text + at, package, (SIZE_T)package_length * sizeof(WCHAR));
		at += package_length;
		memcpy(text + at, tail, (ARRAYSIZE(tail) - 1) * sizeof(WCHAR));
		at += ARRAYSIZE(tail) - 1;
		memcpy(text + at, framework_themes[file], (filename_length) * sizeof(WCHAR));
		at += filename_length;
		text[at] = 0;
		if (!(loaded = create_dictionary())) {
			break;
		}
		result = raven_xaml_uri_create(text, at, &uri);
		if (SUCCEEDED(result)) {
			result = adopt_source(loaded, uri);
			uri->lpVtbl->Release(uri);
		}
		if (trace_framework_resources()) {
			char note[128];
			wsprintfA(note, "raven-xaml: framework theme %u load hr=0x%08lx\n", file, (unsigned long)result);
			raven_trace_resource_note(note);
		}
		if (SUCCEEDED(result)) {
			/* The framework content merges behind the dictionary itself, newest-last: its keys answer only when the
			 * adopting dictionary and the app's own do not define them, the documented lookup order. */
			if (!dictionary->merged)
				dictionary->merged = create_merged();
			if (dictionary->merged)
				dictionary->merged->lpVtbl->Append(
					(__FIVector_1_Windows__CUI__CXaml__CResourceDictionary *)dictionary->merged,
					(__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *)&loaded->resource);
			else
				result = E_OUTOFMEMORY;
		}
		dictionary_release(loaded);
		if (FAILED(result)) {
			g_tolerant_adopt = 0;
			break;
		}
	}
	g_tolerant_adopt = 0;
}

HRESULT raven_xaml_dictionary_create_controls_resources(IInspectable **out)
{
	struct dictionary *dictionary;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!(dictionary = create_dictionary()))
		return E_OUTOFMEMORY;
	dictionary->name_override = controls_resources_name;
	/* The framework package's index registers with the manifest's dependencies; whichever dependency is the WinUI
	 * framework carries the theme documents this dictionary merges. Without the package the dictionary stays empty. */
	for (UINT32 index = 0; ; ++index) {
		const WCHAR *name = NULL, *publisher = NULL, *min_version = NULL;
		WCHAR path[MAX_PATH];
		HRESULT result = raven_xaml_package_dependency(index, &name, &publisher, &min_version);
		UINT32 length;
		if (result != S_OK)
			break;
		if (!name || !(length = (UINT32)lstrlenW(name)))
			continue;
		result = raven_xaml_package_dependency_path(index, path, MAX_PATH);
		if (result != S_OK) {
			if (trace_framework_resources()) {
				char note[128];
				wsprintfA(note, "raven-xaml: framework dependency %u path hr=0x%08lx\n", index, (unsigned long)result);
				OutputDebugStringA(note);
			}
			continue;
		}
		result = raven_pri_open_map(name, length, path);
		if (trace_framework_resources()) {
			char note[128];
			wsprintfA(note, "raven-xaml: framework dependency %u map hr=0x%08lx\n", index, (unsigned long)result);
			raven_trace_resource_note(note);
		}
		if (result != S_OK)
			continue;
		if (length > ARRAYSIZE(L"Microsoft.UI.Xaml.") - 1 &&
			CompareStringOrdinal(name, (int)(ARRAYSIZE(L"Microsoft.UI.Xaml.") - 1), L"Microsoft.UI.Xaml.", -1, TRUE) == CSTR_EQUAL)
			merge_framework_dictionaries(dictionary, name, length);
	}
	*out = (IInspectable *)&dictionary->resource;
	return S_OK;
}
