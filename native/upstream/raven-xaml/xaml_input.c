/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven XAML component: pointer routing from the CoreWindow to the hosted element tree.
 *
 * The render pass records every projected element's DIP rectangle here (raven_input_record, in paint order: ancestors before
 * descendants, so a reverse walk finds the topmost element at a point first). When a tree is hosted the routing subscribes once
 * to the hosting CoreWindow's pointer events, through the CoreWindow's own event surface; each event's DIP position is
 * hit-tested against the recorded geometry and delivered to the elements:
 *
 *   - PointerEntered/Exited fire per element when the pointer starts or stops being over it. Every recorded hit-testable
 *     element containing the position hovers — ancestry and occlusion between siblings are not modeled, because the flat
 *     projection has no tree to walk; moving onto a button therefore also moves onto the grid behind it. They never bubble:
 *     each element's own transition is its own delivery.
 *   - PointerPressed and PointerWheelChanged go to the topmost element under the pointer, then bubble: every recorded
 *     element that also contains the position receives its instance handlers, in reverse paint order (the immediate parent
 *     first, the root last). Under the flat projection the containment chain stands in for ancestry.
 *   - PointerReleased goes to the pressed element even when the pointer moved away — the minimal capture semantics of this
 *     stage: the press holds the target until the release, and the release checks its own position against the pressed
 *     element's bounds (the ClickMode.Release contract). Without a pressed element the release goes to the element under
 *     the pointer. The release bubbles through the pressed element's chain read from the hover set; a pressed element that
 *     no longer hovers has no walkable chain (the flat geometry has no tree), so it receives the release alone.
 *   - PointerCaptureLost goes to the pressed element, which also ends the press. It never bubbles.
 *
 * Bubbling runs the instance handlers only (raven_xaml_element_bubble) — the element's own behavior is the target's alone,
 * so a button under another button's handler must not click twice. The routed arguments are the CoreWindow's
 * PointerEventArgs snapshot handed across as PointerRoutedEventArgs; that snapshot carries no Handled property, so an
 * application handler cannot stop a bubbling pass — every element of the chain receives the event, whatever the handlers
 * return or fail with.
 *
 * Delivery goes through the element classes (raven_xaml_element_pointer, raven_xaml_element_bubble); a failing handler never
 * breaks the routing. The subscription and the geometry end when the hosted tree is replaced or the CoreWindow closes, which
 * the routing observes through the window's Closed event. Everything here runs on the hosting UI thread — the render pass
 * and the routed events both do — so there is no lock between them. */
#define INITGUID
#define CONST_VTABLE
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_Devices_Input
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Foundation
#include <windows.h>
#include <winstring.h>
#include <windows.ui.core.h>
#include <windows.foundation.h>
#include "events.h"
#include "xaml_internal.h"
#include "xaml_input.h"
#include "xaml_element_ui.h"
#include "windows_ui_xaml_uielement.h"

#define ALLOC(size) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define FREE(block) HeapFree(GetProcessHeap(), 0, (block))

typedef __x_ABI_CWindows_CUI_CCore_CICoreWindow core_window;
typedef __x_ABI_CWindows_CUI_CCore_CIPointerEventArgs pointer_args1;
typedef __x_ABI_CWindows_CFoundation_CPoint point1;

/* The CoreWindow args and XAML's PointerRoutedEventArgs are different WinRT contracts. Passing the former directly to a
 * XAML handler makes its first get_Pointer call read the CoreWindow get_CurrentPoint slot as a different interface and can
 * terminate the app. These faces adapt the immutable CoreWindow snapshot to the Windows.UI.Xaml metadata contract. */
typedef struct pointer_routed_args pointer_routed_args;
typedef struct pointer_routed_iface { const void *lpVtbl; } pointer_routed_iface;
typedef struct routed_args_iface { const void *lpVtbl; } routed_args_iface;
typedef struct tapped_args_iface { const void *lpVtbl; } tapped_args_iface;
typedef struct pointer_iface { const void *lpVtbl; } pointer_iface;
typedef struct pointer_token_iface { const void *lpVtbl; } pointer_token_iface;

struct pointer_routed_args {
	IInspectable inspectable;
	routed_args_iface routed;
	pointer_routed_iface pointer_routed;
	tapped_args_iface tapped;
	pointer_iface pointer_routed2;
	pointer_token_iface pointer_token;
	LONG refs;
	LONG router_invoke_active;
	LONG handled;
	pointer_args1 *core;
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *source;
};

typedef struct {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(pointer_routed_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(pointer_routed_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(pointer_routed_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(pointer_routed_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(pointer_routed_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(pointer_routed_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_Pointer)(pointer_routed_iface *, pointer_iface **);
	HRESULT (STDMETHODCALLTYPE *get_KeyModifiers)(pointer_routed_iface *, VirtualKeyModifiers *);
	HRESULT (STDMETHODCALLTYPE *get_Handled)(pointer_routed_iface *, boolean *);
	HRESULT (STDMETHODCALLTYPE *put_Handled)(pointer_routed_iface *, boolean);
	HRESULT (STDMETHODCALLTYPE *GetCurrentPoint)(pointer_routed_iface *, __x_ABI_CWindows_CUI_CXaml_CIUIElement *,
		__x_ABI_CWindows_CUI_CInput_CIPointerPoint **);
	HRESULT (STDMETHODCALLTYPE *GetIntermediatePoints)(pointer_routed_iface *, __x_ABI_CWindows_CUI_CXaml_CIUIElement *,
		__FIVector_1_Windows__CUI__CInput__CPointerPoint **);
} pointer_routed_vtbl;

typedef struct {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(routed_args_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(routed_args_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(routed_args_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(routed_args_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(routed_args_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(routed_args_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_OriginalSource)(routed_args_iface *, IInspectable **);
} routed_args_vtbl;

typedef struct {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(tapped_args_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(tapped_args_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(tapped_args_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(tapped_args_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(tapped_args_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(tapped_args_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_PointerDeviceType)(tapped_args_iface *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *get_Handled)(tapped_args_iface *, boolean *);
	HRESULT (STDMETHODCALLTYPE *put_Handled)(tapped_args_iface *, boolean);
	HRESULT (STDMETHODCALLTYPE *GetPosition)(tapped_args_iface *, IInspectable *, point1 *);
} tapped_args_vtbl;

typedef struct {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(pointer_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(pointer_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(pointer_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(pointer_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(pointer_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(pointer_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_IsGenerated)(pointer_iface *, boolean *);
} pointer_routed2_vtbl;

typedef struct {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(pointer_token_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(pointer_token_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(pointer_token_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(pointer_token_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(pointer_token_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(pointer_token_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_PointerId)(pointer_token_iface *, UINT32 *);
	HRESULT (STDMETHODCALLTYPE *get_PointerDeviceType)(pointer_token_iface *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *get_IsInContact)(pointer_token_iface *, boolean *);
	HRESULT (STDMETHODCALLTYPE *get_IsInRange)(pointer_token_iface *, boolean *);
} pointer_token_vtbl;

DEFINE_GUID(IID_raven_IRoutedEventArgs, 0x5c985ac6, 0xd802, 0x4b38, 0xa2, 0x23, 0xbf, 0x07, 0x0c, 0x43, 0xfe, 0xdf);
DEFINE_GUID(IID_raven_IPointerRoutedEventArgs, 0xda628f0a, 0x9752, 0x49e2, 0xbd, 0xe2, 0x49, 0xec, 0xca, 0xb9, 0x19, 0x4d);
DEFINE_GUID(IID_raven_IPointerRoutedEventArgs2, 0x0821f294, 0x1de6, 0x4711, 0xba, 0x7c, 0x8d, 0x4b, 0x8b, 0x09, 0x11, 0xd0);
DEFINE_GUID(IID_raven_IPointer, 0x5ee8f39f, 0x747d, 0x4171, 0x90, 0xe6, 0xcd, 0x37, 0xa9, 0xdf, 0xfb, 0x11);
DEFINE_GUID(IID_raven_ITappedRoutedEventArgs, 0xa099e6be, 0xe624, 0x459a, 0xbb, 0x1d, 0xe0, 0x5c, 0x73, 0xe2, 0xcc, 0x66);

static pointer_routed_args *pointer_routed_owner(void *iface)
{
	if (iface == NULL) return NULL;
	/* Each interface face is embedded in the same ref-counted object. */
	return CONTAINING_RECORD(iface, pointer_routed_args, pointer_routed);
}

static ULONG pointer_routed_addref_owner(pointer_routed_args *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG pointer_routed_release_owner(pointer_routed_args *self)
{
	char note[160];
	LONG refs;
	for (;;) {
		refs = InterlockedCompareExchange(&self->refs, 0, 0);
		wsprintfA(note, "raven-xaml: routed args Release owner=%p refs=%ld protected=%ld\n", self,
			(long)refs, (long)InterlockedCompareExchange(&self->router_invoke_active, 0, 0));
		raven_trace_note(note);
		if (refs <= 0)
			return 0;
		/* Keep the router's creation reference alive across Invoke. The managed delegate path
		 * releases more references than the ABI call lends it, so callback Release calls may
		 * consume only the callback leases while this guard is active. */
		if (InterlockedCompareExchange(&self->router_invoke_active, 0, 0) && refs <= 1)
			return (ULONG)refs;
		if (InterlockedCompareExchange(&self->refs, refs - 1, refs) == refs) {
			refs--;
			break;
		}
	}
	if (!refs) {
		raven_trace_note("raven-xaml: routed args final release begin\n");
		if (self->core) {
			raven_trace_note("raven-xaml: routed args core release begin\n");
			self->core->lpVtbl->Release(self->core);
			raven_trace_note("raven-xaml: routed args core release end\n");
		}
		if (self->source) {
			raven_trace_note("raven-xaml: routed args source release begin\n");
			self->source->lpVtbl->Release(self->source);
			raven_trace_note("raven-xaml: routed args source release end\n");
		}
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
		raven_trace_note("raven-xaml: routed args final release end\n");
	}
	return (ULONG)refs;
}

static HRESULT pointer_routed_query_owner(pointer_routed_args *self, REFIID iid, void **out)
{
	raven_trace_note("raven-xaml: routed args QueryInterface\n");
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable)) *out = &self->pointer_routed;
	else if (IsEqualIID(iid, &IID_raven_IRoutedEventArgs)) *out = &self->routed;
	else if (IsEqualIID(iid, &IID_raven_IPointerRoutedEventArgs)) *out = &self->pointer_routed;
	else if (IsEqualIID(iid, &IID_raven_IPointerRoutedEventArgs2)) *out = &self->pointer_routed2;
	else if (IsEqualIID(iid, &IID_raven_ITappedRoutedEventArgs)) *out = &self->tapped;
	else return E_NOINTERFACE;
	pointer_routed_addref_owner(self);
	return S_OK;
}

static HRESULT pointer_routed_iids(ULONG *count, IID **iids)
{
	raven_trace_note("raven-xaml: routed args GetIids\n");
	if (!count || !iids) return E_POINTER;
	*count = 0;
	*iids = NULL;
	/* IInspectable::GetIids transfers an array that callers release with
	 * CoTaskMemFree; the process heap is not the allocator for this ABI. */
	IID *list = CoTaskMemAlloc(5 * sizeof *list);
	if (!list) return E_OUTOFMEMORY;
	list[0] = IID_raven_IRoutedEventArgs;
	list[1] = IID_raven_IPointerRoutedEventArgs;
	list[2] = IID_raven_IPointerRoutedEventArgs2;
	list[3] = IID_raven_IPointer;
	list[4] = IID_raven_ITappedRoutedEventArgs;
	*count = 5;
	*iids = list;
	return S_OK;
}

static HRESULT pointer_routed_class(HSTRING *out)
{
	raven_trace_note("raven-xaml: routed args GetRuntimeClassName\n");
	static const WCHAR name[] = L"Windows.UI.Xaml.Input.PointerRoutedEventArgs";
	if (!out) return E_POINTER;
	return WindowsCreateString(name, ARRAYSIZE(name) - 1, out);
}

static HRESULT pointer_routed_trust(TrustLevel *out)
{
	if (!out) return E_POINTER;
	*out = BaseTrust;
	return S_OK;
}

static HRESULT WINAPI pointer_routed_qi(pointer_routed_iface *iface, REFIID iid, void **out)
{ return pointer_routed_query_owner(pointer_routed_owner(iface), iid, out); }
static ULONG WINAPI pointer_routed_addref(pointer_routed_iface *iface)
{ return pointer_routed_addref_owner(pointer_routed_owner(iface)); }
static ULONG WINAPI pointer_routed_release(pointer_routed_iface *iface)
{ return pointer_routed_release_owner(pointer_routed_owner(iface)); }
static HRESULT WINAPI pointer_routed_get_iids(pointer_routed_iface *iface, ULONG *count, IID **iids)
{ (void)iface; return pointer_routed_iids(count, iids); }
static HRESULT WINAPI pointer_routed_get_class(pointer_routed_iface *iface, HSTRING *out)
{ (void)iface; return pointer_routed_class(out); }
static HRESULT WINAPI pointer_routed_get_trust(pointer_routed_iface *iface, TrustLevel *out)
{ (void)iface; return pointer_routed_trust(out); }
static HRESULT WINAPI pointer_routed_get_pointer(pointer_routed_iface *iface, pointer_iface **out)
{
	raven_trace_note("raven-xaml: routed args get_Pointer\n");
	if (!out) return E_POINTER;
	pointer_routed_args *self = pointer_routed_owner(iface);
	*out = (pointer_iface *)&self->pointer_token;
	pointer_routed_addref_owner(self);
	return S_OK;
}
static HRESULT WINAPI pointer_routed_get_modifiers(pointer_routed_iface *iface, VirtualKeyModifiers *out)
{
	raven_trace_note("raven-xaml: routed args get_KeyModifiers\n");
	if (!out) return E_POINTER;
	return pointer_routed_owner(iface)->core->lpVtbl->get_KeyModifiers(pointer_routed_owner(iface)->core, out);
}
static HRESULT WINAPI pointer_routed_get_handled(pointer_routed_iface *iface, boolean *out)
{
	raven_trace_note("raven-xaml: routed args get_Handled\n");
	if (!out) return E_POINTER;
	*out = pointer_routed_owner(iface)->handled ? TRUE : FALSE;
	return S_OK;
}
static HRESULT WINAPI pointer_routed_put_handled(pointer_routed_iface *iface, boolean value)
{
	raven_trace_note("raven-xaml: routed args put_Handled\n");
	pointer_routed_owner(iface)->handled = value != FALSE;
	return S_OK;
}
static HRESULT WINAPI pointer_routed_get_current_point(pointer_routed_iface *iface,
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *relative_to, __x_ABI_CWindows_CUI_CInput_CIPointerPoint **out)
{
	(void)relative_to;
	raven_trace_note("raven-xaml: routed args GetCurrentPoint\n");
	if (!out) return E_POINTER;
	return pointer_routed_owner(iface)->core->lpVtbl->get_CurrentPoint(pointer_routed_owner(iface)->core, out);
}
static HRESULT WINAPI pointer_routed_get_intermediate_points(pointer_routed_iface *iface,
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *relative_to, __FIVector_1_Windows__CUI__CInput__CPointerPoint **out)
{
	(void)relative_to;
	raven_trace_note("raven-xaml: routed args GetIntermediatePoints\n");
	if (!out) return E_POINTER;
	return pointer_routed_owner(iface)->core->lpVtbl->GetIntermediatePoints(pointer_routed_owner(iface)->core, out);
}
static const pointer_routed_vtbl pointer_routed_table = {
	pointer_routed_qi, pointer_routed_addref, pointer_routed_release, pointer_routed_get_iids,
	pointer_routed_get_class, pointer_routed_get_trust, pointer_routed_get_pointer, pointer_routed_get_modifiers,
	pointer_routed_get_handled, pointer_routed_put_handled, pointer_routed_get_current_point,
	pointer_routed_get_intermediate_points
};

static HRESULT WINAPI routed_args_qi(routed_args_iface *iface, REFIID iid, void **out)
{ return pointer_routed_query_owner(CONTAINING_RECORD(iface, pointer_routed_args, routed), iid, out); }
static ULONG WINAPI routed_args_addref(routed_args_iface *iface)
{ return pointer_routed_addref_owner(CONTAINING_RECORD(iface, pointer_routed_args, routed)); }
static ULONG WINAPI routed_args_release(routed_args_iface *iface)
{ return pointer_routed_release_owner(CONTAINING_RECORD(iface, pointer_routed_args, routed)); }
static HRESULT WINAPI routed_args_get_iids(routed_args_iface *iface, ULONG *count, IID **iids)
{ (void)iface; return pointer_routed_iids(count, iids); }
static HRESULT WINAPI routed_args_get_class(routed_args_iface *iface, HSTRING *out)
{ (void)iface; return pointer_routed_class(out); }
static HRESULT WINAPI routed_args_get_trust(routed_args_iface *iface, TrustLevel *out)
{ (void)iface; return pointer_routed_trust(out); }
static HRESULT WINAPI routed_args_get_source(routed_args_iface *iface, IInspectable **out)
{
	raven_trace_note("raven-xaml: routed args get_OriginalSource\n");
	if (!out) return E_POINTER;
	pointer_routed_args *self = CONTAINING_RECORD(iface, pointer_routed_args, routed);
	*out = (IInspectable *)self->source;
	if (*out) (*out)->lpVtbl->AddRef(*out);
	return S_OK;
}
static const routed_args_vtbl routed_args_table = {
	routed_args_qi, routed_args_addref, routed_args_release, routed_args_get_iids,
	routed_args_get_class, routed_args_get_trust, routed_args_get_source
};

static pointer_routed_args *pointer_token_owner(pointer_token_iface *iface)
{ return CONTAINING_RECORD(iface, pointer_routed_args, pointer_token); }
static HRESULT WINAPI pointer_token_qi(pointer_token_iface *iface, REFIID iid, void **out)
{
	pointer_routed_args *self = pointer_token_owner(iface);
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable)) *out = &self->pointer_routed;
	else if (IsEqualIID(iid, &IID_raven_IPointer)) *out = &self->pointer_token;
	else return E_NOINTERFACE;
	pointer_routed_addref_owner(self);
	return S_OK;
}
static ULONG WINAPI pointer_token_addref(pointer_token_iface *iface)
{ return pointer_routed_addref_owner(pointer_token_owner(iface)); }
static ULONG WINAPI pointer_token_release(pointer_token_iface *iface)
{ return pointer_routed_release_owner(pointer_token_owner(iface)); }
static HRESULT WINAPI pointer_token_get_iids(pointer_token_iface *iface, ULONG *count, IID **iids)
{ (void)iface; return pointer_routed_iids(count, iids); }
static HRESULT WINAPI pointer_token_get_class(pointer_token_iface *iface, HSTRING *out)
{
	raven_trace_note("raven-xaml: Pointer GetRuntimeClassName\n");
	static const WCHAR name[] = L"Windows.UI.Xaml.Input.Pointer";
	if (!out) return E_POINTER;
	return WindowsCreateString(name, ARRAYSIZE(name) - 1, out);
}
static HRESULT WINAPI pointer_token_get_trust(pointer_token_iface *iface, TrustLevel *out)
{ (void)iface; return pointer_routed_trust(out); }
static HRESULT WINAPI pointer_token_get_id(pointer_token_iface *iface, UINT32 *out)
{
	raven_trace_note("raven-xaml: Pointer get_PointerId\n");
	if (!out) return E_POINTER;
	__x_ABI_CWindows_CUI_CInput_CIPointerPoint *point = NULL;
	pointer_routed_args *self = pointer_token_owner(iface);
	HRESULT hr = self->core->lpVtbl->get_CurrentPoint(self->core, &point);
	if (FAILED(hr)) return hr;
	hr = point->lpVtbl->get_pointer_id(point, out);
	point->lpVtbl->Release(point);
	return hr;
}
static HRESULT WINAPI pointer_token_get_type(pointer_token_iface *iface, INT32 *out)
{
	raven_trace_note("raven-xaml: Pointer get_PointerDeviceType\n");
	if (!out) return E_POINTER;
	*out = PointerDeviceType_Mouse;
	return S_OK;
}
static HRESULT WINAPI pointer_token_get_contact(pointer_token_iface *iface, boolean *out)
{
	raven_trace_note("raven-xaml: Pointer get_IsInContact\n");
	if (!out) return E_POINTER;
	*out = FALSE;
	IPointerPoint *point = NULL;
	pointer_routed_args *self = pointer_token_owner(iface);
	HRESULT hr = self->core->lpVtbl->get_CurrentPoint(self->core, &point);
	if (FAILED(hr)) return hr;
	hr = point->lpVtbl->get_IsInContact(point, out);
	point->lpVtbl->Release(point);
	return hr;
}
static HRESULT WINAPI pointer_token_get_range(pointer_token_iface *iface, boolean *out)
{
	raven_trace_note("raven-xaml: Pointer get_IsInRange\n");
	if (!out) return E_POINTER;
	*out = FALSE;
	__x_ABI_CWindows_CUI_CInput_CIPointerPoint *point = NULL;
	__x_ABI_CWindows_CUI_CInput_CIPointerPointProperties *properties = NULL;
	pointer_routed_args *self = pointer_token_owner(iface);
	HRESULT hr = self->core->lpVtbl->get_CurrentPoint(self->core, &point);
	if (SUCCEEDED(hr)) hr = point->lpVtbl->get_Properties(point, &properties);
	if (SUCCEEDED(hr)) hr = properties->lpVtbl->get_IsInRange(properties, out);
	if (properties) properties->lpVtbl->Release(properties);
	if (point) point->lpVtbl->Release(point);
	return hr;
}
static const pointer_token_vtbl pointer_token_table = {
	pointer_token_qi, pointer_token_addref, pointer_token_release, pointer_token_get_iids,
	pointer_token_get_class, pointer_token_get_trust, pointer_token_get_id, pointer_token_get_type,
	pointer_token_get_contact, pointer_token_get_range
};

static pointer_routed_args *tapped_args_owner(tapped_args_iface *iface)
{ return CONTAINING_RECORD(iface, pointer_routed_args, tapped); }
static HRESULT WINAPI tapped_args_qi(tapped_args_iface *iface, REFIID iid, void **out)
{ return pointer_routed_query_owner(tapped_args_owner(iface), iid, out); }
static ULONG WINAPI tapped_args_addref(tapped_args_iface *iface)
{ return pointer_routed_addref_owner(tapped_args_owner(iface)); }
static ULONG WINAPI tapped_args_release(tapped_args_iface *iface)
{ return pointer_routed_release_owner(tapped_args_owner(iface)); }
static HRESULT WINAPI tapped_args_get_iids(tapped_args_iface *iface, ULONG *count, IID **iids)
{ (void)iface; return pointer_routed_iids(count, iids); }
static HRESULT WINAPI tapped_args_get_class(tapped_args_iface *iface, HSTRING *out)
{
	static const WCHAR name[] = L"Windows.UI.Xaml.Input.TappedRoutedEventArgs";
	(void)iface;
	if (!out) return E_POINTER;
	return WindowsCreateString(name, ARRAYSIZE(name) - 1, out);
}
static HRESULT WINAPI tapped_args_get_trust(tapped_args_iface *iface, TrustLevel *out)
{ (void)iface; return pointer_routed_trust(out); }
static HRESULT WINAPI tapped_args_get_device_type(tapped_args_iface *iface, INT32 *out)
{ (void)iface; if (!out) return E_POINTER; *out = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI tapped_args_get_handled(tapped_args_iface *iface, boolean *out)
{
	if (!out) return E_POINTER;
	*out = (boolean)tapped_args_owner(iface)->handled;
	return S_OK;
}
static HRESULT WINAPI tapped_args_put_handled(tapped_args_iface *iface, boolean value)
{ tapped_args_owner(iface)->handled = !!value; return S_OK; }
static HRESULT WINAPI tapped_args_get_position(tapped_args_iface *iface, IInspectable *relative_to, point1 *out)
{
	(void)relative_to; /* The renderer records untransformed DIP bounds; expose the same window-space point. */
	if (!out) return E_POINTER;
	*out = (point1){0};
	pointer_routed_args *self = tapped_args_owner(iface);
	__x_ABI_CWindows_CUI_CInput_CIPointerPoint *point = NULL;
	HRESULT hr = self->core ? self->core->lpVtbl->get_CurrentPoint(self->core, &point) : E_FAIL;
	if (SUCCEEDED(hr) && point) {
		hr = __x_ABI_CWindows_CUI_CInput_CIPointerPoint_get_Position(point, out);
		point->lpVtbl->Release(point);
	}
	return hr;
}
static const tapped_args_vtbl tapped_args_table = {
	tapped_args_qi, tapped_args_addref, tapped_args_release, tapped_args_get_iids,
	tapped_args_get_class, tapped_args_get_trust, tapped_args_get_device_type,
	tapped_args_get_handled, tapped_args_put_handled, tapped_args_get_position
};

static HRESULT WINAPI pointer_routed2_qi(pointer_iface *iface, REFIID iid, void **out)
{ return pointer_routed_query_owner(CONTAINING_RECORD(iface, pointer_routed_args, pointer_routed2), iid, out); }
static ULONG WINAPI pointer_routed2_addref(pointer_iface *iface)
{ return pointer_routed_addref_owner(CONTAINING_RECORD(iface, pointer_routed_args, pointer_routed2)); }
static ULONG WINAPI pointer_routed2_release(pointer_iface *iface)
{ return pointer_routed_release_owner(CONTAINING_RECORD(iface, pointer_routed_args, pointer_routed2)); }
static HRESULT WINAPI pointer_routed2_get_iids(pointer_iface *iface, ULONG *count, IID **iids)
{ (void)iface; return pointer_routed_iids(count, iids); }
static HRESULT WINAPI pointer_routed2_get_class(pointer_iface *iface, HSTRING *out)
{ (void)iface; return pointer_routed_class(out); }
static HRESULT WINAPI pointer_routed2_get_trust(pointer_iface *iface, TrustLevel *out)
{ (void)iface; return pointer_routed_trust(out); }
static HRESULT WINAPI pointer_routed2_get_generated(pointer_iface *iface, boolean *out)
{ if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static const pointer_routed2_vtbl pointer_routed2_table = {
	pointer_routed2_qi, pointer_routed2_addref, pointer_routed2_release, pointer_routed2_get_iids,
	pointer_routed2_get_class, pointer_routed2_get_trust, pointer_routed2_get_generated
};

__x_ABI_CWindows_CUI_CXaml_CInput_CIPointerRoutedEventArgs *raven_pointer_routed_args_create(pointer_args1 *core,
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *source)
{
	if (!core) return NULL;
	pointer_routed_args *self = ALLOC(sizeof *self);
	if (!self) return NULL;
	self->routed.lpVtbl = &routed_args_table;
	self->pointer_routed.lpVtbl = &pointer_routed_table;
	self->tapped.lpVtbl = &tapped_args_table;
	self->pointer_routed2.lpVtbl = &pointer_routed2_table;
	self->pointer_token.lpVtbl = &pointer_token_table;
	self->refs = 1;
	self->router_invoke_active = FALSE;
	self->core = core; core->lpVtbl->AddRef(core);
	self->source = source; if (source) source->lpVtbl->AddRef(source);
	InterlockedIncrement(&raven_xaml_objects);
	return (__x_ABI_CWindows_CUI_CXaml_CInput_CIPointerRoutedEventArgs *)&self->pointer_routed;
}

void raven_pointer_routed_args_begin_invoke(
	__x_ABI_CWindows_CUI_CXaml_CInput_CIPointerRoutedEventArgs *args)
{
	if (!args)
		return;
	pointer_routed_args *self = CONTAINING_RECORD((pointer_routed_iface *)args, pointer_routed_args, pointer_routed);
	InterlockedExchange(&self->router_invoke_active, TRUE);
	pointer_routed_addref_owner(self);
	char note[160];
	wsprintfA(note, "raven-xaml: routed args invoke begin owner=%p refs=%ld\n", self, (long)self->refs);
	raven_trace_note(note);
}

void raven_pointer_routed_args_router_release(
	__x_ABI_CWindows_CUI_CXaml_CInput_CIPointerRoutedEventArgs *args)
{
	if (!args)
		return;
	pointer_routed_args *self = CONTAINING_RECORD((pointer_routed_iface *)args, pointer_routed_args, pointer_routed);
	InterlockedExchange(&self->router_invoke_active, FALSE);
	pointer_routed_release_owner(self);
}

/* One recorded element rectangle of the latest render pass. The element is held by its IUnknown, the one identity every part
 * of the object answers, and by a reference for as long as the geometry lists it. */
struct input_hit {
	IUnknown *element;
	float x, y, width, height;
};

enum input_event {
	INPUT_ENTERED, INPUT_EXITED, INPUT_MOVED, INPUT_PRESSED, INPUT_RELEASED, INPUT_WHEEL, INPUT_CAPTURE_LOST, INPUT_CLOSED
};

/* One hosted tree per window: the recorded geometry, the elements currently under the pointer, and the pressed element. */
struct input_root {
	core_window *window;
	struct input_hit *hits;
	UINT32 count, capacity;
	IUnknown **hovered; /* in paint order, each element by reference */
	UINT32 hover_count;
	IUnknown *pressed;
	IUnknown *element; /* the hosted tree's identity, to recognize a re-hosting of the same tree */
	struct input_pointer_handler *handlers[INPUT_CLOSED];
	struct input_closed_handler *closed;
	EventRegistrationToken tokens[INPUT_CLOSED + 1];
	struct input_root *next;
};

struct input_pointer_handler {
	const __FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgsVtbl *lpVtbl;
	LONG refs;
	struct input_root *root;
	enum input_event event;
};

struct input_closed_handler {
	const __FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgsVtbl *lpVtbl;
	LONG refs;
	struct input_root *root;
};

static struct input_root *input_roots;
/* Bumped whenever a root is torn down: a handler that closes the window mid-dispatch frees the root this dispatch is walking,
 * so every delivery is followed by a generation check before the next access. */
static LONG input_generation;

static void input_dispatch(struct input_root *root, enum input_event event, pointer_args1 *args);
static void input_detach(struct input_root *root);

static struct input_root *root_of(core_window *window)
{
	for (struct input_root *root = input_roots; root; root = root->next)
		if (root->window == window)
			return root;
	return NULL;
}

static IUnknown *element_identity(IInspectable *element)
{
	IUnknown *unknown = NULL;
	if (element)
		element->lpVtbl->QueryInterface(element, &IID_IUnknown, (void **)&unknown);
	return unknown;
}

static BOOL hit_contains(const struct input_hit *hit, const point1 *position)
{
	return position->X >= hit->x && position->X < hit->x + hit->width &&
		position->Y >= hit->y && position->Y < hit->y + hit->height;
}

/* An element is hit-testable unless its IUIElement says otherwise; the page and frame wrappers do not answer IUIElement and
 * count as visible (they cannot receive a routed event, they only sit in the recorded geometry). */
static boolean hit_visible(const struct input_hit *hit)
{
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *ui = NULL;
	boolean visible = TRUE;
	if (SUCCEEDED(hit->element->lpVtbl->QueryInterface(hit->element, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement,
		(void **)&ui)) && ui) {
		ui->lpVtbl->get_IsHitTestVisible(ui, (uint64_t)(uintptr_t)&visible);
		ui->lpVtbl->Release(ui);
	}
	return visible;
}

/* A Button has element-specific press/release behavior. Prefer it over the later-recorded full-screen
 * Frame/background rectangles; those containers are painted after their children in the render pass. */
static boolean hit_has_pointer_behavior(const struct input_hit *hit)
{
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *ui = NULL;
	boolean has_behavior = FALSE;
	if (SUCCEEDED(hit->element->lpVtbl->QueryInterface(hit->element,
		&IID__x_ABI_CWindows_CUI_CXaml_CIUIElement, (void **)&ui)) && ui) {
		has_behavior = ((struct element_ui *)ui)->behavior != NULL;
		ui->lpVtbl->Release(ui);
	}
	return has_behavior;
}

/* The best actionable hit: pointer behaviors win over containing layout/background elements, then the smallest
 * containing rectangle wins. The renderer records some parents after their children, so reverse paint order alone
 * can choose a full-screen Frame over the 180x100 button underneath the pointer. */
static struct input_hit *hit_test(struct input_root *root, const point1 *position)
{
	struct input_hit *best = NULL;
	UINT32 best_index = UINT32_MAX;
	double best_area = 0;
	boolean best_behavior = FALSE;
	char diagnostic[8192];
	int used = wsprintfA(diagnostic,
		"raven-xaml: hitmap point=%ld,%ld count=%u entries:",
		(LONG)(position->X * 100), (LONG)(position->Y * 100), (unsigned)root->count);
	for (UINT32 index = root->count; index > 0; --index) {
		struct input_hit *hit = &root->hits[index - 1];
		boolean contains = hit->element ? hit_contains(hit, position) : FALSE;
		boolean visible = contains ? hit_visible(hit) : FALSE;
		boolean behavior = contains && visible ? hit_has_pointer_behavior(hit) : FALSE;
		if (hit->element) {
			if (used < (int)sizeof diagnostic - 100)
				used += wsprintfA(diagnostic + used, " %u:%ld,%ld,%ld,%ld,%u,%u",
					(unsigned)(index - 1), (LONG)(hit->x * 100), (LONG)(hit->y * 100),
					(LONG)(hit->width * 100), (LONG)(hit->height * 100),
					(unsigned)contains, (unsigned)visible);
		}
		double area = (double)hit->width * (double)hit->height;
		if (hit->element && contains && visible && (!best || (behavior && !best_behavior) ||
			(behavior == best_behavior && (area < best_area || (area == best_area && index - 1 > best_index))))) {
			best = hit;
			best_index = index - 1;
			best_area = area;
			best_behavior = behavior;
		}
	}
	if (used < (int)sizeof diagnostic - 100)
		wsprintfA(diagnostic + used, " chosen=%u\n", (unsigned)best_index);
	raven_trace_note(diagnostic);
	return best;
}

static int hovered_contains(IUnknown **set, UINT32 count, IUnknown *element)
{
	for (UINT32 index = 0; index < count; ++index)
		if (set[index] == element)
			return 1;
	return 0;
}

/* Rebuild the hover set for the position and deliver the transitions: Exited for the elements the pointer left and Entered for
 * the ones it reached, both topmost first. The set borrows nothing: each member is held by reference for as long as it
 * hovers, because a handler can re-render (and so clear the recorded geometry) at any point. */
static void hover_update(struct input_root *root, const point1 *position, pointer_args1 *args, LONG generation)
{
	IUnknown **fresh = NULL;
	UINT32 fresh_count = 0;
	if (root->count) {
		fresh = ALLOC((size_t)root->count * sizeof *fresh);
		if (!fresh)
			return; /* keep the previous hover set; the next event rebuilds it */
		for (UINT32 index = 0; index < root->count; ++index) {
			struct input_hit *hit = &root->hits[index];
			if (hit->element && hit_contains(hit, position) && hit_visible(hit))
				fresh[fresh_count++] = hit->element;
		}
	}
	for (UINT32 index = root->hover_count; index > 0; --index) {
		if (hovered_contains(fresh, fresh_count, root->hovered[index - 1]))
			continue;
		raven_xaml_element_pointer((IInspectable *)root->hovered[index - 1], RAVEN_ELEMENT_POINTER_EXITED, args);
		if (input_generation != generation) {
			FREE(fresh);
			return;
		}
		IUnknown_Release(root->hovered[index - 1]);
	}
	for (UINT32 index = fresh_count; index > 0; --index) {
		if (hovered_contains(root->hovered, root->hover_count, fresh[index - 1]))
			continue;
		IUnknown_AddRef(fresh[index - 1]);
		raven_xaml_element_pointer((IInspectable *)fresh[index - 1], RAVEN_ELEMENT_POINTER_ENTERED, args);
		if (input_generation != generation) {
			IUnknown_Release(fresh[index - 1]);
			FREE(fresh);
			return;
		}
	}
	if (root->hovered)
		FREE(root->hovered);
	root->hovered = fresh;
	root->hover_count = fresh_count;
}

/* The bubbling pass: the chain members receive the instance handlers only (raven_xaml_element_bubble), immediate parent
 * first, each held by its own reference across the deliveries because a handler can re-render — and so clear the recorded
 * geometry the chain was read from — at any point. The routed args carry no Handled property, so the pass cannot be stopped:
 * a handler's return value or failure ends nothing, the whole chain runs unless the root itself dies mid-pass. */
static void input_bubble_chain(enum raven_element_pointer kind, IUnknown **chain, UINT32 count, pointer_args1 *args,
	IInspectable *original_source, LONG generation)
{
	for (UINT32 index = 0; index < count; ++index) {
		raven_xaml_element_bubble((IInspectable *)chain[index], kind, original_source, args);
		if (input_generation != generation)
			break; /* the root died mid-pass; the chain references are the walker's own and released there */
	}
}

/* The bubbling chain of an event whose target is the element under the pointer (pressed, wheel, and a release without a
 * pressed element): the recorded elements that also contain the position, taken in reverse paint order — the first
 * containing element after the target is its immediate parent, the last is the root. The flat projection has no tree to
 * walk, so the containment chain stands in for ancestry: an overlapping sibling painted before the target would receive
 * the pass too, the same trade the hover set already makes. */
static void input_bubble_geometry(struct input_root *root, const IUnknown *target, enum raven_element_pointer kind,
	const point1 *position, pointer_args1 *args, LONG generation)
{
	IUnknown **chain = NULL;
	UINT32 count = 0;
	int past_target = FALSE;
	if (!root->count)
		return;
	chain = ALLOC((size_t)root->count * sizeof *chain);
	if (!chain)
		return; /* no chain, no pass: the target's own delivery already ran */
	for (UINT32 index = root->count; index > 0; --index) {
		struct input_hit *hit = &root->hits[index - 1];
		if (!hit->element || !hit_contains(hit, position) || !hit_visible(hit))
			continue;
		if (!past_target) {
			/* The target delivered already; the chain starts at its immediate parent. */
			if (hit->element == target)
				past_target = TRUE;
			continue;
		}
		IUnknown_AddRef(hit->element);
		chain[count++] = hit->element;
	}
	input_bubble_chain(kind, chain, count, args, (IInspectable *)target, generation);
	for (UINT32 index = 0; index < count; ++index)
		IUnknown_Release(chain[index]);
	FREE(chain);
}

/* The bubbling chain of a release of a pressed element: read from the hover set, which holds every element containing the
 * position in paint order, so the members before the pressed element are its chain, closest first. A pressed element that
 * no longer hovers has no walkable chain — the flat geometry has no tree to walk — so it receives the release alone and
 * nothing bubbles. */
static void input_bubble_hovered(struct input_root *root, UINT32 pressed_index,
	enum raven_element_pointer kind, pointer_args1 *args, LONG generation)
{
	IUnknown **chain = NULL;
	UINT32 count = 0;
	if (!pressed_index)
		return; /* the pressed element is the root: nothing above it */
	chain = ALLOC((size_t)pressed_index * sizeof *chain);
	if (!chain)
		return;
	for (UINT32 index = pressed_index; index > 0; --index) {
		IUnknown_AddRef(root->hovered[index - 1]);
		chain[count++] = root->hovered[index - 1];
	}
	input_bubble_chain(kind, chain, count, args, (IInspectable *)root->hovered[pressed_index], generation);
	for (UINT32 index = 0; index < count; ++index)
		IUnknown_Release(chain[index]);
	FREE(chain);
}

static void input_dispatch(struct input_root *root, enum input_event event, pointer_args1 *args)
{
	const LONG generation = input_generation;
	point1 position = {0, 0};
	{
		char note[128];
		wsprintfA(note, "raven-xaml: input dispatch begin event=%u hits=%u\n", (unsigned)event, root->count);
		raven_trace_note(note);
	}
	if (event != INPUT_CAPTURE_LOST) {
		IPointerPoint *point = NULL;
		if (FAILED(IPointerEventArgs_get_CurrentPoint(args, &point)) || !point) {
			raven_trace_note("raven-xaml: input current point failed\n");
			return;
		}
		IPointerPoint_get_Position(point, &position);
		IPointerPoint_Release(point);
	}
	{
		char note[160];
		wsprintfA(note, "raven-xaml: input dispatch point event=%u at=%.1f,%.1f\n", (unsigned)event, position.X, position.Y);
		raven_trace_note(note);
	}
	switch (event) {
	case INPUT_ENTERED:
	case INPUT_MOVED:
		hover_update(root, &position, args, generation);
		if (input_generation != generation || event != INPUT_MOVED || !root->hover_count)
			break;
		/* The topmost hovered element receives the move; the set is in paint order. */
		raven_xaml_element_pointer((IInspectable *)root->hovered[root->hover_count - 1],
			RAVEN_ELEMENT_POINTER_MOVED, args);
		break;
	case INPUT_PRESSED: {
		struct input_hit *hit = hit_test(root, &position);
		if (!hit) {
			raven_trace_note("raven-xaml: input pressed hit=none\n");
			break;
		}
		{
			char note[128];
			wsprintfA(note, "raven-xaml: input pressed hit=%p\n", hit->element);
			raven_trace_note(note);
		}
		IUnknown *target = hit->element;
		IUnknown_AddRef(target);
		raven_xaml_element_pointer((IInspectable *)target, RAVEN_ELEMENT_POINTER_PRESSED, args);
		if (input_generation != generation) {
			IUnknown_Release(target);
			break;
		}
		if (root->pressed)
			IUnknown_Release(root->pressed);
		root->pressed = target; /* the press holds the target until the release */
		/* The press bubbles through the containment chain under the target, immediate parent first; the target's own
		 * behavior (a button's IsPressed/Click tracking) ran with its delivery and never runs on the chain. */
		input_bubble_geometry(root, target, RAVEN_ELEMENT_POINTER_PRESSED, &position, args, generation);
		break;
	}
	case INPUT_RELEASED: {
		IUnknown *target = root->pressed;
		UINT32 pressed_index = 0;
		int from_press = FALSE;
		if (target) {
			root->pressed = NULL; /* take the reference over before delivering */
			from_press = TRUE;
			/* The chain to bubble through is the pressed element's, read from the hover set before any delivery — a
			 * handler can re-render, which rewrites the recorded geometry, though not the hover set. A pressed element
			 * that no longer hovers is delivered alone: without a tree to walk its chain is unknown, so nothing bubbles. */
			while (pressed_index < root->hover_count && root->hovered[pressed_index] != target)
				++pressed_index;
		} else {
			struct input_hit *hit = hit_test(root, &position);
			target = hit ? hit->element : NULL;
			if (target)
				IUnknown_AddRef(target);
		}
		if (target) {
			raven_xaml_element_pointer((IInspectable *)target, RAVEN_ELEMENT_POINTER_RELEASED, args);
			if (input_generation == generation) {
				if (from_press) {
					/* The hover set is in paint order, so the members before the pressed element are its chain; the
					 * element is the root (or no longer hovered) when the index sits at the end of the set. */
					if (pressed_index < root->hover_count) {
						input_bubble_hovered(root, pressed_index, RAVEN_ELEMENT_POINTER_RELEASED, args, generation);
						if (input_generation == generation) {
							raven_xaml_element_pointer((IInspectable *)target, RAVEN_ELEMENT_TAPPED, args);
							if (input_generation == generation)
								input_bubble_hovered(root, pressed_index, RAVEN_ELEMENT_TAPPED, args, generation);
						}
					}
				} else {
					/* A release without a pressed element routes like a press: the element under the pointer, then
					 * its containment chain. */
					input_bubble_geometry(root, target, RAVEN_ELEMENT_POINTER_RELEASED, &position, args, generation);
				}
			}
			IUnknown_Release(target);
		}
		break;
	}
	case INPUT_WHEEL: {
		struct input_hit *hit = hit_test(root, &position);
		if (hit) {
			IUnknown *target = hit->element;
			IUnknown_AddRef(target);
			raven_xaml_element_pointer((IInspectable *)target, RAVEN_ELEMENT_POINTER_WHEEL, args);
			if (input_generation == generation)
				input_bubble_geometry(root, target, RAVEN_ELEMENT_POINTER_WHEEL, &position, args, generation);
			IUnknown_Release(target);
		}
		break;
	}
	case INPUT_EXITED:
		for (UINT32 index = root->hover_count; index > 0; --index) {
			IUnknown *element = root->hovered[index - 1];
			raven_xaml_element_pointer((IInspectable *)element, RAVEN_ELEMENT_POINTER_EXITED, args);
			if (input_generation != generation)
				return; /* the detach released the rest of the set */
			IUnknown_Release(element);
		}
		root->hover_count = 0;
		break;
	case INPUT_CAPTURE_LOST:
		if (root->pressed) {
			IUnknown *target = root->pressed;
			root->pressed = NULL;
			raven_xaml_element_pointer((IInspectable *)target, RAVEN_ELEMENT_POINTER_CAPTURE_LOST, args);
			IUnknown_Release(target);
		}
		break;
	case INPUT_CLOSED:
		input_detach(root);
		break;
	}
}

static HRESULT WINAPI pointer_handler_query(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgs *This,
	REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!IsEqualIID(iid, &IID_IUnknown) &&
		!IsEqualIID(iid, &IID___FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgs))
		return E_NOINTERFACE;
	*out = This;
	InterlockedIncrement(&((struct input_pointer_handler *)This)->refs);
	return S_OK;
}
static ULONG WINAPI pointer_handler_addref(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgs *This)
{
	return (ULONG)InterlockedIncrement(&((struct input_pointer_handler *)This)->refs);
}
static ULONG WINAPI pointer_handler_release(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgs *This)
{
	struct input_pointer_handler *handler = (struct input_pointer_handler *)This;
	const LONG refs = InterlockedDecrement(&handler->refs);
	if (!refs) {
		FREE(handler);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI pointer_handler_invoke(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgs *This,
	ICoreWindow *window, IPointerEventArgs *args)
{
	struct input_pointer_handler *handler = (struct input_pointer_handler *)This;
	(void)window;
	{
		char note[128];
		wsprintfA(note, "raven-xaml: pointer handler begin event=%u\n", (unsigned)handler->event);
		raven_trace_note(note);
	}
	input_dispatch(handler->root, handler->event, args);
	raven_trace_note("raven-xaml: pointer handler end\n");
	/* An element handler failing must not fail the CoreWindow's own dispatch; the routing never propagates errors. */
	return S_OK;
}
static const __FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CPointerEventArgsVtbl input_pointer_table = {
	pointer_handler_query, pointer_handler_addref, pointer_handler_release, pointer_handler_invoke
};

static HRESULT WINAPI closed_handler_query(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgs *This,
	REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!IsEqualIID(iid, &IID_IUnknown) &&
		!IsEqualIID(iid, &IID___FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgs))
		return E_NOINTERFACE;
	*out = This;
	InterlockedIncrement(&((struct input_closed_handler *)This)->refs);
	return S_OK;
}
static ULONG WINAPI closed_handler_addref(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgs *This)
{
	return (ULONG)InterlockedIncrement(&((struct input_closed_handler *)This)->refs);
}
static ULONG WINAPI closed_handler_release(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgs *This)
{
	struct input_closed_handler *handler = (struct input_closed_handler *)This;
	const LONG refs = InterlockedDecrement(&handler->refs);
	if (!refs) {
		FREE(handler);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI closed_handler_invoke(__FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgs *This,
	ICoreWindow *window, ICoreWindowEventArgs *args)
{
	struct input_closed_handler *handler = (struct input_closed_handler *)This;
	(void)window;
	(void)args;
	input_detach(handler->root);
	return S_OK;
}
static const __FITypedEventHandler_2_Windows__CUI__CCore__CCoreWindow_Windows__CUI__CCore__CCoreWindowEventArgsVtbl input_closed_table = {
	closed_handler_query, closed_handler_addref, closed_handler_release, closed_handler_invoke
};

static struct input_pointer_handler *input_handler_create(struct input_root *root, enum input_event event)
{
	struct input_pointer_handler *handler = ALLOC(sizeof *handler);
	if (!handler)
		return NULL;
	handler->lpVtbl = &input_pointer_table;
	handler->refs = 1;
	handler->root = root;
	handler->event = event;
	InterlockedIncrement(&raven_xaml_objects);
	return handler;
}

static void input_unsubscribe(struct input_root *root)
{
	for (int event = 0; event < INPUT_CLOSED; ++event) {
		struct input_pointer_handler *handler = root->handlers[event];
		if (!handler)
			continue;
		root->handlers[event] = NULL;
		switch (event) {
		case INPUT_ENTERED: ICoreWindow_remove_PointerEntered(root->window, root->tokens[event]); break;
		case INPUT_EXITED: ICoreWindow_remove_PointerExited(root->window, root->tokens[event]); break;
		case INPUT_MOVED: ICoreWindow_remove_PointerMoved(root->window, root->tokens[event]); break;
		case INPUT_PRESSED: ICoreWindow_remove_PointerPressed(root->window, root->tokens[event]); break;
		case INPUT_RELEASED: ICoreWindow_remove_PointerReleased(root->window, root->tokens[event]); break;
		case INPUT_WHEEL: ICoreWindow_remove_PointerWheelChanged(root->window, root->tokens[event]); break;
		case INPUT_CAPTURE_LOST: ICoreWindow_remove_PointerCaptureLost(root->window, root->tokens[event]); break;
		default: break;
		}
		handler->lpVtbl->Release((void *)handler);
	}
	if (root->closed) {
		struct input_closed_handler *handler = root->closed;
		root->closed = NULL;
		ICoreWindow_remove_Closed(root->window, root->tokens[INPUT_CLOSED]);
		handler->lpVtbl->Release((void *)handler);
	}
}

/* Unsubscribe and drop everything the root holds. Runs on the UI thread, either from the window's Closed dispatch or from a
 * re-hosting; the generation bump tells the dispatch that is walking this root to stop touching it. */
static void input_detach(struct input_root *root)
{
	struct input_root **link = &input_roots;
	InterlockedIncrement(&input_generation);
	while (*link && *link != root)
		link = &(*link)->next;
	if (*link == root)
		*link = root->next;
	input_unsubscribe(root);
	if (root->hovered) {
		for (UINT32 index = 0; index < root->hover_count; ++index)
			IUnknown_Release(root->hovered[index]);
		FREE(root->hovered);
	}
	if (root->pressed)
		IUnknown_Release(root->pressed);
	if (root->element)
		IUnknown_Release(root->element);
	if (root->hits) {
		for (UINT32 index = 0; index < root->count; ++index)
			if (root->hits[index].element)
				IUnknown_Release(root->hits[index].element);
		FREE(root->hits);
	}
	ICoreWindow_Release(root->window);
	FREE(root);
	InterlockedDecrement(&raven_xaml_objects);
}

void raven_input_begin(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window)
{
	struct input_root *root = window ? root_of(window) : NULL;
	if (!root)
		return;
	for (UINT32 index = 0; index < root->count; ++index)
		if (root->hits[index].element)
			IUnknown_Release(root->hits[index].element);
	root->count = 0;
}

void raven_input_record(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, IInspectable *element,
	float x, float y, float width, float height)
{
	static LONG button_record_traces;
	struct input_root *root;
	IUnknown *identity;
	if (!window || !element)
		return;
	root = root_of(window);
	if (!root)
		return;
	identity = element_identity(element);
	if (!identity)
		return;
	if (root->count == root->capacity) {
		const UINT32 capacity = root->capacity ? root->capacity * 2 : 16;
		struct input_hit *hits = ALLOC((size_t)capacity * sizeof *hits);
		if (!hits) {
			IUnknown_Release(identity);
			return;
		}
		if (root->hits) {
			for (UINT32 index = 0; index < root->count; ++index)
				hits[index] = root->hits[index];
			FREE(root->hits);
		}
		root->hits = hits;
		root->capacity = capacity;
	}
	root->hits[root->count].element = identity;
	root->hits[root->count].x = x;
	root->hits[root->count].y = y;
	root->hits[root->count].width = width;
	root->hits[root->count].height = height;
	{
		HSTRING class_name = NULL;
		if (SUCCEEDED(IInspectable_GetRuntimeClassName(element, &class_name)) && class_name) {
			const WCHAR *name = WindowsGetStringRawBuffer(class_name, NULL);
			if (name && lstrcmpW(name, L"Windows.UI.Xaml.Controls.Button") == 0 &&
				InterlockedIncrement(&button_record_traces) <= 8) {
				char note[192];
				const boolean behavior = hit_has_pointer_behavior(&root->hits[root->count]);
				wsprintfA(note, "raven-xaml: Button hit record rect=%ld,%ld,%ld,%ld behavior=%u owner=%08lx%08lx\n",
					(LONG)(x * 100), (LONG)(y * 100), (LONG)(width * 100), (LONG)(height * 100), (unsigned)behavior,
					(unsigned long)((uintptr_t)element >> 32), (unsigned long)(uintptr_t)element);
				raven_trace_note(note);
			}
			WindowsDeleteString(class_name);
		}
	}
	++root->count;
}

HRESULT raven_input_hosted(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, IInspectable *element)
{
	struct input_root *root;
	IUnknown *identity;
	if (!window)
		return E_POINTER;
	root = root_of(window);
	if (root) {
		/* The same tree hosted again keeps its subscription; anything else replaces it. */
		int same = FALSE;
		identity = element_identity(element);
		if (identity) {
			same = root->element == identity;
			IUnknown_Release(identity);
		}
		if (same)
			return S_OK;
		input_detach(root);
	}
	if (!element)
		return S_OK;
	root = ALLOC(sizeof *root);
	if (!root)
		return E_OUTOFMEMORY;
	root->window = window;
	ICoreWindow_AddRef(window);
	root->hits = NULL;
	root->count = 0;
	root->capacity = 0;
	root->hovered = NULL;
	root->hover_count = 0;
	root->pressed = NULL;
	root->element = element_identity(element);
	root->next = input_roots;
	input_roots = root;
	InterlockedIncrement(&raven_xaml_objects);
	for (int event = 0; event < INPUT_CLOSED; ++event)
		root->handlers[event] = NULL;
	root->closed = NULL;
	/* One subscription per hosted tree, through the CoreWindow's own event surface. */
	for (int event = 0; event < INPUT_CLOSED; ++event) {
		struct input_pointer_handler *handler = input_handler_create(root, (enum input_event)event);
		HRESULT result;
		if (!handler) {
			result = E_OUTOFMEMORY;
			input_detach(root);
			return result;
		}
		root->handlers[event] = handler;
		switch (event) {
		case INPUT_ENTERED: result = ICoreWindow_add_PointerEntered(window, (void *)handler, &root->tokens[event]); break;
		case INPUT_EXITED: result = ICoreWindow_add_PointerExited(window, (void *)handler, &root->tokens[event]); break;
		case INPUT_MOVED: result = ICoreWindow_add_PointerMoved(window, (void *)handler, &root->tokens[event]); break;
		case INPUT_PRESSED: result = ICoreWindow_add_PointerPressed(window, (void *)handler, &root->tokens[event]); break;
		case INPUT_RELEASED: result = ICoreWindow_add_PointerReleased(window, (void *)handler, &root->tokens[event]); break;
		case INPUT_WHEEL: result = ICoreWindow_add_PointerWheelChanged(window, (void *)handler, &root->tokens[event]); break;
		default: result = ICoreWindow_add_PointerCaptureLost(window, (void *)handler, &root->tokens[event]); break;
		}
		if (result != S_OK) {
			input_detach(root);
			return result;
		}
	}
	{
		struct input_closed_handler *handler = ALLOC(sizeof *handler);
		HRESULT result;
		if (!handler) {
			input_detach(root);
			return E_OUTOFMEMORY;
		}
		handler->lpVtbl = &input_closed_table;
		handler->refs = 1;
		handler->root = root;
		InterlockedIncrement(&raven_xaml_objects);
		root->closed = handler;
		result = ICoreWindow_add_Closed(window, (void *)handler, &root->tokens[INPUT_CLOSED]);
		if (result != S_OK) {
			input_detach(root);
			return result;
		}
	}
	return S_OK;
}

BOOL raven_input_element_contains(IInspectable *element, const __x_ABI_CWindows_CFoundation_CPoint *position)
{
	IUnknown *identity;
	BOOL contained = FALSE;
	if (!element || !position)
		return FALSE;
	identity = element_identity(element);
	if (!identity)
		return FALSE;
	for (struct input_root *root = input_roots; root && !contained; root = root->next)
		for (UINT32 index = 0; index < root->count; ++index)
			if (root->hits[index].element == identity && hit_contains(&root->hits[index], position)) {
				contained = TRUE;
				break;
			}
	IUnknown_Release(identity);
	return contained;
}

/* FocusManager statics6 owns process-wide event registrations. The current input
 * router does not yet model keyboard focus, so it cannot deliver these events. */
static const IID focus_statics6_iid = {0x3546a1b6,0x20bf,0x5007,{0x92,0x9d,0xe6,0xd3,0x2e,0x16,0xaf,0xe4}};
static const WCHAR focus_name[] = L"Windows.UI.Xaml.Input.FocusManager";
static IActivationFactory focus_factory;
struct focus_statics6_vtbl {
	HRESULT (WINAPI *query)(void *, REFIID, void **);
	ULONG (WINAPI *addref)(void *), (WINAPI *release)(void *);
	HRESULT (WINAPI *iids)(void *, ULONG *, IID **), (WINAPI *name)(void *, HSTRING *), (WINAPI *trust)(void *, TrustLevel *);
	HRESULT (WINAPI *add_got)(void *, IUnknown *, EventRegistrationToken *), (WINAPI *remove_got)(void *, EventRegistrationToken);
	HRESULT (WINAPI *add_lost)(void *, IUnknown *, EventRegistrationToken *), (WINAPI *remove_lost)(void *, EventRegistrationToken);
	HRESULT (WINAPI *add_getting)(void *, IUnknown *, EventRegistrationToken *), (WINAPI *remove_getting)(void *, EventRegistrationToken);
	HRESULT (WINAPI *add_losing)(void *, IUnknown *, EventRegistrationToken *), (WINAPI *remove_losing)(void *, EventRegistrationToken);
};
struct focus_statics6 { const struct focus_statics6_vtbl *lpVtbl; };
static struct focus_statics6 focus_statics;
static struct raven_event_list focus_events[4];
static INIT_ONCE focus_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK focus_initialize(PINIT_ONCE once, PVOID parameter, PVOID *context)
{
	(void)once; (void)parameter; (void)context;
	for (int i=0; i<4; ++i) InitializeCriticalSection(&focus_events[i].lock);
	return TRUE;
}
static HRESULT WINAPI focus_query(void *self, REFIID iid, void **out)
{
	(void)self;
	if (!out) return E_POINTER;
	*out=NULL;
	if (IsEqualIID(iid,&IID_IUnknown) || IsEqualIID(iid,&IID_IInspectable) || IsEqualIID(iid,&IID_IActivationFactory) || IsEqualIID(iid,&IID_IAgileObject)) *out=&focus_factory;
	else if (IsEqualIID(iid,&focus_statics6_iid)) *out=&focus_statics;
	else return E_NOINTERFACE;
	return S_OK;
}
static ULONG WINAPI focus_addref(void *self) { (void)self; return 2; }
static ULONG WINAPI focus_release(void *self) { (void)self; return 1; }
static HRESULT WINAPI focus_iids(void *self, ULONG *count, IID **out) { (void)self; if (!count || !out) return E_POINTER; *count=0; *out=NULL; return S_OK; }
static HRESULT WINAPI focus_get_name(void *self, HSTRING *out) { (void)self; if (!out) return E_POINTER; return WindowsCreateString(focus_name,ARRAYSIZE(focus_name)-1,out); }
static HRESULT WINAPI focus_trust(void *self, TrustLevel *out) { (void)self; if (!out) return E_POINTER; *out=BaseTrust; return S_OK; }
static HRESULT WINAPI focus_activate(IActivationFactory *self,IInspectable **out) { (void)self; if (!out) return E_POINTER; *out=NULL; return E_NOTIMPL; }
#define FOCUS_EVENT(n,i) \
static HRESULT WINAPI focus_add_##n(void *self,IUnknown *handler,EventRegistrationToken *token) { (void)self; return raven_event_add(&focus_events[i],handler,token); } \
static HRESULT WINAPI focus_remove_##n(void *self,EventRegistrationToken token) { (void)self; return raven_event_remove(&focus_events[i],token); }
FOCUS_EVENT(got,0) FOCUS_EVENT(lost,1) FOCUS_EVENT(getting,2) FOCUS_EVENT(losing,3)
#undef FOCUS_EVENT
static const struct focus_statics6_vtbl focus_statics_table = {focus_query,focus_addref,focus_release,focus_iids,focus_get_name,focus_trust,
	focus_add_got,focus_remove_got,focus_add_lost,focus_remove_lost,focus_add_getting,focus_remove_getting,focus_add_losing,focus_remove_losing};
static struct focus_statics6 focus_statics = {&focus_statics_table};
static const IActivationFactoryVtbl focus_factory_table = {(void *)focus_query,(void *)focus_addref,(void *)focus_release,(void *)focus_iids,(void *)focus_get_name,(void *)focus_trust,focus_activate};
static IActivationFactory focus_factory = {&focus_factory_table};
HRESULT raven_focus_manager_factory(HSTRING key,IActivationFactory **out)
{
	UINT32 length=0; const WCHAR *text=WindowsGetStringRawBuffer(key,&length);
	if (!out) return E_POINTER;
	*out=NULL;
	if (length!=ARRAYSIZE(focus_name)-1 || CompareStringOrdinal(text,length,focus_name,-1,FALSE)!=CSTR_EQUAL) return CLASS_E_CLASSNOTAVAILABLE;
	InitOnceExecuteOnce(&focus_once,focus_initialize,NULL,NULL);
	*out=&focus_factory;
	return S_OK;
}
