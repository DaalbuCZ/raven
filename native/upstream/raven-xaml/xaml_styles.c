/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven XAML component: the Windows.UI.Xaml.Style class with the Setter and SetterBaseCollection it owns.
 *
 * A Style is the object a resource dictionary hands out and an element's Style property takes: it carries the TargetType
 * TypeName, the BasedOn reference and the Setters collection, and answers IStyle, whose members the winmd orders as
 * IsSealed, Setters, TargetType, BasedOn and Seal. The Setters collection is the SetterBaseCollection class, whose default
 * interface is the parameterized IVector`1<SetterBase> and whose ISetterBaseCollection part carries IsSealed — the same
 * part-struct shape the ResourceDictionary uses for its map. A Setter answers ISetter (its default), ISetter2 and
 * ISetterBase; the object is one COM identity and every part answers for the others.
 *
 * DependencyProperty is implemented in this file: IDependencyPropertyStatics.Register stores the registration metadata
 * and hands out immutable IDependencyProperty objects (the real single-member interface plus the engine-internal
 * raven_dependency_property_interop metadata readers), and ISetter.put_Property takes one — the DP's registered name
 * becomes the stored (property-name string, value IInspectable) pair, so a DP setter applies through the same pair store
 * the name-string setters use. RegisterAttached records the same metadata; Frame stores local attached values, while
 * GetMetadata remains unimplemented. The class is statics-only and its factory's ActivateInstance faults. The
 * Value property is real: put_Value takes the value as an IInspectable and get_Value hands it back, so a Setter created
 * through the factory already round-trips its value.
 *
 * PropertyMetadata is implemented here too, because it is the metadata type Register takes: the real activatable class
 * with both constructors (IPropertyMetadataFactory), the four PropertyMetadata.Create statics
 * (IPropertyMetadataStatics), IPropertyMetadata's DefaultValue/CreateDefaultValueCallback readings, and the held
 * property-changed callback, which has no public getter. Frame invokes a registered callback when a local value changes.
 * Register reads a metadata default through the real get_DefaultValue
 * and, for the engine's factory-backed metadata, through the internal create-default-value reader. A registration with a
 * foreign IPropertyMetadata still reads only the real ABI.
 *
 * What applies: an element's put_Style (xaml_elements.c) runs the style's setters against the element's OWN storage
 * through raven_style_apply below — the BasedOn chain's setters first, the style's own after, so the derived style's
 * value for a property the base also set lands last and wins. The walk guards a BasedOn cycle with a depth cap: a chain
 * deeper than RAVEN_STYLE_CHAIN_MAX stops answering instead of hanging. A setter whose property the element stores but
 * whose value is of the wrong kind (a number where a colour is wanted) fails the put with E_INVALIDARG before anything
 * lands; a property the element has no storage for is skipped, because without DependencyProperty the engine cannot tell
 * a name it does not store from one it will.
 *
 * What still does not: ControlTemplate application and the template stage, the attached-property stage, per-object
 * GetMetadata, TargetType checking (a DP's owner is recorded but the application matches the registered NAME only), style
 * merging — the engine re-applies the chain at put time instead
 * of building a merged setter list, and a Setter appended to an already-applied style does not re-apply (put_Style is
 * the application point; raven_style_add_setter only re-renders). The TargetType is stored and round-tripped but not
 * checked against the element the style is put on.
 *
 * The interface declarations come from Windows.UI.Xaml.winmd by scripts/generate-winrt-header.py into
 * windows_ui_xaml_style.h; the TargetType slots use the real TypeName struct mingw declares and the IVector`1<SetterBase>
 * instantiation is the hand derivation the header documents. Members the engine does not implement yet answer E_NOTIMPL,
 * and every stub keeps the exact signature of its slot so a call never depends on an argument count the metadata did not
 * give. */
#define INITGUID
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include <string.h>
#include <stddef.h>
#include <windows.ui.xaml.interop.h>
#include "windows_ui_xaml_style.h"
#include "windows_ui_xaml_dictionary.h" /* the boxed string __FIReference_1_HSTRING; mingw precomputes no instantiation */
#include "windows_ui_xaml_elements.h" /* the CITextBlock and CIButton IIDs the default attach dispatches on */
#include "xaml_styles.h"

#define ALLOC(size) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define FREE(block) HeapFree(GetProcessHeap(), 0, (block))

typedef __FIVector_1_Windows__CUI__CXaml__CSetterBase setter_vector1;
typedef __FIVector_1_Windows__CUI__CXaml__CSetterBaseVtbl setter_vector1_vtbl;

static const WCHAR style_class[] = L"Windows.UI.Xaml.Style";
static const WCHAR setter_class[] = L"Windows.UI.Xaml.Setter";
static const WCHAR setter_base_collection_class[] = L"Windows.UI.Xaml.SetterBaseCollection";
static const WCHAR vector_class_name[] =
	L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.SetterBase>";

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

static int same_text(const WCHAR *text, UINT32 length, const WCHAR *name)
{
	return text && CompareStringOrdinal(text, (int)length, name, -1, FALSE) == CSTR_EQUAL;
}

/* The stored name: an HSTRING slot replaced in place, the way the element classes store theirs. */
static void store_name(HSTRING *slot, const WCHAR *text, UINT32 length)
{
	if (*slot) {
		WindowsDeleteString(*slot);
		*slot = NULL;
	}
	if (text && length)
		WindowsCreateString(text, length, slot);
}

#define STUB1(iface, name) static HRESULT WINAPI name(iface *This, uint64_t a1) \
	{ (void)This; if (a1) *(void **)(uintptr_t)a1 = NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
#define STUB1_SET(iface, name) static HRESULT WINAPI name(iface *This, uint64_t a1) \
	{ (void)This; (void)a1; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }

/* The DependencyProperty.
 *
 * Windows.UI.Xaml.DependencyProperty is a statics-only class (the real runtimeclass carries no activatable attribute): the
 * objects come only from IDependencyPropertyStatics.Register, which the real vtable orders as get_UnsetValue, Register,
 * RegisterAttached. The real class surface is exactly ONE interface, IDependencyProperty, with exactly ONE member,
 * GetMetadata — the Name, TypeName and OwnerType readings the projections offer are NOT in the ABI, so the engine's
 * metadata readers sit on the internal raven_dependency_property_interop part (xaml_styles.h) the object answers next to
 * the real interface, and the TypeName readings hand the registered property and owner types back as the struct, the
 * Style's TargetType convention, rather than through IReference<TypeName>: that box's IID needs the TypeName struct's
 * metadata GUID in its signature and no source available to the engine carries the GUID (the mingw and SDK headers declare
 * the struct with none; no winmd is in tree), so the box could not be the real one.
 *
 * What is real: registration stores the name, the property and owner TypeNames as they arrived and the default value the
 * IPropertyMetadata carried (read through its real get_DefaultValue), answers duplicates with E_INVALIDARG as the real
 * contract does, and hands the registered name to the Setter that takes the property — a DP setter applies through the
 * same (name, value) pair store the name-string setters use.
 *
 * What still does not: GetMetadata answers E_NOTIMPL at its exact signature — per-object metadata means an IPropertyMetadata
 * the engine does not expose per-type metadata; local dependency-property storage is implemented on Frame only. A DP's owner is recorded but NOT checked at application (the name drives the setter, TargetType
 * checking stays unimplemented), so a Button-owned DP set on a text block applies to the name the same way. */

static const WCHAR dependency_property_class[] = L"Windows.UI.Xaml.DependencyProperty";

struct dp_object {
	const __x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyVtbl *lpVtbl;
	struct { const struct raven_dependency_property_interop_vtbl *lpVtbl; } interop; /* the part the QI hands out */
	LONG refs;
	/* The registration as it arrived: the name the pair store addresses the property by, the property and owner
	 * TypeNames (the name string duplicated, the kind as registered) and the default value the metadata carried. The
	 * object is immutable after creation. */
	HSTRING name;
	HSTRING type_name;
	INT32 type_kind;
	HSTRING owner_name;
	INT32 owner_kind;
	IInspectable *default_value;
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *changed;
};

static ULONG dp_addref_any(struct dp_object *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG dp_release_any(struct dp_object *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name)
			WindowsDeleteString(self->name);
		if (self->type_name)
			WindowsDeleteString(self->type_name);
		if (self->owner_name)
			WindowsDeleteString(self->owner_name);
		if (self->default_value)
			self->default_value->lpVtbl->Release(self->default_value);
		if (self->changed)
			self->changed->lpVtbl->Release(self->changed);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT dp_query_any(struct dp_object *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CIDependencyProperty))
		*out = self;
	else if (equal_iid(iid, &raven_dependency_property_interop_iid))
		*out = &self->interop;
	else
		return E_NOINTERFACE;
	dp_addref_any(self);
	return S_OK;
}

/* The default part is the object itself; the interop part answers for it as one COM object. */
static HRESULT WINAPI dp_interop_query(struct raven_dependency_property_interop *This, REFIID iid, void **out)
{
	return dp_query_any((struct dp_object *)((char *)This - offsetof(struct dp_object, interop)), iid, out);
}

static ULONG WINAPI dp_interop_addref(struct raven_dependency_property_interop *This)
{
	return dp_addref_any((struct dp_object *)((char *)This - offsetof(struct dp_object, interop)));
}

static ULONG WINAPI dp_interop_release(struct raven_dependency_property_interop *This)
{
	return dp_release_any((struct dp_object *)((char *)This - offsetof(struct dp_object, interop)));
}

static HRESULT WINAPI dp_query(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This, REFIID iid, void **out)
{
	return dp_query_any((struct dp_object *)This, iid, out);
}

static ULONG WINAPI dp_addref(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This)
{
	return dp_addref_any((struct dp_object *)This);
}

static ULONG WINAPI dp_release(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This)
{
	return dp_release_any((struct dp_object *)This);
}

static HRESULT WINAPI dp_iids(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This, ULONG *count, IID **iids)
{
	(void)This;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI dp_name(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(dependency_property_class, (UINT32)lstrlenW(dependency_property_class), name);
}

static HRESULT WINAPI dp_trust(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

/* GetMetadata: the real member, unanswered — a per-object metadata query needs the live property system this engine does
 * not have (see the section comment). */
static HRESULT WINAPI dp_get_metadata(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *This,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName type, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **result)
{
	(void)This;
	(void)type;
	if (result)
		*result = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static const __x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyVtbl dp_property_table = {
	.QueryInterface = dp_query,
	.AddRef = dp_addref,
	.Release = dp_release,
	.GetIids = dp_iids,
	.GetRuntimeClassName = dp_name,
	.GetTrustLevel = dp_trust,
	.GetMetadata = dp_get_metadata,
};

static HRESULT WINAPI dp_interop_name(struct raven_dependency_property_interop *This, HSTRING *name)
{
	struct dp_object *self = (struct dp_object *)((char *)This - offsetof(struct dp_object, interop));
	if (!name)
		return E_POINTER;
	*name = NULL;
	return WindowsDuplicateString(self->name, name);
}

/* The registered TypeName handed back as the struct: a duplicate of the stored name and the kind as registered, the way
 * the style's get_TargetType does. */
static HRESULT WINAPI dp_interop_type(struct raven_dependency_property_interop *This,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName *value)
{
	struct dp_object *self = (struct dp_object *)((char *)This - offsetof(struct dp_object, interop));
	if (!value)
		return E_POINTER;
	value->Name = NULL;
	if (self->type_name)
		WindowsDuplicateString(self->type_name, &value->Name);
	value->Kind = (__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeKind)self->type_kind;
	return S_OK;
}

static HRESULT WINAPI dp_interop_owner(struct raven_dependency_property_interop *This,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName *value)
{
	struct dp_object *self = (struct dp_object *)((char *)This - offsetof(struct dp_object, interop));
	if (!value)
		return E_POINTER;
	value->Name = NULL;
	if (self->owner_name)
		WindowsDuplicateString(self->owner_name, &value->Name);
	value->Kind = (__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeKind)self->owner_kind;
	return S_OK;
}

static HRESULT WINAPI dp_interop_default(struct raven_dependency_property_interop *This, IInspectable **value)
{
	struct dp_object *self = (struct dp_object *)((char *)This - offsetof(struct dp_object, interop));
	if (!value)
		return E_POINTER;
	*value = self->default_value;
	if (*value)
		(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

static HRESULT WINAPI dp_interop_changed(struct raven_dependency_property_interop *This,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback **value)
{
	struct dp_object *self = (struct dp_object *)((char *)This - offsetof(struct dp_object, interop));
	if (!value) return E_POINTER;
	*value = self->changed;
	if (*value) (*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

static const struct raven_dependency_property_interop_vtbl dp_interop_table = {
	dp_interop_query, dp_interop_addref, dp_interop_release,
	dp_interop_name, dp_interop_type, dp_interop_owner, dp_interop_default, dp_interop_changed,
};

/* The object behind an IInspectable reference, when it is an engine DependencyProperty: the QI reaches the one part and
 * the vtable check tells the engine's own class from a caller's implementation, the way style_of does. */
static struct dp_object *dp_of(IInspectable *object)
{
	__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *dp = NULL;
	if (!object || FAILED(object->lpVtbl->QueryInterface(object, &IID___x_ABI_CWindows_CUI_CXaml_CIDependencyProperty,
		(void **)&dp)) || !dp)
		return NULL;
	struct dp_object *self = NULL;
	if (dp->lpVtbl == &dp_property_table)
		self = (struct dp_object *)dp;
	dp->lpVtbl->Release(dp);
	return self;
}

/* The PropertyMetadata.
 *
 * Windows.UI.Xaml.PropertyMetadata is the activatable class DependencyProperty.Register takes its registration metadata
 * from. Its ABI, validated against mingw's windows.ui.xaml.h and the Windows SDK IDL as recompiled by
 * microsoft/win32metadata (generation/WinSDK/RecompiledIdlHeaders/winrt/windows.ui.xaml.idl):
 *
 *  - [composable(IPropertyMetadataFactory, public)] — IPropertyMetadataFactory (c1b81cc0-57cd-4f2f-b0a9-e1801b28f76b)
 *    is both constructor forms: CreateInstanceWithDefaultValue(defaultValue, baseInterface, innerInterface, value) for
 *    PropertyMetadata(Object) and CreateInstanceWithDefaultValueAndCallback(..., callback, ...) for
 *    PropertyMetadata(Object, PropertyChangedCallback). This is the IID WinUI 2.8's DllGetActivationFactory asks
 *    RoGetActivationFactory for, so the factory answers it.
 *  - [static(IPropertyMetadataStatics)] — 3b01077a-6e06-45e9-8b5c-af243458c062, the four PropertyMetadata.Create forms:
 *    two fixed-default and two create-default-value-factory.
 *  - [default] interface IPropertyMetadata (814ef30d-8d18-448a-8644-f2cb51e70380): get_DefaultValue and
 *    get_CreateDefaultValueCallback — exactly the two readings the class surface carries, so a metadata built one way
 *    reports NULL through the other reading.
 *  - [marshaling_behavior(agile)], [threading(both)]: the factory and every metadata answer IAgileObject. That is
 *    load-bearing for WinUI 2.8, which QIs the factory it activates for the agile marker before it uses it.
 *
 * The property-changed callback (IPropertyChangedCallback, 5a9f8a25-d142-44a4-8231-fd676724f29b) is retained at
 * registration and invoked by Frame's local-value store. Microsoft's own contract says a PropertyMetadata
 * deliberately offers no getter for the callback, so the engine-internal interop part (xaml_styles.h) carries the
 * reader the fixture uses; nothing on the real IPropertyMetadata surface is invented.
 *
 * The create-default-value callback (ICreateDefaultValueCallback, d6ecb12c-15b5-4ec8-b95c-cdd208f08153) is the lazy
 * form: it is invoked whenever a default value is actually needed. The engine invokes it through the internal
 * CreateDefaultValue reader, and at DependencyProperty.Register time it is invoked once because the engine's
 * registration store keeps one default per property — the real property system would run the factory per instance.
 * That is the one documented approximation: a factory-backed metadata registered on a property yields a shared default
 * created at registration, not a fresh per-instance value.
 *
 * What is refused rather than faked: the composable base-interface form (a non-NULL baseInterface needs COM aggregation
 * machinery the component does not have; E_NOTIMPL), a callback argument that does not answer the required delegate
 * interface (E_INVALIDARG, the discipline Register applies to metadata), a NULL create-default-value factory in the
 * factory overloads (E_INVALIDARG — there is no factory to hold), and ActivateInstance (the class has no parameterless
 * constructor; E_NOTIMPL, as the statics-only DependencyProperty factory's activation answers). */
static const WCHAR property_metadata_class[] = L"Windows.UI.Xaml.PropertyMetadata";

struct metadata_object {
	const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataVtbl *lpVtbl;
	struct { const struct raven_property_metadata_interop_vtbl *lpVtbl; } interop; /* the part the QI hands out */
	LONG refs;
	IInspectable *default_value; /* the fixed default; NULL for factory-backed metadata */
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback *default_factory; /* lazy default creator; NULL otherwise */
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *changed;
};

static ULONG metadata_addref_any(struct metadata_object *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG metadata_release_any(struct metadata_object *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->default_value)
			self->default_value->lpVtbl->Release(self->default_value);
		if (self->default_factory)
			self->default_factory->lpVtbl->Release(self->default_factory);
		if (self->changed)
			self->changed->lpVtbl->Release(self->changed);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

/* IAgileObject is answered on the object identity: the class is agile, and both held delegates and the value are the
 * caller's own agile objects. */
static HRESULT metadata_query_any(struct metadata_object *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IAgileObject) ||
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata))
		*out = self;
	else if (equal_iid(iid, &raven_property_metadata_interop_iid))
		*out = &self->interop;
	else
		return E_NOINTERFACE;
	metadata_addref_any(self);
	return S_OK;
}

static HRESULT WINAPI metadata_interop_query(struct raven_property_metadata_interop *This, REFIID iid, void **out)
{
	return metadata_query_any((struct metadata_object *)((char *)This - offsetof(struct metadata_object, interop)),
		iid, out);
}

static ULONG WINAPI metadata_interop_addref(struct raven_property_metadata_interop *This)
{
	return metadata_addref_any((struct metadata_object *)((char *)This - offsetof(struct metadata_object, interop)));
}

static ULONG WINAPI metadata_interop_release(struct raven_property_metadata_interop *This)
{
	return metadata_release_any((struct metadata_object *)((char *)This - offsetof(struct metadata_object, interop)));
}

static HRESULT WINAPI metadata_query(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This, REFIID iid, void **out)
{
	return metadata_query_any((struct metadata_object *)This, iid, out);
}

static ULONG WINAPI metadata_addref(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This)
{
	return metadata_addref_any((struct metadata_object *)This);
}

static ULONG WINAPI metadata_release(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This)
{
	return metadata_release_any((struct metadata_object *)This);
}

/* GetIids answers the one WinRT interface the class implements, the list resources.c answers for its classes: the
 * agile marker is a COM marker, not a WinRT interface, so it is not in the list. */
static HRESULT WINAPI metadata_iids(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This, ULONG *count, IID **iids)
{
	IID *list;
	(void)This;
	if (!count || !iids)
		return E_POINTER;
	*count = 0;
	*iids = NULL;
	list = (IID *)HeapAlloc(GetProcessHeap(), 0, sizeof *list);
	if (!list)
		return E_OUTOFMEMORY;
	list[0] = IID___x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata;
	*count = 1;
	*iids = list;
	return S_OK;
}

static HRESULT WINAPI metadata_name(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(property_metadata_class, (UINT32)lstrlenW(property_metadata_class), name);
}

static HRESULT WINAPI metadata_trust(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

static HRESULT WINAPI metadata_get_default(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This, IInspectable **value)
{
	struct metadata_object *self = (struct metadata_object *)This;
	if (!value)
		return E_POINTER;
	*value = self->default_value;
	if (*value)
		(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

/* The real reading: a value-backed metadata answers NULL here, a factory-backed one answers the delegate it holds. */
static HRESULT WINAPI metadata_get_factory(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *This,
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback **value)
{
	struct metadata_object *self = (struct metadata_object *)This;
	if (!value)
		return E_POINTER;
	*value = self->default_factory;
	if (*value)
		(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataVtbl metadata_table = {
	.QueryInterface = metadata_query,
	.AddRef = metadata_addref,
	.Release = metadata_release,
	.GetIids = metadata_iids,
	.GetRuntimeClassName = metadata_name,
	.GetTrustLevel = metadata_trust,
	.get_DefaultValue = metadata_get_default,
	.get_CreateDefaultValueCallback = metadata_get_factory,
};

static HRESULT WINAPI metadata_interop_changed(struct raven_property_metadata_interop *This,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback **value)
{
	struct metadata_object *self = (struct metadata_object *)((char *)This - offsetof(struct metadata_object, interop));
	if (!value)
		return E_POINTER;
	*value = self->changed;
	if (*value)
		(*value)->lpVtbl->AddRef(*value);
	return S_OK;
}

/* What the real property system does with the metadata: hand back the fixed default, or ask the held factory for a
 * value. A metadata with neither answers a null value, the way DefaultValue does. */
static HRESULT WINAPI metadata_interop_create_default(struct raven_property_metadata_interop *This, IInspectable **value)
{
	struct metadata_object *self = (struct metadata_object *)((char *)This - offsetof(struct metadata_object, interop));
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (self->default_value) {
		self->default_value->lpVtbl->AddRef(self->default_value);
		*value = self->default_value;
		return S_OK;
	}
	if (self->default_factory)
		return self->default_factory->lpVtbl->Invoke(self->default_factory, value);
	return S_OK;
}

static const struct raven_property_metadata_interop_vtbl metadata_interop_table = {
	metadata_interop_query, metadata_interop_addref, metadata_interop_release,
	metadata_interop_changed, metadata_interop_create_default,
};

/* The one construction path: the two factory constructors and the four statics all land here, so the validation and the
 * ownership rules have a single statement. A non-NULL callback is taken only when it answers its real delegate
 * interface — anything else is refused E_INVALIDARG, the same way Register refuses a metadata that is not
 * IPropertyMetadata. The QI's own reference becomes the object's stored reference, so each held delegate is owned
 * exactly once and released exactly once. */
static HRESULT metadata_create(IInspectable *default_value,
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback *default_factory,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *changed_callback,
	IInspectable *base_interface, IInspectable **inner_interface,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **out)
{
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback *factory = NULL;
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *changed = NULL;
	struct metadata_object *self;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (inner_interface)
		*inner_interface = NULL;
	/* The composable base form needs COM aggregation the component does not implement; refusing it is honest, while
	 * ignoring the argument would silently drop the caller's base object. */
	if (base_interface)
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	if (default_factory) {
		if (default_factory->lpVtbl->QueryInterface(default_factory,
			&IID___x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback, (void **)&factory) != S_OK || !factory)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:586\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (changed_callback) {
		if (changed_callback->lpVtbl->QueryInterface(changed_callback,
			&IID___x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback, (void **)&changed) != S_OK || !changed) {
			if (factory)
				factory->lpVtbl->Release(factory);
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:593\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		}
	}
	self = ALLOC(sizeof *self);
	if (!self) {
		if (factory)
			factory->lpVtbl->Release(factory);
		if (changed)
			changed->lpVtbl->Release(changed);
		return E_OUTOFMEMORY;
	}
	self->lpVtbl = &metadata_table;
	self->interop.lpVtbl = &metadata_interop_table;
	self->refs = 1;
	if (default_value) {
		default_value->lpVtbl->AddRef(default_value);
		self->default_value = default_value;
	}
	self->default_factory = factory;
	self->changed = changed;
	InterlockedIncrement(&raven_xaml_objects);
	*out = (__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *)self;
	return S_OK;
}

/* The default a DependencyProperty registration stores. The metadata's real DefaultValue is the fixed value; the
 * engine's own factory-backed metadata carries none there, so the engine asks its internal CreateDefaultValue reader,
 * which invokes the create-default-value callback. Foreign metadata is read through the real ABI only: an
 * implementation that reports a null DefaultValue contributes no default, because the engine cannot know what its
 * factory would return. The caller owns the returned reference. */
static HRESULT metadata_registration_default(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *metadata, IInspectable **out)
{
	IInspectable *value = NULL;
	HRESULT result = metadata->lpVtbl->get_DefaultValue(metadata, &value);
	if (FAILED(result))
		return result;
	if (!value) {
		raven_property_metadata_interop *interop = NULL;
		if (metadata->lpVtbl->QueryInterface(metadata, &raven_property_metadata_interop_iid,
			(void **)&interop) == S_OK && interop) {
			result = interop->lpVtbl->CreateDefaultValue(interop, &value);
			interop->lpVtbl->Release(interop);
			if (FAILED(result))
				return result;
		}
	}
	*out = value;
	return S_OK;
}

/* The registration store: the (owner, name) pairs registered in this process, for the duplicate contract. The objects
 * live for the component's lifetime — a registered property is engine state the way the authored defaults are — so the
 * store holds each DP's own reference and nothing tears it down. */
static struct dp_object **dp_registry;
static UINT32 dp_registry_count, dp_registry_capacity;

static struct dp_object *dp_create(const WCHAR *name, UINT32 name_length, const WCHAR *type, UINT32 type_length,
	INT32 type_kind, const WCHAR *owner, UINT32 owner_length, INT32 owner_kind, IInspectable *default_value)
{
	struct dp_object *self = ALLOC(sizeof *self);
	if (!self)
		return NULL;
	self->lpVtbl = &dp_property_table;
	self->interop.lpVtbl = &dp_interop_table;
	self->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	if (WindowsCreateString(name, name_length, &self->name) != S_OK ||
		WindowsCreateString(type, type_length, &self->type_name) != S_OK ||
		WindowsCreateString(owner, owner_length, &self->owner_name) != S_OK) {
		dp_release_any(self);
		return NULL;
	}
	self->type_kind = type_kind;
	self->owner_kind = owner_kind;
	if (default_value) {
		default_value->lpVtbl->AddRef(default_value);
		self->default_value = default_value;
	}
	return self;
}

static HRESULT dp_register(HSTRING name, __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName property_type,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName owner_type, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *metadata,
	__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **out)
{
	UINT32 name_length = 0, type_length = 0, owner_length = 0;
	const WCHAR *name_text = WindowsGetStringRawBuffer(name, &name_length);
	const WCHAR *type_text = property_type.Name ? WindowsGetStringRawBuffer(property_type.Name, &type_length) : NULL;
	const WCHAR *owner_text = owner_type.Name ? WindowsGetStringRawBuffer(owner_type.Name, &owner_length) : NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	/* The duplicate contract needs an owner: a registration without the owner name or the property name cannot be told
	 * apart from another, so it is not accepted. */
	if (!name_text || !name_length || !type_text || !type_length || !owner_text || !owner_length)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:688\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	for (UINT32 index = 0; index < dp_registry_count; ++index) {
		struct dp_object *registered = dp_registry[index];
		UINT32 length = 0;
		const WCHAR *text = WindowsGetStringRawBuffer(registered->name, &length);
		if (length != name_length ||
			CompareStringOrdinal(text, (int)length, name_text, (int)name_length, FALSE) != CSTR_EQUAL)
			continue;
		text = WindowsGetStringRawBuffer(registered->owner_name, &length);
		if (length == owner_length &&
			CompareStringOrdinal(text, (int)length, owner_text, (int)owner_length, FALSE) == CSTR_EQUAL) {
			OutputDebugStringA("raven-xaml: duplicate style entry\n");
			{ RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
		}
	}
	/* The default value comes from the metadata's real DefaultValue, or — for the engine's own factory-backed
	 * PropertyMetadata — from its create-default-value callback (see metadata_registration_default); metadata that does
	 * not answer IPropertyMetadata is not PropertyMetadata and is refused rather than silently defaulted. */
	IInspectable *default_value = NULL;
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *changed = NULL;
	if (metadata) {
		if (metadata->lpVtbl->QueryInterface(metadata, &IID___x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata,
			(void **)&metadata) != S_OK)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:708\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		HRESULT result = metadata_registration_default(metadata, &default_value);
		if (SUCCEEDED(result)) {
			raven_property_metadata_interop *interop = NULL;
			if (metadata->lpVtbl->QueryInterface(metadata, &raven_property_metadata_interop_iid, (void **)&interop) == S_OK && interop) {
				result = interop->lpVtbl->get_PropertyChangedCallback(interop, &changed);
				interop->lpVtbl->Release(interop);
			}
		}
		metadata->lpVtbl->Release(metadata);
		if (FAILED(result)) {
			if (default_value)
				default_value->lpVtbl->Release(default_value);
			if (changed) changed->lpVtbl->Release(changed);
			return result;
		}
	}
	struct dp_object *self = dp_create(name_text, name_length, type_text, type_length,
		(INT32)property_type.Kind, owner_text, owner_length, (INT32)owner_type.Kind, default_value);
	if (default_value)
		default_value->lpVtbl->Release(default_value);
	if (!self) {
		if (changed) changed->lpVtbl->Release(changed);
		return E_OUTOFMEMORY;
	}
	self->changed = changed;
	if (dp_registry_count == dp_registry_capacity) {
		const UINT32 capacity = dp_registry_capacity ? dp_registry_capacity * 2 : 4;
		struct dp_object **entries = ALLOC((size_t)capacity * sizeof *entries);
		if (!entries) {
			dp_release_any(self);
			return E_OUTOFMEMORY;
		}
		if (dp_registry) {
			for (UINT32 index = 0; index < dp_registry_count; ++index)
				entries[index] = dp_registry[index];
			FREE(dp_registry);
		}
		dp_registry = entries;
		dp_registry_capacity = capacity;
	}
	dp_registry[dp_registry_count++] = self;
	/* Registrations remain discoverable after a caller releases its property. */
	dp_addref_any(self);
	*out = (__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *)self;
	return S_OK;
}

/* The UnsetValue sentinel: one object per process, identity-stable across the get_UnsetValue calls, so a value compared
 * by COM identity against it means "no value" the way the real sentinel does. The real sentinel's runtime class is
 * internal to the XAML framework and the public metadata does not name it; the engine's answers the class its statics
 * own. */
static const WCHAR unset_class[] = L"Windows.UI.Xaml.DependencyProperty";
static LONG dp_unset_refs;

static HRESULT WINAPI dp_unset_query(IInspectable *This, REFIID iid, void **out)
{
	(void)This;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&dp_unset_refs);
	*out = This;
	return S_OK;
}

static ULONG WINAPI dp_unset_addref(IInspectable *This)
{
	(void)This;
	return (ULONG)InterlockedIncrement(&dp_unset_refs);
}

static ULONG WINAPI dp_unset_release(IInspectable *This)
{
	(void)This;
	return (ULONG)InterlockedDecrement(&dp_unset_refs);
}

static HRESULT WINAPI dp_unset_iids(IInspectable *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI dp_unset_trust(IInspectable *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }

static HRESULT WINAPI dp_unset_class_name(IInspectable *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(unset_class, (UINT32)lstrlenW(unset_class), name);
}

static const IInspectableVtbl dp_unset_table = {
	dp_unset_query, dp_unset_addref, dp_unset_release, dp_unset_iids, dp_unset_class_name, dp_unset_trust,
};

static struct { const IInspectableVtbl *lpVtbl; } dp_unset_instance = {&dp_unset_table};

HRESULT raven_dependency_unset_value(IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = (IInspectable *)&dp_unset_instance;
	dp_unset_addref(*value);
	return S_OK;
}

/* DependencyPropertyChangedEventArgs uses the WinRT IInspectable prefix followed by Property, OldValue, NewValue. */
static const IID property_changed_args_iid = {0x81212c2b, 0x24d0, 0x4957, {0xab, 0xc3, 0x22, 0x44, 0x70, 0xa9, 0x3a, 0x4e}};
struct property_changed_args;
struct property_changed_args_vtbl {
	HRESULT (WINAPI *QueryInterface)(struct property_changed_args *, REFIID, void **);
	ULONG (WINAPI *AddRef)(struct property_changed_args *);
	ULONG (WINAPI *Release)(struct property_changed_args *);
	HRESULT (WINAPI *GetIids)(struct property_changed_args *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(struct property_changed_args *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(struct property_changed_args *, TrustLevel *);
	HRESULT (WINAPI *get_Property)(struct property_changed_args *, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **);
	HRESULT (WINAPI *get_OldValue)(struct property_changed_args *, IInspectable **);
	HRESULT (WINAPI *get_NewValue)(struct property_changed_args *, IInspectable **);
};
struct property_changed_args {
	const struct property_changed_args_vtbl *lpVtbl;
	LONG refs;
	__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *property;
	IInspectable *old_value, *new_value;
};
static ULONG WINAPI changed_args_addref(struct property_changed_args *self) { return (ULONG)InterlockedIncrement(&self->refs); }
static ULONG WINAPI changed_args_release(struct property_changed_args *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		self->property->lpVtbl->Release(self->property);
		if (self->old_value) self->old_value->lpVtbl->Release(self->old_value);
		if (self->new_value) self->new_value->lpVtbl->Release(self->new_value);
		FREE(self);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI changed_args_query(struct property_changed_args *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) && !equal_iid(iid, &property_changed_args_iid)) return E_NOINTERFACE;
	*out = self; changed_args_addref(self); return S_OK;
}
static HRESULT WINAPI changed_args_iids(struct property_changed_args *self, ULONG *count, IID **iids)
{ (void)self; return inspectable_iids(count, iids); }
static HRESULT WINAPI changed_args_name(struct property_changed_args *self, HSTRING *name)
{ static const WCHAR text[] = L"Windows.UI.Xaml.DependencyPropertyChangedEventArgs"; (void)self; return WindowsCreateString(text, ARRAYSIZE(text) - 1, name); }
static HRESULT WINAPI changed_args_trust(struct property_changed_args *self, TrustLevel *level)
{ (void)self; return inspectable_trust(level); }
static HRESULT WINAPI changed_args_property(struct property_changed_args *self, __x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **value)
{ if (!value) return E_POINTER; *value = self->property; self->property->lpVtbl->AddRef(self->property); return S_OK; }
static HRESULT WINAPI changed_args_old(struct property_changed_args *self, IInspectable **value)
{ if (!value) return E_POINTER; *value = self->old_value; if (*value) (*value)->lpVtbl->AddRef(*value); return S_OK; }
static HRESULT WINAPI changed_args_new(struct property_changed_args *self, IInspectable **value)
{ if (!value) return E_POINTER; *value = self->new_value; if (*value) (*value)->lpVtbl->AddRef(*value); return S_OK; }
static const struct property_changed_args_vtbl changed_args_table = { changed_args_query, changed_args_addref, changed_args_release,
	changed_args_iids, changed_args_name, changed_args_trust, changed_args_property, changed_args_old, changed_args_new };

HRESULT raven_dependency_notify(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty *property,
	__x_ABI_CWindows_CUI_CXaml_CIDependencyObject *sender, IInspectable *old_value, IInspectable *new_value)
{
	raven_dependency_property_interop *interop = NULL;
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *callback = NULL;
	HRESULT result = property->lpVtbl->QueryInterface(property, &raven_dependency_property_interop_iid, (void **)&interop);
	if (FAILED(result)) return result;
	result = interop->lpVtbl->get_PropertyChangedCallback(interop, &callback);
	interop->lpVtbl->Release(interop);
	if (FAILED(result)) { if (callback) callback->lpVtbl->Release(callback); return result; }
	if (!callback) return S_OK;
	struct property_changed_args *args = ALLOC(sizeof *args);
	if (!args) { callback->lpVtbl->Release(callback); return E_OUTOFMEMORY; }
	args->lpVtbl = &changed_args_table; args->refs = 1; args->property = property;
	property->lpVtbl->AddRef(property);
	args->old_value = old_value; if (old_value) old_value->lpVtbl->AddRef(old_value);
	args->new_value = new_value; if (new_value) new_value->lpVtbl->AddRef(new_value);
	result = callback->lpVtbl->Invoke(callback, sender, (__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyChangedEventArgs *)args);
	changed_args_release(args); callback->lpVtbl->Release(callback);
	return result;
}

/* The statics: the factory-shaped object the activation chain hands out for the class name. DependencyProperty is a
 * statics-only class — the real runtimeclass carries no activatable attribute and no factory interface — so the object
 * carries the IActivationFactory part the activation plumbing demands (its ActivateInstance faults: there is no default
 * constructor to run) and the IDependencyPropertyStatics part the callers QI for, one COM identity like the memory
 * manager's statics. */
struct dp_factory {
	struct { const IActivationFactoryVtbl *lpVtbl; } activation;
	struct { const __x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStaticsVtbl *lpVtbl; } statics;
	LONG refs;
};

static HRESULT dp_factory_query_any(struct dp_factory *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory))
		*out = &self->activation;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics))
		*out = &self->statics;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

/* Every part answers for the factory as one COM object; the owner comes from the part's own offset, because only the
 * activation part sits at the struct's front — a part pointer cast to the factory lands its refs past the field. */
#define DP_FACTORY_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return dp_factory_query_any((struct dp_factory *)((char *)This - offsetof(struct dp_factory, part)), iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) \
	{ return (ULONG)InterlockedIncrement(&((struct dp_factory *)((char *)This - \
		offsetof(struct dp_factory, part)))->refs); } \
	static ULONG WINAPI prefix##_release(iface *This) \
	{ return (ULONG)InterlockedDecrement(&((struct dp_factory *)((char *)This - \
		offsetof(struct dp_factory, part)))->refs); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ (void)This; return inspectable_iids(count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; \
	  return WindowsCreateString(dependency_property_class, (UINT32)lstrlenW(dependency_property_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

DP_FACTORY_PART(activation, IActivationFactory, dp_activation)
DP_FACTORY_PART(statics, __x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics, dp_statics)

/* ActivateInstance: the class has no default constructor (statics-only); instances come only from Register. */
static HRESULT WINAPI dp_activation_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	if (out)
		*out = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static const IActivationFactoryVtbl dp_activation_table = {
	.QueryInterface = dp_activation_query,
	.AddRef = dp_activation_addref,
	.Release = dp_activation_release,
	.GetIids = dp_activation_iids,
	.GetRuntimeClassName = dp_activation_name,
	.GetTrustLevel = dp_activation_trust,
	.ActivateInstance = dp_activation_activate,
};

static HRESULT WINAPI dp_statics_unset(__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics *This, IInspectable **value)
{
	(void)This;
	if (!value)
		return E_POINTER;
	*value = (IInspectable *)&dp_unset_instance;
	dp_unset_addref(*value);
	return S_OK;
}

static HRESULT WINAPI dp_statics_register(__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics *This, HSTRING name,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName property_type,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName owner_type, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *metadata,
	__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **out)
{
	(void)This;
	return dp_register(name, property_type, owner_type, metadata, out);
}

/* shortcut: attached properties can be registered with their metadata, but DependencyObject attached-value storage is not yet served. */
static HRESULT WINAPI dp_statics_register_attached(__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics *This,
	HSTRING name, __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName property_type,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName owner_type, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata *metadata,
	__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **out)
{
	(void)This;
	return dp_register(name, property_type, owner_type, metadata, out);
}

static const __x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStaticsVtbl dp_statics_table = {
	.QueryInterface = dp_statics_query,
	.AddRef = dp_statics_addref,
	.Release = dp_statics_release,
	.GetIids = dp_statics_iids,
	.GetRuntimeClassName = dp_statics_name,
	.GetTrustLevel = dp_statics_trust,
	.get_UnsetValue = dp_statics_unset,
	.Register = dp_statics_register,
	.RegisterAttached = dp_statics_register_attached,
};

static struct dp_factory dp_factory_instance = {
	{&dp_activation_table}, {&dp_statics_table}, 1,
};

HRESULT raven_dependency_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text;
	if (!out)
		return E_POINTER;
	*out = NULL;
	text = WindowsGetStringRawBuffer(name, &length);
	if (!same_text(text, length, dependency_property_class))
		return CLASS_E_CLASSNOTAVAILABLE;
	InterlockedIncrement(&dp_factory_instance.refs);
	*out = (IActivationFactory *)&dp_factory_instance.activation;
	return S_OK;
}

__declspec(dllexport) HRESULT raven_xaml_dependency_statics(
	__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics **out)
{
	if (!out)
		return E_POINTER;
	*out = (__x_ABI_CWindows_CUI_CXaml_CIDependencyPropertyStatics *)&dp_factory_instance.statics;
	dp_statics_addref(*out);
	return S_OK;
}

/* The DependencyProperty.UnsetValue singleton, AddRef'd: a dependency read with no stored value and no metadata
 * default answers this marker — the real runtime's GetValue never returns a null reference, and the application's
 * generated getters unbox the read directly (a null derefs, the traced TitleBarControl c0000005). */
__declspec(dllexport) HRESULT raven_xaml_dependency_unset_value(IInspectable **out)
{
	return dp_statics_unset((void *)&dp_factory_instance.statics, out);
}

/* The PropertyMetadata factory singleton: one COM identity carrying the IActivationFactory part the activation plumbing
 * demands, the composable factory interface the constructors live on, and the statics interface. The agile marker is
 * answered on the same identity — the class is agile, and WinUI 2.8 QIs the factory it activates for IAgileObject
 * before it uses it. */
struct metadata_factory {
	struct { const IActivationFactoryVtbl *lpVtbl; } activation;
	struct { const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactoryVtbl *lpVtbl; } factory;
	struct { const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStaticsVtbl *lpVtbl; } statics;
	LONG refs;
};

static HRESULT metadata_factory_query_any(struct metadata_factory *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory) ||
		equal_iid(iid, &IID_IAgileObject))
		*out = &self->activation;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactory))
		*out = &self->factory;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics))
		*out = &self->statics;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

/* The same one-COM-object rule as the DependencyProperty and Setter factories: the owner comes from the part's own
 * offset, only the activation part sits at the struct's front. */
#define METADATA_FACTORY_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return metadata_factory_query_any((struct metadata_factory *)((char *)This - \
		offsetof(struct metadata_factory, part)), iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) \
	{ return (ULONG)InterlockedIncrement(&((struct metadata_factory *)((char *)This - \
		offsetof(struct metadata_factory, part)))->refs); } \
	static ULONG WINAPI prefix##_release(iface *This) \
	{ return (ULONG)InterlockedDecrement(&((struct metadata_factory *)((char *)This - \
		offsetof(struct metadata_factory, part)))->refs); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ (void)This; return inspectable_iids(count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; \
	  return WindowsCreateString(property_metadata_class, (UINT32)lstrlenW(property_metadata_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

METADATA_FACTORY_PART(activation, IActivationFactory, metadata_activation)
METADATA_FACTORY_PART(factory, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactory, metadata_pf)
METADATA_FACTORY_PART(statics, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics, metadata_ps)

/* The class has no parameterless constructor — its two constructors are the factory methods below — so
 * ActivateInstance has nothing to run, the DependencyProperty statics factory's answer. */
static HRESULT WINAPI metadata_activation_activate(IActivationFactory *This, IInspectable **out)
{
	(void)This;
	if (out)
		*out = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static const IActivationFactoryVtbl metadata_activation_table = {
	.QueryInterface = metadata_activation_query,
	.AddRef = metadata_activation_addref,
	.Release = metadata_activation_release,
	.GetIids = metadata_activation_iids,
	.GetRuntimeClassName = metadata_activation_name,
	.GetTrustLevel = metadata_activation_trust,
	.ActivateInstance = metadata_activation_activate,
};

/* PropertyMetadata(Object). */
static HRESULT WINAPI metadata_factory_default(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactory *This,
	IInspectable *default_value, IInspectable *base_interface, IInspectable **inner_interface,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **value)
{
	(void)This;
	return metadata_create(default_value, NULL, NULL, base_interface, inner_interface, value);
}

/* PropertyMetadata(Object, PropertyChangedCallback). */
static HRESULT WINAPI metadata_factory_default_callback(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactory *This,
	IInspectable *default_value, __x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *property_changed_callback,
	IInspectable *base_interface, IInspectable **inner_interface,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **value)
{
	(void)This;
	return metadata_create(default_value, NULL, property_changed_callback, base_interface, inner_interface, value);
}

static const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataFactoryVtbl metadata_factory_table = {
	.QueryInterface = metadata_pf_query,
	.AddRef = metadata_pf_addref,
	.Release = metadata_pf_release,
	.GetIids = metadata_pf_iids,
	.GetRuntimeClassName = metadata_pf_name,
	.GetTrustLevel = metadata_pf_trust,
	.CreateInstanceWithDefaultValue = metadata_factory_default,
	.CreateInstanceWithDefaultValueAndCallback = metadata_factory_default_callback,
};

/* The statics: PropertyMetadata.Create(Object), Create(Object, PropertyChangedCallback),
 * Create(CreateDefaultValueCallback) and Create(CreateDefaultValueCallback, PropertyChangedCallback). A factory form
 * without a factory has nothing to hold and is refused; a callback that is not the real delegate is refused by
 * metadata_create. */
static HRESULT WINAPI metadata_statics_default(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics *This,
	IInspectable *default_value, __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **result)
{
	(void)This;
	return metadata_create(default_value, NULL, NULL, NULL, NULL, result);
}

static HRESULT WINAPI metadata_statics_default_callback(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics *This,
	IInspectable *default_value, __x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *property_changed_callback,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **result)
{
	(void)This;
	return metadata_create(default_value, NULL, property_changed_callback, NULL, NULL, result);
}

static HRESULT WINAPI metadata_statics_factory(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics *This,
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback *create_default_value_callback,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **result)
{
	(void)This;
	if (!result)
		return E_POINTER;
	*result = NULL;
	if (!create_default_value_callback)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1064\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	return metadata_create(NULL, create_default_value_callback, NULL, NULL, NULL, result);
}

static HRESULT WINAPI metadata_statics_factory_callback(__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStatics *This,
	__x_ABI_CWindows_CUI_CXaml_CICreateDefaultValueCallback *create_default_value_callback,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyChangedCallback *property_changed_callback,
	__x_ABI_CWindows_CUI_CXaml_CIPropertyMetadata **result)
{
	(void)This;
	if (!result)
		return E_POINTER;
	*result = NULL;
	if (!create_default_value_callback)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1078\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	return metadata_create(NULL, create_default_value_callback, property_changed_callback, NULL, NULL, result);
}

static const __x_ABI_CWindows_CUI_CXaml_CIPropertyMetadataStaticsVtbl metadata_statics_table = {
	.QueryInterface = metadata_ps_query,
	.AddRef = metadata_ps_addref,
	.Release = metadata_ps_release,
	.GetIids = metadata_ps_iids,
	.GetRuntimeClassName = metadata_ps_name,
	.GetTrustLevel = metadata_ps_trust,
	.CreateWithDefaultValue = metadata_statics_default,
	.CreateWithDefaultValueAndCallback = metadata_statics_default_callback,
	.CreateWithFactory = metadata_statics_factory,
	.CreateWithFactoryAndCallback = metadata_statics_factory_callback,
};

static struct metadata_factory metadata_factory_instance = {
	{&metadata_activation_table}, {&metadata_factory_table}, {&metadata_statics_table}, 1,
};

HRESULT raven_property_metadata_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text;
	if (!out)
		return E_POINTER;
	*out = NULL;
	text = WindowsGetStringRawBuffer(name, &length);
	if (!same_text(text, length, property_metadata_class))
		return CLASS_E_CLASSNOTAVAILABLE;
	InterlockedIncrement(&metadata_factory_instance.refs);
	*out = (IActivationFactory *)&metadata_factory_instance.activation;
	return S_OK;
}

/* The Setter */

struct setter_object;

struct setter2_part { const __x_ABI_CWindows_CUI_CXaml_CISetter2Vtbl *lpVtbl; struct setter_object *owner; };
struct setterbase_part { const __x_ABI_CWindows_CUI_CXaml_CISetterBaseVtbl *lpVtbl; struct setter_object *owner; };

struct setter_object {
	const __x_ABI_CWindows_CUI_CXaml_CISetterVtbl *lpVtbl;
	struct setter2_part setter2;
	struct setterbase_part base;
	LONG refs;
	BOOL sealed;
	/* The property NAME the engine addresses the setter by — either the name raven_style_add_setter stored directly or
	 * the name the DependencyProperty in `dp` was registered under, which put_Property copies here, so the put_Style
	 * application walks a DP setter through the very same (name, value) pair store and needs no second path. */
	HSTRING property;
	struct dp_object *dp;
	IInspectable *value;
};

static ULONG setter_addref_any(struct setter_object *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG setter_release_any(struct setter_object *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->property)
			WindowsDeleteString(self->property);
		if (self->dp)
			dp_release_any(self->dp);
		if (self->value)
			self->value->lpVtbl->Release(self->value);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT setter_query_any(struct setter_object *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CISetter))
		*out = self;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CISetter2))
		*out = &self->setter2;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CISetterBase))
		*out = &self->base;
	else
		return E_NOINTERFACE;
	setter_addref_any(self);
	return S_OK;
}

/* Every part of the setter answers as one COM object: the QI, the refs and the class name live on the owner, the way the
 * element and dictionary parts do. The default part is the object itself. */
#define SETTER_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return setter_query_any(((struct part *)This)->owner, iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) { return setter_addref_any(((struct part *)This)->owner); } \
	static ULONG WINAPI prefix##_release(iface *This) { return setter_release_any(((struct part *)This)->owner); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ (void)This; return inspectable_iids(count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; return WindowsCreateString(setter_class, (UINT32)lstrlenW(setter_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

SETTER_PART(setter2_part, __x_ABI_CWindows_CUI_CXaml_CISetter2, setter2p)
SETTER_PART(setterbase_part, __x_ABI_CWindows_CUI_CXaml_CISetterBase, setterbasep)

static HRESULT WINAPI setter_query(__x_ABI_CWindows_CUI_CXaml_CISetter *This, REFIID iid, void **out)
{
	return setter_query_any((struct setter_object *)This, iid, out);
}
static ULONG WINAPI setter_addref(__x_ABI_CWindows_CUI_CXaml_CISetter *This)
{
	return setter_addref_any((struct setter_object *)This);
}
static ULONG WINAPI setter_release(__x_ABI_CWindows_CUI_CXaml_CISetter *This)
{
	return setter_release_any((struct setter_object *)This);
}

static HRESULT WINAPI setter_iids(__x_ABI_CWindows_CUI_CXaml_CISetter *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI setter_name(__x_ABI_CWindows_CUI_CXaml_CISetter *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(setter_class, (UINT32)lstrlenW(setter_class), name);
}

static HRESULT WINAPI setter_trust(__x_ABI_CWindows_CUI_CXaml_CISetter *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

/* Property takes the DependencyProperty the setter is addressed by. The engine's own DP is required — a foreign
 * IDependencyProperty implementation carries no registration the engine could read a property name from — and taking it
 * copies the DP's registered name into the stored pair, where the application reads it. The DP reference is owned. A NULL
 * put clears the DP but leaves the name it contributed: the engine re-applies on put and does not revert, so the pair the
 * application walks stays what the last put made it, the put_Style convention. */
static HRESULT WINAPI setter_property(__x_ABI_CWindows_CUI_CXaml_CISetter *This, uint64_t out)
{
	struct setter_object *self = (struct setter_object *)This;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->dp;
	if (self->dp)
		dp_addref_any(self->dp);
	return S_OK;
}

static HRESULT WINAPI setter_put_property(__x_ABI_CWindows_CUI_CXaml_CISetter *This, uint64_t value)
{
	struct setter_object *self = (struct setter_object *)This;
	IInspectable *candidate = (IInspectable *)(uintptr_t)value;
	struct dp_object *dp = candidate ? dp_of(candidate) : NULL;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1246\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (candidate && !dp)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1248\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (dp) {
		UINT32 length = 0;
		const WCHAR *name = WindowsGetStringRawBuffer(dp->name, &length);
		HSTRING stored = NULL;
		if (WindowsCreateString(name, length, &stored) != S_OK)
			return E_OUTOFMEMORY;
		if (self->property)
			WindowsDeleteString(self->property);
		self->property = stored;
		dp_addref_any(dp);
	}
	if (self->dp)
		dp_release_any(self->dp);
	self->dp = dp;
	raven_render_changed();
	return S_OK;
}

static HRESULT WINAPI setter_value(__x_ABI_CWindows_CUI_CXaml_CISetter *iface, uint64_t out)
{
	struct setter_object *self = (struct setter_object *)iface;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->value;
	if (self->value)
		self->value->lpVtbl->AddRef(self->value);
	return S_OK;
}

static HRESULT WINAPI setter_put_value(__x_ABI_CWindows_CUI_CXaml_CISetter *iface, uint64_t value)
{
	struct setter_object *self = (struct setter_object *)iface;
	IInspectable *object = (IInspectable *)(uintptr_t)value;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1283\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (object)
		object->lpVtbl->AddRef(object);
	if (self->value)
		self->value->lpVtbl->Release(self->value);
	self->value = object;
	raven_render_changed();
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CISetterVtbl setter_table = {
	.QueryInterface = setter_query,
	.AddRef = setter_addref,
	.Release = setter_release,
	.GetIids = setter_iids,
	.GetRuntimeClassName = setter_name,
	.GetTrustLevel = setter_trust,
	.get_Property = setter_property,
	.put_Property = setter_put_property,
	.get_Value = setter_value,
	.put_Value = setter_put_value,
};

/* ISetter2.Target selects a named element; the target stage wires it. */
STUB1(__x_ABI_CWindows_CUI_CXaml_CISetter2, setter2_target)
STUB1_SET(__x_ABI_CWindows_CUI_CXaml_CISetter2, setter2_put_target)

static const __x_ABI_CWindows_CUI_CXaml_CISetter2Vtbl setter2_table = {
	.QueryInterface = setter2p_query,
	.AddRef = setter2p_addref,
	.Release = setter2p_release,
	.GetIids = setter2p_iids,
	.GetRuntimeClassName = setter2p_name,
	.GetTrustLevel = setter2p_trust,
	.get_Target = setter2_target,
	.put_Target = setter2_put_target,
};

static HRESULT WINAPI setterbase_is_sealed(__x_ABI_CWindows_CUI_CXaml_CISetterBase *iface, boolean *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct setter_object *)iface)->sealed;
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CISetterBaseVtbl setterbase_table = {
	.QueryInterface = setterbasep_query,
	.AddRef = setterbasep_addref,
	.Release = setterbasep_release,
	.GetIids = setterbasep_iids,
	.GetRuntimeClassName = setterbasep_name,
	.GetTrustLevel = setterbasep_trust,
	.get_IsSealed = setterbase_is_sealed,
};

static struct setter_object *create_setter(const WCHAR *property, UINT32 length, IInspectable *value)
{
	struct setter_object *setter = ALLOC(sizeof *setter);
	if (!setter)
		return NULL;
	setter->lpVtbl = &setter_table;
	setter->setter2.lpVtbl = &setter2_table;
	setter->setter2.owner = setter;
	setter->base.lpVtbl = &setterbase_table;
	setter->base.owner = setter;
	setter->refs = 1;
	if (property && length)
		WindowsCreateString(property, length, &setter->property);
	if (value) {
		value->lpVtbl->AddRef(value);
		setter->value = value;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return setter;
}

/* The SetterBaseCollection: the collection IStyle.Setters hands out. Its default interface is the parameterized
 * IVector`1<SetterBase>, and the ISetterBaseCollection part carries IsSealed; the same subset the children vector
 * implements is real, and the slots the engine does not need yet answer E_NOTIMPL at their exact signatures. */

struct setters_vector;

struct collection_part { const __x_ABI_CWindows_CUI_CXaml_CISetterBaseCollectionVtbl *lpVtbl; struct setters_vector *owner; };

struct setters_vector {
	const setter_vector1_vtbl *lpVtbl;
	struct collection_part collection;
	LONG refs;
	/* Sealed with the style: the real collection faults mutation once the style sealed, and so does this. */
	BOOL sealed;
	struct setter_object **items;
	UINT32 count, capacity;
};

static ULONG vector_addref_any(struct setters_vector *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG vector_release_any(struct setters_vector *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		for (UINT32 index = 0; index < self->count; ++index)
			if (self->items[index])
				setter_release_any(self->items[index]);
		if (self->items)
			FREE(self->items);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT vector_query_any(struct setters_vector *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID___FIVector_1_Windows__CUI__CXaml__CSetterBase))
		*out = self;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CISetterBaseCollection))
		*out = &self->collection;
	else
		return E_NOINTERFACE;
	vector_addref_any(self);
	return S_OK;
}

/* The default part is the object itself; the ISetterBaseCollection part answers for it as one COM object. */
#define COLLECTION_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return vector_query_any(((struct part *)This)->owner, iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) { return vector_addref_any(((struct part *)This)->owner); } \
	static ULONG WINAPI prefix##_release(iface *This) { return vector_release_any(((struct part *)This)->owner); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ (void)This; return inspectable_iids(count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; return WindowsCreateString(setter_base_collection_class, (UINT32)lstrlenW(setter_base_collection_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

COLLECTION_PART(collection_part, __x_ABI_CWindows_CUI_CXaml_CISetterBaseCollection, collectionp)

static HRESULT WINAPI vector_query(setter_vector1 *This, REFIID iid, void **out)
{
	return vector_query_any((struct setters_vector *)This, iid, out);
}
static ULONG WINAPI vector_addref(setter_vector1 *This)
{
	return vector_addref_any((struct setters_vector *)This);
}
static ULONG WINAPI vector_release(setter_vector1 *This)
{
	return vector_release_any((struct setters_vector *)This);
}

static HRESULT WINAPI vector_iids(setter_vector1 *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI vector_name(setter_vector1 *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(vector_class_name, (UINT32)lstrlenW(vector_class_name), name);
}

static HRESULT WINAPI vector_trust(setter_vector1 *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI vector_get_at(setter_vector1 *iface, UINT32 index, __x_ABI_CWindows_CUI_CXaml_CISetterBase **value)
{
	struct setters_vector *self = (struct setters_vector *)iface;
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (index >= self->count)
		return E_BOUNDS;
	*value = (__x_ABI_CWindows_CUI_CXaml_CISetterBase *)self->items[index];
	setter_addref_any(self->items[index]);
	return S_OK;
}

static HRESULT WINAPI vector_size(setter_vector1 *iface, UINT32 *value)
{
	struct setters_vector *self = (struct setters_vector *)iface;
	if (!value)
		return E_POINTER;
	*value = self->count;
	return S_OK;
}

static HRESULT WINAPI vector_index_of(setter_vector1 *iface, __x_ABI_CWindows_CUI_CXaml_CISetterBase *element,
	UINT32 *index, boolean *value)
{
	struct setters_vector *self = (struct setters_vector *)iface;
	if (!index || !value)
		return E_POINTER;
	*value = FALSE;
	*index = 0;
	/* Collection identity is IUnknown identity: two references to one setter can arrive through different interfaces. */
	IUnknown *unknown = NULL;
	if (!element || FAILED(((IUnknown *)element)->lpVtbl->QueryInterface((IUnknown *)element, &IID_IUnknown,
		(void **)&unknown)))
		return S_OK;
	for (UINT32 position = 0; position < self->count; ++position) {
		IUnknown *other = NULL;
		if (FAILED(((IUnknown *)self->items[position])->lpVtbl->QueryInterface((IUnknown *)self->items[position],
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

static HRESULT WINAPI vector_append(setter_vector1 *iface, __x_ABI_CWindows_CUI_CXaml_CISetterBase *value)
{
	struct setters_vector *self = (struct setters_vector *)iface;
	if (!value)
		return E_POINTER;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1520\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (self->count == self->capacity) {
		const UINT32 capacity = self->capacity ? self->capacity * 2 : 4;
		struct setter_object **items = ALLOC((size_t)capacity * sizeof *items);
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
	self->items[self->count] = (struct setter_object *)value;
	setter_addref_any((struct setter_object *)value);
	++self->count;
	return S_OK;
}

static HRESULT WINAPI vector_clear(setter_vector1 *iface)
{
	struct setters_vector *self = (struct setters_vector *)iface;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1544\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	for (UINT32 index = 0; index < self->count; ++index)
		if (self->items[index])
			setter_release_any(self->items[index]);
	self->count = 0;
	return S_OK;
}

STUB1(setter_vector1, vector_get_view)
static HRESULT WINAPI vector_set_at(setter_vector1 *iface, UINT32 index, __x_ABI_CWindows_CUI_CXaml_CISetterBase *value)
{ (void)iface; (void)index; (void)value; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI vector_insert_at(setter_vector1 *iface, UINT32 index, __x_ABI_CWindows_CUI_CXaml_CISetterBase *value)
{ (void)iface; (void)index; (void)value; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI vector_remove_at(setter_vector1 *iface, UINT32 index)
{ (void)iface; (void)index; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI vector_remove_at_end(setter_vector1 *iface)
{ (void)iface; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
static HRESULT WINAPI vector_get_many(setter_vector1 *iface, UINT32 start_index, UINT32 items_size,
	__x_ABI_CWindows_CUI_CXaml_CISetterBase **items, UINT32 *value)
{
	(void)iface; (void)start_index; (void)items_size; (void)items;
	if (value)
		*value = 0;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
static HRESULT WINAPI vector_replace_all(setter_vector1 *iface, UINT32 count, __x_ABI_CWindows_CUI_CXaml_CISetterBase **items)
{ (void)iface; (void)count; (void)items; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }

static const setter_vector1_vtbl vector_table = {
	.QueryInterface = vector_query,
	.AddRef = vector_addref,
	.Release = vector_release,
	.GetIids = vector_iids,
	.GetRuntimeClassName = vector_name,
	.GetTrustLevel = vector_trust,
	.GetAt = vector_get_at,
	.get_Size = vector_size,
	.GetView = vector_get_view,
	.IndexOf = vector_index_of,
	.SetAt = vector_set_at,
	.InsertAt = vector_insert_at,
	.RemoveAt = vector_remove_at,
	.Append = vector_append,
	.RemoveAtEnd = vector_remove_at_end,
	.Clear = vector_clear,
	.GetMany = vector_get_many,
	.ReplaceAll = vector_replace_all,
};

static HRESULT WINAPI collection_is_sealed(__x_ABI_CWindows_CUI_CXaml_CISetterBaseCollection *iface, boolean *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct collection_part *)iface)->owner->sealed;
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CISetterBaseCollectionVtbl collection_table = {
	.QueryInterface = collectionp_query,
	.AddRef = collectionp_addref,
	.Release = collectionp_release,
	.GetIids = collectionp_iids,
	.GetRuntimeClassName = collectionp_name,
	.GetTrustLevel = collectionp_trust,
	.get_IsSealed = collection_is_sealed,
};

static struct setters_vector *create_setters_vector(void)
{
	struct setters_vector *vector = ALLOC(sizeof *vector);
	if (!vector)
		return NULL;
	vector->lpVtbl = &vector_table;
	vector->collection.lpVtbl = &collection_table;
	vector->collection.owner = vector;
	vector->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	return vector;
}

/* Seal walks the collection: the real Seal seals the style and every setter it owns. */
static void setters_seal(struct setters_vector *vector)
{
	vector->sealed = TRUE;
	for (UINT32 index = 0; index < vector->count; ++index)
		if (vector->items[index])
			vector->items[index]->sealed = TRUE;
}

/* The Style */

struct style_object {
	const __x_ABI_CWindows_CUI_CXaml_CIStyleVtbl *lpVtbl;
	LONG refs;
	BOOL sealed;
	/* The TargetType the interop struct carried: the name string when the struct carried one, and the kind as it
	 * arrived, so the getter hands both back the way the setter stored them. */
	HSTRING target_type;
	INT32 target_kind;
	IInspectable *based_on;
	struct setters_vector *setters;
};

static ULONG WINAPI style_addref(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface)
{
	return (ULONG)InterlockedIncrement(&((struct style_object *)iface)->refs);
}

static ULONG WINAPI style_release(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface)
{
	struct style_object *self = (struct style_object *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->target_type)
			WindowsDeleteString(self->target_type);
		if (self->based_on)
			self->based_on->lpVtbl->Release(self->based_on);
		if (self->setters)
			vector_release_any(self->setters);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI style_query(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle))
		return E_NOINTERFACE;
	style_addref(iface);
	*out = iface;
	return S_OK;
}

static HRESULT WINAPI style_iids(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI style_name(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(style_class, (UINT32)lstrlenW(style_class), name);
}

static HRESULT WINAPI style_trust(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI style_is_sealed(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, boolean *value)
{
	if (!value)
		return E_POINTER;
	*value = ((struct style_object *)iface)->sealed;
	return S_OK;
}

static HRESULT WINAPI style_get_setters(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, uint64_t out)
{
	struct style_object *self = (struct style_object *)iface;
	if (!out)
		return E_POINTER;
	InterlockedIncrement(&self->setters->refs);
	*(void **)(uintptr_t)out = self->setters;
	return S_OK;
}

static HRESULT WINAPI style_get_target_type(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName *value)
{
	struct style_object *self = (struct style_object *)iface;
	if (!value)
		return E_POINTER;
	value->Name = NULL;
	if (self->target_type)
		WindowsDuplicateString(self->target_type, &value->Name);
	value->Kind = (__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeKind)self->target_kind;
	return S_OK;
}

static HRESULT WINAPI style_put_target_type(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface,
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName value)
{
	struct style_object *self = (struct style_object *)iface;
	UINT32 length = 0;
	const WCHAR *text = NULL;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1740\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	/* The name is stored when the struct carries one; a nameless struct resets the TargetType, so an empty TypeName
	 * hands back from get_TargetType. */
	if (value.Name)
		text = WindowsGetStringRawBuffer(value.Name, &length);
	store_name(&self->target_type, text, length);
	self->target_kind = (INT32)value.Kind;
	return S_OK;
}

/* The loader's compiled type reference: SetValueTypeConvertedResolvedType carries a type instead of a constant, and the
 * one property the engine has that takes a type is the Style's TargetType. The compiled type resolves to the authored
 * short name, so a Style built from XAML carries the same TargetType a hand-written one does. Any other property answers
 * S_FALSE and the loader refuses the document rather than dropping the value. */
HRESULT raven_xaml_element_set_type(IInspectable *object, const WCHAR *name, UINT32 length, const WCHAR *type_name,
	UINT32 type_length)
{
	static const WCHAR target_type_property[] = L"TargetType";
	__x_ABI_CWindows_CUI_CXaml_CIStyle *style = NULL;
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName type;
	if (!object)
		return E_POINTER;
	if (length != ARRAYSIZE(target_type_property) - 1 ||
		CompareStringOrdinal(name, (int)length, target_type_property, -1, FALSE) != CSTR_EQUAL)
		return S_FALSE;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle, (void **)&style)) || !style)
		return S_FALSE;
	type.Name = NULL;
	type.Kind = TypeKind_Metadata;
	if (type_name && type_length)
		WindowsCreateString(type_name, type_length, &type.Name);
	const HRESULT result = style->lpVtbl->put_TargetType(style, type);
	if (type.Name)
		WindowsDeleteString(type.Name);
	style->lpVtbl->Release(style);
	return result;
}

static HRESULT WINAPI style_get_based_on(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, uint64_t out)
{
	struct style_object *self = (struct style_object *)iface;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->based_on;
	if (self->based_on)
		self->based_on->lpVtbl->AddRef(self->based_on);
	return S_OK;
}

static HRESULT WINAPI style_put_based_on(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface, uint64_t value)
{
	struct style_object *self = (struct style_object *)iface;
	IInspectable *based_on = (IInspectable *)(uintptr_t)value;
	if (self->sealed)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1794\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (based_on)
		based_on->lpVtbl->AddRef(based_on);
	if (self->based_on)
		self->based_on->lpVtbl->Release(self->based_on);
	self->based_on = based_on;
	return S_OK;
}

static HRESULT WINAPI style_seal(__x_ABI_CWindows_CUI_CXaml_CIStyle *iface)
{
	struct style_object *self = (struct style_object *)iface;
	self->sealed = TRUE;
	setters_seal(self->setters);
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CIStyleVtbl style_table = {
	.QueryInterface = style_query,
	.AddRef = style_addref,
	.Release = style_release,
	.GetIids = style_iids,
	.GetRuntimeClassName = style_name,
	.GetTrustLevel = style_trust,
	.get_IsSealed = style_is_sealed,
	.get_Setters = style_get_setters,
	.get_TargetType = style_get_target_type,
	.put_TargetType = style_put_target_type,
	.get_BasedOn = style_get_based_on,
	.put_BasedOn = style_put_based_on,
	.Seal = style_seal,
};

static struct style_object *create_style(void)
{
	struct style_object *style = ALLOC(sizeof *style);
	if (!style)
		return NULL;
	style->lpVtbl = &style_table;
	style->refs = 1;
	style->setters = create_setters_vector();
	if (!style->setters) {
		FREE(style);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return style;
}

/* The factory: the activation entry the catalog reaches, answering IActivationFactory and IStyleFactory from one object.
 * Style is not composable, so CreateInstance only takes a null base interface. */

struct style_factory {
	const IActivationFactoryVtbl *lpVtbl;
	const __x_ABI_CWindows_CUI_CXaml_CIStyleFactoryVtbl *style;
	LONG refs;
};

static HRESULT factory_query_any(struct style_factory *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory))
		*out = &self->lpVtbl;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIStyleFactory))
		*out = &self->style;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

static ULONG factory_addref_any(struct style_factory *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG factory_release_any(struct style_factory *self)
{
	return (ULONG)InterlockedDecrement(&self->refs);
}

static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	return factory_query_any((struct style_factory *)iface, iid, out);
}

static ULONG WINAPI factory_addref(IActivationFactory *iface)
{
	return factory_addref_any((struct style_factory *)iface);
}

static ULONG WINAPI factory_release(IActivationFactory *iface)
{
	return factory_release_any((struct style_factory *)iface);
}

static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(style_class, (UINT32)lstrlenW(style_class), name);
}

static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	struct style_object *style;
	if (!out)
		return E_POINTER;
	*out = NULL;
	style = create_style();
	if (!style)
		return E_OUTOFMEMORY;
	*out = (IInspectable *)style;
	return S_OK;
}

static const IActivationFactoryVtbl activation_table = {
	.QueryInterface = factory_query,
	.AddRef = factory_addref,
	.Release = factory_release,
	.GetIids = factory_iids,
	.GetRuntimeClassName = factory_name,
	.GetTrustLevel = factory_trust,
	.ActivateInstance = factory_activate,
};

static HRESULT WINAPI factory_create(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface, uint64_t base_interface,
	uint64_t out)
{
	(void)iface;
	if (!out)
		return E_POINTER;
	if (base_interface)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:1943\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	return factory_activate(NULL, (IInspectable **)(uintptr_t)out);
}

/* The IStyleFactory projection of the same factory object; every slot answers for both parts. */
static HRESULT WINAPI style_factory_query(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface, REFIID iid, void **out)
{
	return factory_query_any((struct style_factory *)iface, iid, out);
}
static ULONG WINAPI style_factory_addref(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface)
{
	return factory_addref_any((struct style_factory *)iface);
}
static ULONG WINAPI style_factory_release(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface)
{
	return factory_release_any((struct style_factory *)iface);
}
static HRESULT WINAPI style_factory_iids(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}
static HRESULT WINAPI style_factory_name(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(style_class, (UINT32)lstrlenW(style_class), name);
}
static HRESULT WINAPI style_factory_trust(__x_ABI_CWindows_CUI_CXaml_CIStyleFactory *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static const __x_ABI_CWindows_CUI_CXaml_CIStyleFactoryVtbl style_factory_table = {
	.QueryInterface = style_factory_query,
	.AddRef = style_factory_addref,
	.Release = style_factory_release,
	.GetIids = style_factory_iids,
	.GetRuntimeClassName = style_factory_name,
	.GetTrustLevel = style_factory_trust,
	.CreateInstance = factory_create,
};

static struct style_factory factory_instance = {&activation_table, &style_factory_table, 1};

/* The Setter factory: the real Setter runtimeclass is activatable (a default constructor and, for the parameterized form,
 * ISetterFactory.CreateInstance), so the engine answers the class name with a factory of its own. The setters it builds
 * carry no property until put_Property takes a DependencyProperty, and none of the stored pairs exist until the name
 * arrives — put_Property or raven_style_add_setter. Style's factory above stays Style-only, so each class name answers
 * with a factory of its own class name. */
struct setter_factory {
	struct { const IActivationFactoryVtbl *lpVtbl; } activation;
	struct { const __x_ABI_CWindows_CUI_CXaml_CISetterFactoryVtbl *lpVtbl; } setter;
	LONG refs;
};

static HRESULT setter_factory_query_any(struct setter_factory *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory))
		*out = &self->activation;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CISetterFactory))
		*out = &self->setter;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

/* The same one-COM-object rule as the style factory's parts: the owner comes from the part's own offset, only the
 * activation part sits at the struct's front. */
#define SETTER_FACTORY_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return setter_factory_query_any((struct setter_factory *)((char *)This - \
		offsetof(struct setter_factory, part)), iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) \
	{ return (ULONG)InterlockedIncrement(&((struct setter_factory *)((char *)This - \
		offsetof(struct setter_factory, part)))->refs); } \
	static ULONG WINAPI prefix##_release(iface *This) \
	{ return (ULONG)InterlockedDecrement(&((struct setter_factory *)((char *)This - \
		offsetof(struct setter_factory, part)))->refs); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ (void)This; return inspectable_iids(count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; \
	  return WindowsCreateString(setter_class, (UINT32)lstrlenW(setter_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

SETTER_FACTORY_PART(activation, IActivationFactory, setter_activation)
SETTER_FACTORY_PART(setter, __x_ABI_CWindows_CUI_CXaml_CISetterFactory, setter_sf)

static HRESULT WINAPI setter_activation_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	struct setter_object *setter;
	if (!out)
		return E_POINTER;
	*out = NULL;
	setter = create_setter(NULL, 0, NULL);
	if (!setter)
		return E_OUTOFMEMORY;
	*out = (IInspectable *)setter;
	return S_OK;
}

static const IActivationFactoryVtbl setter_activation_table = {
	.QueryInterface = setter_activation_query,
	.AddRef = setter_activation_addref,
	.Release = setter_activation_release,
	.GetIids = setter_activation_iids,
	.GetRuntimeClassName = setter_activation_name,
	.GetTrustLevel = setter_activation_trust,
	.ActivateInstance = setter_activation_activate,
};

/* The parameterized constructor the real ISetterFactory carries: Setter(targetProperty, value). The property must be an
 * engine DependencyProperty — a foreign one carries no registration the engine could read a name from; the value may be
 * NULL, the shape an unset Value round-trips. */
static HRESULT WINAPI setter_factory_create(__x_ABI_CWindows_CUI_CXaml_CISetterFactory *iface, uint64_t property,
	uint64_t value, uint64_t out)
{
	struct setter_object *setter;
	HRESULT result;
	(void)iface;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = NULL;
	setter = create_setter(NULL, 0, NULL);
	if (!setter)
		return E_OUTOFMEMORY;
	result = setter_put_property((__x_ABI_CWindows_CUI_CXaml_CISetter *)setter, property);
	if (SUCCEEDED(result))
		result = setter_put_value((__x_ABI_CWindows_CUI_CXaml_CISetter *)setter, value);
	if (FAILED(result)) {
		setter_release_any(setter);
		return result;
	}
	*(void **)(uintptr_t)out = setter;
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CISetterFactoryVtbl setter_factory_table = {
	.QueryInterface = setter_sf_query,
	.AddRef = setter_sf_addref,
	.Release = setter_sf_release,
	.GetIids = setter_sf_iids,
	.GetRuntimeClassName = setter_sf_name,
	.GetTrustLevel = setter_sf_trust,
	.CreateInstance = setter_factory_create,
};

static struct setter_factory setter_factory_instance = {{&setter_activation_table}, {&setter_factory_table}, 1};

static HRESULT solid_brush_factory(IActivationFactory **out);

/* The Microsoft.UI.Xaml.Media.SolidColorBrush class the WinUI 2.8 dependency's metadata carries: the same
 * brush storage as the public Windows class, but the object names itself the Microsoft class. */
static const WCHAR solid_brush_class_name[] = L"Microsoft.UI.Xaml.Media.SolidColorBrush";
/* The Microsoft.UI.Xaml.Media.SolidColorBrush factory the WinUI 2.8 dependency activates for its own theme
 * resources (the traced Shapr3D run asks "Microsoft.UI.Xaml.Media.SolidColorBrush" with IActivationFactory when
 * it resolves TextFillColorPrimary): the same brush storage, but the object names itself the Microsoft class the
 * dependency's metadata carries rather than the public Windows one. */
static IActivationFactory media_solid_activation;
static LONG media_solid_factory_refs;
static HRESULT WINAPI media_solid_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	return raven_solid_brush_create(out);
}
static HRESULT WINAPI media_solid_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	(void)iface; if (!out) return E_POINTER; *out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IActivationFactory))
		*out = &media_solid_activation;
	else return E_NOINTERFACE;
	return S_OK;
}
static ULONG WINAPI media_solid_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI media_solid_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI media_solid_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI media_solid_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(L"Microsoft.UI.Xaml.Media.SolidColorBrush", (UINT32)(ARRAYSIZE(L"Microsoft.UI.Xaml.Media.SolidColorBrush") - 1), name) : E_POINTER; }
static HRESULT WINAPI media_solid_factory_trust(IActivationFactory *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static const IActivationFactoryVtbl media_solid_activation_table = {media_solid_factory_query, media_solid_factory_addref, media_solid_factory_release, media_solid_factory_iids, media_solid_factory_name, media_solid_factory_trust, media_solid_factory_activate};
static IActivationFactory media_solid_activation = {(IActivationFactoryVtbl *)&media_solid_activation_table};

HRESULT raven_style_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text;
	if (!out)
		return E_POINTER;
	*out = NULL;
	text = WindowsGetStringRawBuffer(name, &length);
	if (same_text(text, length, L"Windows.UI.Xaml.Media.SolidColorBrush"))
		return solid_brush_factory(out);
	if (same_text(text, length, solid_brush_class_name)) {
		InterlockedIncrement(&media_solid_factory_refs);
		*out = &media_solid_activation;
		return S_OK;
	}
	if (same_text(text, length, style_class)) {
		InterlockedIncrement(&factory_instance.refs);
		*out = (IActivationFactory *)&factory_instance;
		return S_OK;
	}
	if (same_text(text, length, setter_class)) {
		InterlockedIncrement(&setter_factory_instance.refs);
		*out = (IActivationFactory *)&setter_factory_instance.activation;
		return S_OK;
	}
	return CLASS_E_CLASSNOTAVAILABLE;
}

/* The engine-internal surface xaml_styles.h declares. */

/* The object behind an IInspectable reference, when it is an engine Style: the QI reaches the one part, and the vtable
 * check tells the engine's own class from a caller's implementation. */
static struct style_object *style_of(IInspectable *object)
{
	__x_ABI_CWindows_CUI_CXaml_CIStyle *style = NULL;
	if (!object || FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle,
		(void **)&style)) || !style)
		return NULL;
	struct style_object *self = NULL;
	if (style->lpVtbl == &style_table)
		self = (struct style_object *)style;
	style->lpVtbl->Release(style);
	return self;
}

__declspec(dllexport) HRESULT raven_style_add_setter(IInspectable *style, const WCHAR *property, UINT32 length,
	IInspectable *value)
{
	struct style_object *self = style_of(style);
	struct setter_object *setter;
	HRESULT result;
	if (!self)
		return S_FALSE;
	if (!property || !length)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_styles.c:2148\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	setter = create_setter(property, length, value);
	if (!setter)
		return E_OUTOFMEMORY;
	result = vector_append((setter_vector1 *)self->setters, (__x_ABI_CWindows_CUI_CXaml_CISetterBase *)setter);
	setter_release_any(setter); /* the collection owns its own reference */
	if (SUCCEEDED(result))
		raven_render_changed();
	return result;
}

__declspec(dllexport) HRESULT raven_style_setter_count(IInspectable *style, UINT32 *count)
{
	struct style_object *self = style_of(style);
	if (!count)
		return E_POINTER;
	*count = 0;
	if (!self)
		return S_FALSE;
	/* The pairs raven_style_add_setter stored are the engine setters of the collection; a SetterBase appended through
	 * the vector carries no property name the engine can read and is skipped here. */
	UINT32 pairs = 0;
	for (UINT32 index = 0; index < self->setters->count; ++index)
		if (self->setters->items[index] &&
			self->setters->items[index]->lpVtbl == &setter_table &&
			self->setters->items[index]->property)
			++pairs;
	*count = pairs;
	return S_OK;
}

__declspec(dllexport) HRESULT raven_style_setter_at(IInspectable *style, UINT32 index, const WCHAR **property,
	UINT32 *length, IInspectable **value)
{
	struct style_object *self = style_of(style);
	if (!property || !length || !value)
		return E_POINTER;
	*property = NULL;
	*length = 0;
	*value = NULL;
	if (!self)
		return S_FALSE;
		/* The name points into the style's own storage: the element holds a reference on the style, and the application
		 * copies synchronously while it is alive. */
	UINT32 position = 0;
	for (UINT32 scan = 0; scan < self->setters->count; ++scan) {
		struct setter_object *setter = self->setters->items[scan];
		if (!setter || setter->lpVtbl != &setter_table || !setter->property)
			continue;
		if (position == index) {
			*property = WindowsGetStringRawBuffer(setter->property, length);
			*value = setter->value;
			if (*value)
				(*value)->lpVtbl->AddRef(*value);
			return *property ? S_OK : S_FALSE;
		}
		++position;
	}
	return E_BOUNDS;
}

/* A fresh engine Setter, the answer of the Setter factory's ActivateInstance: the runtime catalog does not list the Setter
 * class yet either, so the style fixture reaches this through GetProcAddress the way it reaches the other engine-internal
 * exports; the activation path answers the same object once the entry lands. The setter carries no property and no pair
 * until put_Property or raven_style_add_setter fills one. */
__declspec(dllexport) HRESULT raven_xaml_setter_create(IInspectable **out)
{
	struct setter_object *setter;
	if (!out)
		return E_POINTER;
	*out = NULL;
	setter = create_setter(NULL, 0, NULL);
	if (!setter)
		return E_OUTOFMEMORY;
	*out = (IInspectable *)setter;
	return S_OK;
}

/* The chain application the element's put_Style drives. The callback receives every stored setter pair — the BasedOn
 * chain's setters first, the style's own after, so a property the derived style sets lands after what the base applied
 * and wins, the real XAML precedence. The guard against a BasedOn cycle is the depth cap: a chain deeper than
 * RAVEN_STYLE_CHAIN_MAX stops answering, so a cycle applies its setters at most cap times and returns instead of
 * hanging. check_only runs the callback in its validation mode, so put_Style can reject a wrong-kind value before any
 * setter of the chain lands. A style that is not an engine Style applies nothing and answers S_OK. The callback runs
 * synchronously with the value reference borrowed; it does not outlive the call. */
#define RAVEN_STYLE_CHAIN_MAX 32

static BOOL style_trace_contains(const WCHAR *text, const WCHAR *part)
{
	if (!text || !part || !*part)
		return FALSE;
	for (; *text; ++text) {
		const WCHAR *left = text, *right = part;
		while (*left && *right && *left == *right) { ++left; ++right; }
		if (!*right)
			return TRUE;
	}
	return FALSE;
}

static HRESULT style_apply_walk(struct style_object *self, UINT32 depth,
	HRESULT (*apply)(void *context, const WCHAR *name, UINT32 length, IInspectable *value, int check_only),
	void *context, int check_only)
{
	if (!self || depth >= RAVEN_STYLE_CHAIN_MAX)
		return S_OK;
	UINT32 target_length = 0;
	const WCHAR *target = WindowsGetStringRawBuffer(self->target_type, &target_length);
	const BOOL trace_target = GetEnvironmentVariableA("RAVEN_TRACE_NAVIGATION_VIEW_STYLE", NULL, 0) && target &&
		(style_trace_contains(target, L"NavigationView") || style_trace_contains(target, L"SplitView"));
	if (trace_target) {
		char note[256];
		wsprintfA(note, "raven-xaml: style walk depth=%u target=<%.*S> setters=%u basedOn=%p check=%d\n",
			depth, target_length < 100 ? (int)target_length : 100, target,
			self->setters ? self->setters->count : 0, (void *)self->based_on, check_only);
		raven_trace_note(note);
	}
	struct style_object *base = style_of(self->based_on);
	if (base) {
		HRESULT result = style_apply_walk(base, depth + 1, apply, context, check_only);
		if (FAILED(result))
			return result;
	}
	for (UINT32 index = 0; index < self->setters->count; ++index) {
		struct setter_object *setter = self->setters->items[index];
		if (!setter || setter->lpVtbl != &setter_table || !setter->property)
			continue;
		UINT32 length = 0;
		const WCHAR *name = WindowsGetStringRawBuffer(setter->property, &length);
		if (trace_target && name) {
			char note[256];
			wsprintfA(note, "raven-xaml: style setter target=<%.*S> property=<%.*S> value=%p check=%d\n",
				target_length < 100 ? (int)target_length : 100, target, length < 100 ? (int)length : 100, name,
				(void *)setter->value, check_only);
			raven_trace_note(note);
		}
		HRESULT result = apply(context, name, length, setter->value, check_only);
		if (FAILED(result))
			return result;
	}
	return S_OK;
}

HRESULT raven_style_apply(IInspectable *style,
	HRESULT (*apply)(void *context, const WCHAR *name, UINT32 length, IInspectable *value, int check_only),
	void *context, int check_only)
{
	if (!apply)
		return E_POINTER;
	return style_apply_walk(style_of(style), 0, apply, context, check_only);
}

/* The authored default styles.
 *
 * One engine Style per control class the put_Style application supports, built lazily on first attach from the same
 * raven_style_add_setter path application code uses and put on the element through raven_xaml_element_put_style — the
 * constructor's initial assignment, so a control that never sees an explicit put_Style still carries the documented
 * default values through the same setter pipeline, and a later put_Style replaces the default the way any assignment
 * does. The values are the ones the element constructors already answer: a property the constructor hardcodes moves into
 * the style only when the application stores it (the text block's FontSize 14 and black foreground), and a class with no
 * honest setter the application supports authors only what its zero state already is (the button's transparent
 * background) — no extent is authored, because neither control's real default style fixes one.
 *
 * The objects are SHARED between every instance of the class and SEALED at authoring: an application holding get_Style's
 * answer cannot mutate what all of them point at, because every mutation slot of a sealed style rejects (the Setters
 * vector's append and clear, a Setter's put_Value, put_TargetType and put_BasedOn answer E_INVALIDARG once sealed). The
 * defaults live for the component's lifetime — they are engine state, not per-instance state. */

static const WCHAR textblock_target[] = L"Windows.UI.Xaml.Controls.TextBlock";
static const WCHAR button_target[] = L"Windows.UI.Xaml.Controls.Button";
static const WCHAR boxed_string_class[] = L"Windows.Foundation.IReference`1<Windows.Foundation.HSTRING>";
static const WCHAR boxed_number_class[] = L"Windows.Foundation.IReference`1<Windows.Foundation.Double>";

/* The boxed values the defaults carry: the IReference`1 boxes a WinRT caller passes as a string and a number setter
 * value, hand-rolled the way the element layer's setter readers consume them. One COM object per box: the IInspectable
 * part is the object, the IReference part answers for it. */

struct boxed_string {
	const IInspectableVtbl *inspectable;
	struct { const __FIReference_1_HSTRINGVtbl *lpVtbl; } reference; /* the part the QI hands out a pointer into */
	LONG refs;
	HSTRING value;
};

struct boxed_number {
	const IInspectableVtbl *inspectable;
	struct { const __FIReference_1_DOUBLEVtbl *lpVtbl; } reference;
	LONG refs;
	double value;
};

static ULONG boxed_string_release_any(struct boxed_string *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->value)
			WindowsDeleteString(self->value);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static ULONG boxed_number_release_any(struct boxed_number *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI string_box_query(IInspectable *This, REFIID iid, void **out)
{
	struct boxed_string *self = (struct boxed_string *)This;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable))
		*out = This;
	else if (equal_iid(iid, &IID___FIReference_1_HSTRING))
		*out = (void *)&self->reference;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

static HRESULT WINAPI number_box_query(IInspectable *This, REFIID iid, void **out)
{
	struct boxed_number *self = (struct boxed_number *)This;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable))
		*out = This;
	else if (equal_iid(iid, &IID___FIReference_1_DOUBLE))
		*out = (void *)&self->reference;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

static HRESULT WINAPI string_box_iids(IInspectable *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI number_box_iids(IInspectable *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI string_box_trust(IInspectable *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI number_box_trust(IInspectable *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }

static HRESULT WINAPI string_box_name(IInspectable *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(boxed_string_class, (UINT32)lstrlenW(boxed_string_class), name);
}

static HRESULT WINAPI number_box_name(IInspectable *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(boxed_number_class, (UINT32)lstrlenW(boxed_number_class), name);
}

static ULONG WINAPI string_box_addref(IInspectable *This)
{
	return (ULONG)InterlockedIncrement(&((struct boxed_string *)This)->refs);
}

static ULONG WINAPI string_box_release(IInspectable *This)
{
	return boxed_string_release_any((struct boxed_string *)This);
}

static ULONG WINAPI number_box_addref(IInspectable *This)
{
	return (ULONG)InterlockedIncrement(&((struct boxed_number *)This)->refs);
}

static ULONG WINAPI number_box_release(IInspectable *This)
{
	return boxed_number_release_any((struct boxed_number *)This);
}

static HRESULT WINAPI string_box_part_query(__FIReference_1_HSTRING *This, REFIID iid, void **out)
{
	return string_box_query((IInspectable *)((char *)This - offsetof(struct boxed_string, reference)), iid, out);
}

static ULONG WINAPI string_box_part_addref(__FIReference_1_HSTRING *This)
{
	return string_box_addref((IInspectable *)((char *)This - offsetof(struct boxed_string, reference)));
}

static ULONG WINAPI string_box_part_release(__FIReference_1_HSTRING *This)
{
	return boxed_string_release_any((struct boxed_string *)((char *)This - offsetof(struct boxed_string, reference)));
}

static HRESULT WINAPI string_box_part_iids(__FIReference_1_HSTRING *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI string_box_part_trust(__FIReference_1_HSTRING *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI string_box_part_name(__FIReference_1_HSTRING *This, HSTRING *name)
{ return string_box_name((IInspectable *)((char *)This - offsetof(struct boxed_string, reference)), name); }

static HRESULT WINAPI number_box_part_query(__FIReference_1_DOUBLE *This, REFIID iid, void **out)
{
	return number_box_query((IInspectable *)((char *)This - offsetof(struct boxed_number, reference)), iid, out);
}

static ULONG WINAPI number_box_part_addref(__FIReference_1_DOUBLE *This)
{
	return number_box_addref((IInspectable *)((char *)This - offsetof(struct boxed_number, reference)));
}

static ULONG WINAPI number_box_part_release(__FIReference_1_DOUBLE *This)
{
	return boxed_number_release_any((struct boxed_number *)((char *)This - offsetof(struct boxed_number, reference)));
}

static HRESULT WINAPI number_box_part_iids(__FIReference_1_DOUBLE *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI number_box_part_trust(__FIReference_1_DOUBLE *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI number_box_part_name(__FIReference_1_DOUBLE *This, HSTRING *name)
{ return number_box_name((IInspectable *)((char *)This - offsetof(struct boxed_number, reference)), name); }

/* The application copies a string box's payload synchronously and deletes the duplicate, the way every setter reader
 * already does, so get_Value hands out a duplicate of the stored string. */
static HRESULT WINAPI string_box_value(__FIReference_1_HSTRING *This, HSTRING *value)
{
	struct boxed_string *self = (struct boxed_string *)((char *)This - offsetof(struct boxed_string, reference));
	if (!value)
		return E_POINTER;
	*value = NULL;
	return WindowsDuplicateString(self->value, value);
}

static HRESULT WINAPI number_box_value(__FIReference_1_DOUBLE *This, double *value)
{
	struct boxed_number *self = (struct boxed_number *)((char *)This - offsetof(struct boxed_number, reference));
	if (!value)
		return E_POINTER;
	*value = self->value;
	return S_OK;
}

static const IInspectableVtbl string_box_inspectable_table = {
	string_box_query, string_box_addref, string_box_release, string_box_iids, string_box_name, string_box_trust,
};

static const __FIReference_1_HSTRINGVtbl string_box_reference_table = {
	string_box_part_query, string_box_part_addref, string_box_part_release,
	string_box_part_iids, string_box_part_name, string_box_part_trust,
	string_box_value,
};

static const IInspectableVtbl number_box_inspectable_table = {
	number_box_query, number_box_addref, number_box_release, number_box_iids, number_box_name, number_box_trust,
};

static const __FIReference_1_DOUBLEVtbl number_box_reference_table = {
	number_box_part_query, number_box_part_addref, number_box_part_release,
	number_box_part_iids, number_box_part_name, number_box_part_trust,
	number_box_value,
};

static struct boxed_string *create_boxed_string_length(const WCHAR *text, UINT32 length)
{
	struct boxed_string *box = ALLOC(sizeof *box);
	if (!box)
		return NULL;
	box->inspectable = &string_box_inspectable_table;
	box->reference.lpVtbl = &string_box_reference_table;
	box->refs = 1;
	if (WindowsCreateString(text, length, &box->value) != S_OK) {
		FREE(box);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return box;
}

static struct boxed_string *create_boxed_string(const WCHAR *text)
{
	return create_boxed_string_length(text, (UINT32)lstrlenW(text));
}

/* The loader's dictionary key: the same box the style defaults carry, by length because a compiled key is a slice of the
 * metadata string table rather than a terminated literal. */
IInspectable *raven_xaml_boxed_string(const WCHAR *text, UINT32 length)
{
	return (IInspectable *)create_boxed_string_length(text, length);
}

/* A non-owning read of a string box's stored handle, for the dictionary's hashing and key comparison: the caller keeps the
 * box alive for the duration of the call (a probe it created, or a key the store owns), so the duplicate get_Value hands
 * out is unnecessary work there. The vtable check pins the answer to this component's string box — any other
 * Reference`1<HSTRING> (a PropertyValue string, say) answers E_NOINTERFACE and the caller keeps the copy path, because a
 * borrowed handle of an unknown layout would read a foreign object. */
HRESULT raven_xaml_string_box_handle(IInspectable *object, HSTRING *handle)
{
	__FIReference_1_HSTRING *reference = NULL;
	if (!object || !handle)
		return E_POINTER;
	*handle = NULL;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID___FIReference_1_HSTRING, (void **)&reference)) || !reference)
		return E_NOINTERFACE;
	if (reference->lpVtbl != &string_box_reference_table) {
		reference->lpVtbl->Release(reference);
		return E_NOINTERFACE;
	}
	*handle = ((struct boxed_string *)((char *)reference - offsetof(struct boxed_string, reference)))->value;
	reference->lpVtbl->Release(reference);
	return S_OK;
}

static struct boxed_number *create_boxed_number(double value)
{
	struct boxed_number *box = ALLOC(sizeof *box);
	if (!box)
		return NULL;
	box->inspectable = &number_box_inspectable_table;
	box->reference.lpVtbl = &number_box_reference_table;
	box->refs = 1;
	box->value = value;
	InterlockedIncrement(&raven_xaml_objects);
	return box;
}

/* The authoring: a fresh engine Style carrying the TargetType and the pairs, sealed once every pair landed. A pair that
 * fails to store abandons the whole style — a default that silently misses a value would render as the zero state instead
 * of the documented default. */
struct default_pair {
	const WCHAR *property;
	IInspectable *value;
};

static struct style_object *author_default(const WCHAR *target, const struct default_pair *pairs, UINT32 count)
{
	struct style_object *style = create_style();
	if (!style)
		return NULL;
	store_name(&style->target_type, target, (UINT32)lstrlenW(target));
	style->target_kind = TypeKind_Metadata;
	for (UINT32 index = 0; index < count; ++index) {
		if (FAILED(raven_style_add_setter((IInspectable *)style, pairs[index].property,
			(UINT32)lstrlenW(pairs[index].property), pairs[index].value))) {
			style_release((__x_ABI_CWindows_CUI_CXaml_CIStyle *)style);
			return NULL;
		}
	}
	style->sealed = TRUE;
	setters_seal(style->setters);
	return style;
}

static struct style_object *button_default;
static struct style_object *textblock_default;
static LONG defaults_ready; /* 0 = not built, 1 = building, 2 = built; a failed build stays at 2 and attach answers the fault */

static void build_defaults(void)
{
	/* The text block's pairs are the constructor's own hardcodes: FontSize 14 and the light theme's black foreground,
	 * both properties the put_Style application stores on the element. */
	struct boxed_number *fourteen = create_boxed_number(14.0);
	struct boxed_string *black = create_boxed_string(L"Black");
	struct boxed_string *transparent = create_boxed_string(L"Transparent");
	if (fourteen && black) {
		const struct default_pair textblock_pairs[2] = {
			{L"FontSize", (IInspectable *)fourteen},
			{L"Foreground", (IInspectable *)black},
		};
		textblock_default = author_default(textblock_target, textblock_pairs, 2);
	}
	if (transparent) {
		const struct default_pair button_pairs[1] = {
			{L"Background", (IInspectable *)transparent},
		};
		button_default = author_default(button_target, button_pairs, 1);
	}
	if (black)
		boxed_string_release_any(black);
	if (fourteen)
		boxed_number_release_any(fourteen);
	if (transparent)
		boxed_string_release_any(transparent);
}

static void ensure_defaults(void)
{
	if (InterlockedCompareExchange(&defaults_ready, 1, 0) == 0) {
		build_defaults();
		InterlockedExchange(&defaults_ready, 2);
	} else {
		while (InterlockedCompareExchange(&defaults_ready, 2, 2) != 2)
			Sleep(0);
	}
}

__declspec(dllexport) HRESULT raven_style_default_attach(IInspectable *element)
{
	__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock *textblock = NULL;
	__x_ABI_CWindows_CUI_CXaml_CControls_CIButton *button = NULL;
	struct style_object *style;
	if (!element)
		return E_POINTER;
	ensure_defaults();
	if (!textblock_default || !button_default)
		return E_OUTOFMEMORY;
	/* The QI picks the class; a foreign implementation the QI let through dies at put_Style's vtable check, which
	 * answers S_FALSE for an element that is not one of the engine's own. */
	if (SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		textblock->lpVtbl->Release(textblock);
		style = textblock_default;
	} else if (SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) && button) {
		button->lpVtbl->Release(button);
		style = button_default;
	} else {
		return S_FALSE;
	}
	return raven_xaml_element_put_style(element, (IInspectable *)style);
}

/* The platform's default styles.
 *
 * The OS theme resources — the surface Windows serves from Windows.UI.Xaml.Resources.*.dll and this engine reimplements —
 * define the named default styles compiled documents base their own on: the Default*Style family and the named
 * typography styles. They are authored here with the TargetType the platform's names carry and no setter content: the
 * setters the real ones have are the OS's, not ours to copy (the plan's default-styles decision), the styles that base
 * on them bring their own setters, and a control styled only by the platform style keeps its own authored defaults.
 * The styles are shared, sealed and built once, the way the constructor defaults above are. */
static const struct platform_style {
	const WCHAR *key;
	const WCHAR *target;
} platform_styles[] = {
	{L"DefaultButtonStyle", button_target},
	{L"DefaultTextBoxStyle", L"Windows.UI.Xaml.Controls.TextBox"},
	{L"DefaultToggleSwitchStyle", L"Windows.UI.Xaml.Controls.ToggleSwitch"},
	{L"DefaultAppBarButtonStyle", L"Windows.UI.Xaml.Controls.AppBarButton"},
	{L"DefaultCommandBarStyle", L"Windows.UI.Xaml.Controls.CommandBar"},
	{L"PaneToggleButtonStyle", button_target},
	{L"BaseTextBlockStyle", textblock_target},
	{L"BodyTextBlockStyle", textblock_target},
	{L"CaptionTextBlockStyle", textblock_target},
	{L"TitleTextBlockStyle", textblock_target},
	{L"SubtitleTextBlockStyle", textblock_target},
};

static struct style_object *platform_built[ARRAYSIZE(platform_styles)];
static LONG platform_ready;

static void build_platform_styles(void)
{
	for (UINT32 index = 0; index < ARRAYSIZE(platform_styles); ++index)
		platform_built[index] = author_default(platform_styles[index].target, NULL, 0);
}

__declspec(dllexport) HRESULT raven_xaml_platform_resource(const WCHAR *key, UINT32 length, IInspectable **out)
{
	if (!key || !out)
		return E_POINTER;
	*out = NULL;
	if (InterlockedCompareExchange(&platform_ready, 1, 0) == 0) {
		build_platform_styles();
		InterlockedExchange(&platform_ready, 2);
	} else {
		while (InterlockedCompareExchange(&platform_ready, 2, 2) != 2)
			Sleep(0);
	}
	for (UINT32 index = 0; index < ARRAYSIZE(platform_styles); ++index) {
		if ((UINT32)lstrlenW(platform_styles[index].key) == length &&
			CompareStringOrdinal(key, (int)length, platform_styles[index].key, -1, FALSE) == CSTR_EQUAL) {
			if (!platform_built[index])
				return E_OUTOFMEMORY;
			*out = (IInspectable *)platform_built[index];
			IInspectable_AddRef(*out);
			return S_OK;
		}
	}
	return S_FALSE;
}

/* SolidColorBrush: the media brush the theme dictionaries build. The class surface the engine serves is the one the
 * compiled documents name — the XBFs' media namespace is Microsoft.UI.Xaml.Media, so that is the runtime class the
 * object answers with — and its Color the loader applies from a kind-8 constant. The engine's own readers
 * (raven_solid_brush_put_color / raven_solid_brush_get_color) share storage with the public Windows SolidColorBrush
 * interface. The element side reads the same colour so a dictionary brush lands where a composition brush would. */
struct solid_brush { IInspectable inspectable; LONG refs; __x_ABI_CWindows_CUI_CColor color; BOOL windows_class; };
struct solid_brush_vtbl {
 HRESULT (WINAPI *QueryInterface)(IInspectable *, REFIID, void **);
 ULONG (WINAPI *AddRef)(IInspectable *);
 ULONG (WINAPI *Release)(IInspectable *);
 HRESULT (WINAPI *GetIids)(IInspectable *, ULONG *, IID **);
 HRESULT (WINAPI *GetRuntimeClassName)(IInspectable *, HSTRING *);
 HRESULT (WINAPI *GetTrustLevel)(IInspectable *, TrustLevel *);
 HRESULT (WINAPI *get_Color)(IInspectable *, __x_ABI_CWindows_CUI_CColor *);
 HRESULT (WINAPI *put_Color)(IInspectable *, __x_ABI_CWindows_CUI_CColor);
};
static const struct solid_brush_vtbl solid_brush_table;
DEFINE_GUID(IID_solid_brush, 0x9d850850, 0x66f3, 0x48df, 0x9a, 0x8f, 0x82, 0x4b, 0xd5, 0xe0, 0x70, 0xaf);
DEFINE_GUID(IID_solid_brush_factory, 0xd935ce0c, 0x86f5, 0x4da6, 0x8a, 0x27, 0xb1, 0x61, 0x9e, 0xf7, 0xf9, 0x2b);
static const IInspectableVtbl acrylic_brush_table;
struct acrylic_brush {
	IInspectable inspectable;
	LONG refs;
	__x_ABI_CWindows_CUI_CColor fallback;
	__x_ABI_CWindows_CUI_CColor tint;
	INT32 background_source;
	float tint_opacity, luminosity_opacity;
};

static HRESULT WINAPI solid_brush_query(IInspectable *self, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) ||
		(self->lpVtbl == (const IInspectableVtbl *)&solid_brush_table && ((struct solid_brush *)self)->windows_class && IsEqualIID(iid, &IID_solid_brush)))
		*out = self;
	else
		return E_NOINTERFACE;
	IInspectable_AddRef(self);
	return S_OK;
}
static ULONG WINAPI solid_brush_addref(IInspectable *self) { return InterlockedIncrement(&((struct solid_brush *)self)->refs); }
static ULONG WINAPI solid_brush_release(IInspectable *self)
{
	ULONG refs = InterlockedDecrement(&((struct solid_brush *)self)->refs);
	if (!refs)
		HeapFree(GetProcessHeap(), 0, self);
	return refs;
}
static HRESULT WINAPI solid_brush_iids(IInspectable *self, ULONG *count, IID **iids) { (void)self; if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI solid_brush_name(IInspectable *self, HSTRING *out)
{
	(void)self;
	if (!out)
		return E_POINTER;
	const WCHAR *name = ((struct solid_brush *)self)->windows_class ? L"Windows.UI.Xaml.Media.SolidColorBrush" : solid_brush_class_name;
	return WindowsCreateString(name, (UINT32)lstrlenW(name), out);
}
static HRESULT WINAPI solid_brush_trust(IInspectable *self, TrustLevel *out) { (void)self; if (!out) return E_POINTER; *out = BaseTrust; return S_OK; }
static HRESULT WINAPI solid_brush_color(IInspectable *self, __x_ABI_CWindows_CUI_CColor *out)
{ if (!out) return E_POINTER; *out = ((struct solid_brush *)self)->color; return S_OK; }
static HRESULT WINAPI solid_brush_set_color(IInspectable *self, __x_ABI_CWindows_CUI_CColor value)
{ ((struct solid_brush *)self)->color = value; return S_OK; }
static const struct solid_brush_vtbl solid_brush_table = {
 solid_brush_query, solid_brush_addref, solid_brush_release, solid_brush_iids, solid_brush_name, solid_brush_trust,
 solid_brush_color, solid_brush_set_color
};

HRESULT raven_solid_brush_create(IInspectable **out)
{
	struct solid_brush *brush;
	if (!out)
		return E_POINTER;
	*out = NULL;
	brush = ALLOC(sizeof *brush);
	if (!brush)
		return E_OUTOFMEMORY;
	brush->inspectable.lpVtbl = (const IInspectableVtbl *)&solid_brush_table;
	brush->refs = 1;
	memset(&brush->color, 0, sizeof brush->color);
	*out = &brush->inspectable;
	return S_OK;
}

HRESULT raven_solid_brush_put_color(IInspectable *brush, const __x_ABI_CWindows_CUI_CColor *color)
{
	struct solid_brush *self = (struct solid_brush *)brush;
	if (!brush || !color)
		return E_POINTER;
	if (brush->lpVtbl != (const IInspectableVtbl *)&solid_brush_table)
		return S_FALSE;
	self->color = *color;
	return S_OK;
}

HRESULT raven_solid_brush_get_color(IInspectable *brush, __x_ABI_CWindows_CUI_CColor *color)
{
	struct solid_brush *self = (struct solid_brush *)brush;
	if (!brush || !color)
		return E_POINTER;
	if (brush->lpVtbl == (const IInspectableVtbl *)&solid_brush_table) *color = self->color;
	else if (brush->lpVtbl == &acrylic_brush_table) *color = ((struct acrylic_brush *)brush)->fallback;
	else return S_FALSE;
	return S_OK;
}

/* Factory and activation faces share identity; the final class accepts a color by value. */
struct solid_factory_iface;
struct solid_factory_vtbl {
 HRESULT (WINAPI *QueryInterface)(struct solid_factory_iface *, REFIID, void **);
 ULONG (WINAPI *AddRef)(struct solid_factory_iface *);
 ULONG (WINAPI *Release)(struct solid_factory_iface *);
 HRESULT (WINAPI *GetIids)(struct solid_factory_iface *, ULONG *, IID **);
 HRESULT (WINAPI *GetRuntimeClassName)(struct solid_factory_iface *, HSTRING *);
 HRESULT (WINAPI *GetTrustLevel)(struct solid_factory_iface *, TrustLevel *);
 HRESULT (WINAPI *CreateInstanceWithColor)(struct solid_factory_iface *, __x_ABI_CWindows_CUI_CColor, IInspectable **);
};
struct solid_factory_iface { const struct solid_factory_vtbl *lpVtbl; };
static IActivationFactory solid_activation;
static struct solid_factory_iface solid_factory_part;
static HRESULT WINAPI solid_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
 (void)iface; if (!out) return E_POINTER; *out = NULL;
 if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) || IsEqualIID(iid, &IID_IActivationFactory)) *out = &solid_activation;
 else if (IsEqualIID(iid, &IID_solid_brush_factory)) *out = &solid_factory_part;
 else return E_NOINTERFACE;
 return S_OK;
}
static ULONG WINAPI solid_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI solid_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI solid_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI solid_factory_name(IActivationFactory *iface, HSTRING *name)
{ static const WCHAR text[] = L"Windows.UI.Xaml.Media.SolidColorBrush"; (void)iface; return name ? WindowsCreateString(text, ARRAYSIZE(text)-1, name) : E_POINTER; }
static HRESULT WINAPI solid_factory_trust(IActivationFactory *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI solid_factory_activate(IActivationFactory *iface, IInspectable **out)
{
 (void)iface; HRESULT hr = raven_solid_brush_create(out);
 if (SUCCEEDED(hr)) ((struct solid_brush *)*out)->windows_class = TRUE;
 return hr;
}
static HRESULT WINAPI solid_factory_create(struct solid_factory_iface *iface, __x_ABI_CWindows_CUI_CColor color, IInspectable **out)
{
 (void)iface; HRESULT hr = solid_factory_activate(NULL, out);
 if (SUCCEEDED(hr)) ((struct solid_brush *)*out)->color = color;
 return hr;
}
static const IActivationFactoryVtbl solid_activation_table = {solid_factory_query, solid_factory_addref, solid_factory_release, solid_factory_iids, solid_factory_name, solid_factory_trust, solid_factory_activate};
static const struct solid_factory_vtbl solid_factory_table = {
 (void *)solid_factory_query, (void *)solid_factory_addref, (void *)solid_factory_release, (void *)solid_factory_iids,
 (void *)solid_factory_name, (void *)solid_factory_trust, solid_factory_create
};
static IActivationFactory solid_activation = {(IActivationFactoryVtbl *)&solid_activation_table};
static struct solid_factory_iface solid_factory_part = {&solid_factory_table};
static HRESULT solid_brush_factory(IActivationFactory **out) { *out = &solid_activation; return S_OK; }



static HRESULT WINAPI acrylic_brush_name(IInspectable *self, HSTRING *out)
{
	static const WCHAR name[] = L"Microsoft.UI.Xaml.Media.AcrylicBrush";
	(void)self;
	return out ? WindowsCreateString(name, ARRAYSIZE(name) - 1, out) : E_POINTER;
}
static ULONG WINAPI acrylic_brush_addref(IInspectable *self) { return InterlockedIncrement(&((struct acrylic_brush *)self)->refs); }
static ULONG WINAPI acrylic_brush_release(IInspectable *self)
{
	ULONG refs = InterlockedDecrement(&((struct acrylic_brush *)self)->refs);
	if (!refs) HeapFree(GetProcessHeap(), 0, self);
	return refs;
}
static const IInspectableVtbl acrylic_brush_table = {
	solid_brush_query, acrylic_brush_addref, acrylic_brush_release, solid_brush_iids, acrylic_brush_name, solid_brush_trust,
};

HRESULT raven_acrylic_brush_create(IInspectable **out)
{
	struct acrylic_brush *brush;
	if (!out) return E_POINTER;
	*out = NULL;
	brush = ALLOC(sizeof *brush);
	if (!brush) return E_OUTOFMEMORY;
	memset(brush, 0, sizeof *brush);
	brush->inspectable.lpVtbl = &acrylic_brush_table;
	brush->refs = 1;
	brush->tint_opacity = 0.5f;
	brush->luminosity_opacity = -1.0f; /* unset */
	*out = &brush->inspectable;
	return S_OK;
}

static BOOL acrylic_property(const WCHAR *name, UINT32 length, const WCHAR *expected)
{
	return CompareStringOrdinal(name, (int)length, expected, -1, FALSE) == CSTR_EQUAL;
}

HRESULT raven_acrylic_brush_set_float(IInspectable *brush, const WCHAR *name, UINT32 length, float value)
{
	struct acrylic_brush *self = (struct acrylic_brush *)brush;
	float *slot;
	if (!brush || !name) return E_POINTER;
	if (brush->lpVtbl != &acrylic_brush_table) return S_FALSE;
	if (acrylic_property(name, length, L"TintOpacity")) slot = &self->tint_opacity;
	else if (acrylic_property(name, length, L"TintLuminosityOpacity")) slot = &self->luminosity_opacity;
	else return S_FALSE;
	if (!(value >= 0.0f && value <= 1.0f)) { OutputDebugStringA("raven-xaml: opacity out of range\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	*slot = value;
	return S_OK;
}

HRESULT raven_acrylic_brush_set_text(IInspectable *brush, const WCHAR *name, UINT32 length, const WCHAR *value, UINT32 value_length)
{
	struct acrylic_brush *self = (struct acrylic_brush *)brush;
	float number = 0.0f, factor = 0.1f;
	BOOL fraction = FALSE, digit = FALSE;
	if (!brush || !name || !value) return E_POINTER;
	if (brush->lpVtbl != &acrylic_brush_table) return S_FALSE;
	if (acrylic_property(name, length, L"BackgroundSource")) {
		if (acrylic_property(value, value_length, L"Backdrop")) self->background_source = 0;
		else if (acrylic_property(value, value_length, L"HostBackdrop")) self->background_source = 1;
		else { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
		return S_OK;
	}
	if (!acrylic_property(name, length, L"TintOpacity") && !acrylic_property(name, length, L"TintLuminosityOpacity"))
		return S_FALSE;
	for (UINT32 i = 0; i < value_length; ++i) {
		WCHAR c = value[i];
		if (c == L'.' && !fraction) { fraction = TRUE; continue; }
		if (c < L'0' || c > L'9') { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
		digit = TRUE;
		if (fraction) { number += (c - L'0') * factor; factor *= 0.1f; }
		else number = number * 10.0f + (c - L'0');
		if (number > 1.0f) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	}
	return digit ? raven_acrylic_brush_set_float(brush, name, length, number) : (RAVEN_XAML_INVALIDARG(), E_INVALIDARG);
}

HRESULT raven_acrylic_brush_set_color(IInspectable *brush, const WCHAR *name, UINT32 length, const __x_ABI_CWindows_CUI_CColor *value)
{
	struct acrylic_brush *self = (struct acrylic_brush *)brush;
	if (!brush || !name || !value) return E_POINTER;
	if (brush->lpVtbl != &acrylic_brush_table) return S_FALSE;
	if (acrylic_property(name, length, L"FallbackColor") || acrylic_property(name, length, L"XamlCompositionBrushBase_FallbackColor")) self->fallback = *value;
	else if (acrylic_property(name, length, L"TintColor")) self->tint = *value;
	else return S_FALSE;
	return S_OK;
}

/* The compositor has no acrylic effect yet; consumers read FallbackColor through the ordinary brush color path. */
__declspec(dllexport) HRESULT raven_xaml_acrylic_state(IInspectable *brush, __x_ABI_CWindows_CUI_CColor *fallback,
	__x_ABI_CWindows_CUI_CColor *tint, INT32 *source, float *opacity, float *luminosity)
{
	struct acrylic_brush *self = (struct acrylic_brush *)brush;
	if (!brush || !fallback || !tint || !source || !opacity || !luminosity) return E_POINTER;
	if (brush->lpVtbl != &acrylic_brush_table) return E_NOINTERFACE;
	*fallback = self->fallback; *tint = self->tint; *source = self->background_source;
	*opacity = self->tint_opacity; *luminosity = self->luminosity_opacity;
	return S_OK;
}

__declspec(dllexport) HRESULT raven_xaml_solid_brush_create(IInspectable **out)
{
	return raven_solid_brush_create(out);
}

__declspec(dllexport) HRESULT raven_xaml_solid_brush_color(IInspectable *brush, __x_ABI_CWindows_CUI_CColor *color)
{
	return raven_solid_brush_get_color(brush, color);
}

/* The fixture-facing form of the dictionary key box: the same object map Lookup takes. */
__declspec(dllexport) IInspectable *raven_xaml_boxed_string_create(const WCHAR *text, UINT32 length)
{
	return raven_xaml_boxed_string(text, length);
}

/* The framework-property registration the engine's own statics serve (xaml_controls.c's Control properties): the
 * application-visible Register path with the metadata absent, so the property's default is the engine's. */
HRESULT raven_xaml_property_register(const WCHAR *name, UINT32 name_length, const WCHAR *type_name,
	UINT32 type_length, const WCHAR *owner_name, UINT32 owner_length, IInspectable **out)
{
	HSTRING name_h = NULL, type_h = NULL, owner_h = NULL;
	HRESULT result;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!name || !name_length || !type_name || !type_length || !owner_name || !owner_length)
		{ RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	result = WindowsCreateString(name, name_length, &name_h);
	if (SUCCEEDED(result))
		result = WindowsCreateString(type_name, type_length, &type_h);
	if (SUCCEEDED(result))
		result = WindowsCreateString(owner_name, owner_length, &owner_h);
	if (SUCCEEDED(result)) {
		__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName property_type = {type_h, TypeKind_Metadata};
		__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName owner_type = {owner_h, TypeKind_Metadata};
		result = dp_register(name_h, property_type, owner_type, NULL,
			(__x_ABI_CWindows_CUI_CXaml_CIDependencyProperty **)out);
	}
	WindowsDeleteString(name_h);
	WindowsDeleteString(type_h);
	WindowsDeleteString(owner_h);
	return result;
}
