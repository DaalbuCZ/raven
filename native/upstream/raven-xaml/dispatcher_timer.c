/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
#define CINTERFACE
#define COBJMACROS
#define INITGUID
#define WIN32_LEAN_AND_MEAN
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Foundation
#include <windows.h>
#include <windows.foundation.h>
#include <windows.system.h>
#include <winstring.h>
#include "xaml_internal.h"
#include "dispatcher_queue.h"
#include "dispatcher_timer.h"
#include "events.h"

#define ALLOC(size) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define FREE(block) HeapFree(GetProcessHeap(), 0, (block))

typedef __x_ABI_CWindows_CFoundation_CTimeSpan timer_timespan;
typedef __x_ABI_CWindows_CSystem_CIDispatcherQueueTimer queue_timer;
typedef __x_ABI_CWindows_CSystem_CIDispatcherQueue queue_iface;
typedef __FIEventHandler_1_IInspectable tick_handler;
typedef __FITypedEventHandler_2_Windows__CSystem__CDispatcherQueueTimer_IInspectable queue_tick_handler;

static const WCHAR class_name[] = L"Windows.UI.Xaml.DispatcherTimer";
static const IID timer_iid = {0xd160ce46, 0xcd22, 0x4f5f, {0x8c,0x97,0x40,0xe6,0x1d,0xa3,0xe2,0xdc}};
static const IID timer_factory_iid = {0xe9961e6e, 0x3626, 0x403a, {0xaf,0xe0,0x04,0x0d,0x58,0x16,0x56,0x32}};

typedef struct dispatcher_timer dispatcher_timer;
typedef struct timer_factory_iface timer_factory_iface;

struct dispatcher_timer_vtbl {
	HRESULT (WINAPI *QueryInterface)(dispatcher_timer *, REFIID, void **);
	ULONG (WINAPI *AddRef)(dispatcher_timer *);
	ULONG (WINAPI *Release)(dispatcher_timer *);
	HRESULT (WINAPI *GetIids)(dispatcher_timer *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(dispatcher_timer *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(dispatcher_timer *, TrustLevel *);
	HRESULT (WINAPI *get_Interval)(dispatcher_timer *, timer_timespan *);
	HRESULT (WINAPI *put_Interval)(dispatcher_timer *, timer_timespan);
	HRESULT (WINAPI *get_IsEnabled)(dispatcher_timer *, boolean *);
	HRESULT (WINAPI *add_Tick)(dispatcher_timer *, tick_handler *, EventRegistrationToken *);
	HRESULT (WINAPI *remove_Tick)(dispatcher_timer *, EventRegistrationToken);
	HRESULT (WINAPI *Start)(dispatcher_timer *);
	HRESULT (WINAPI *Stop)(dispatcher_timer *);
};
struct dispatcher_timer { const struct dispatcher_timer_vtbl *lpVtbl; };

struct relay_vtbl {
	HRESULT (WINAPI *QueryInterface)(queue_tick_handler *, REFIID, void **);
	ULONG (WINAPI *AddRef)(queue_tick_handler *);
	ULONG (WINAPI *Release)(queue_tick_handler *);
	HRESULT (WINAPI *Invoke)(queue_tick_handler *, queue_timer *, IInspectable *);
};
struct timer_relay {
	queue_tick_handler iface;
	LONG refs;
	dispatcher_timer *owner; /* The queue and owner are thread-affine; the owner is pinned during Invoke. */
};

struct timer_factory_vtbl {
	HRESULT (WINAPI *QueryInterface)(timer_factory_iface *, REFIID, void **);
	ULONG (WINAPI *AddRef)(timer_factory_iface *);
	ULONG (WINAPI *Release)(timer_factory_iface *);
	HRESULT (WINAPI *GetIids)(timer_factory_iface *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(timer_factory_iface *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(timer_factory_iface *, TrustLevel *);
	HRESULT (WINAPI *CreateInstance)(timer_factory_iface *, IInspectable *, IInspectable **, dispatcher_timer **);
};
struct timer_factory_iface { const struct timer_factory_vtbl *lpVtbl; };

struct activation_factory {
	IActivationFactory activation;
	timer_factory_iface timer_factory;
	LONG refs;
};
struct dispatcher_timer_object {
	dispatcher_timer iface;
	LONG refs;
	CRITICAL_SECTION lock;
	queue_timer *queue_timer;
	queue_tick_handler *relay;
	EventRegistrationToken relay_token;
	struct raven_event_list tick;
	struct raven_weak_source weak;
};

static struct activation_factory factory;
static const struct dispatcher_timer_vtbl timer_vtbl;
static const struct relay_vtbl relay_vtable;
static const struct timer_factory_vtbl timer_factory_vtable;
static const IActivationFactoryVtbl activation_vtable;

static void trace_timer(const char *message)
{
	char enabled[8];
	if (!GetEnvironmentVariableA("RAVEN_TRACE_DISPATCHER_TIMER", enabled, sizeof enabled)) return;
	OutputDebugStringA(message);
}

static HRESULT one_iid(ULONG *count, IID **iids, REFIID iid)
{
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = *iid;
	*count = 1;
	return S_OK;
}
static HRESULT class_string(HSTRING *out)
{
	if (!out) return E_POINTER;
	return WindowsCreateString(class_name, ARRAYSIZE(class_name) - 1, out);
}
static HRESULT trust_level(TrustLevel *out)
{
	if (!out) return E_POINTER;
	*out = BaseTrust;
	return S_OK;
}

static struct dispatcher_timer_object *timer_owner(dispatcher_timer *iface)
{
	return CONTAINING_RECORD(iface, struct dispatcher_timer_object, iface);
}
static HRESULT WINAPI timer_query(dispatcher_timer *iface, REFIID iid, void **out);
static ULONG WINAPI timer_addref(dispatcher_timer *iface)
{
	return InterlockedIncrement(&timer_owner(iface)->refs);
}
static ULONG WINAPI timer_release(dispatcher_timer *iface)
{
	struct dispatcher_timer_object *self = timer_owner(iface);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		raven_weak_source_disconnect(&self->weak);
		if (self->queue_timer) {
			self->queue_timer->lpVtbl->Stop(self->queue_timer);
			self->queue_timer->lpVtbl->remove_Tick(self->queue_timer, self->relay_token);
			self->queue_timer->lpVtbl->Release(self->queue_timer);
		}
		if (self->relay) self->relay->lpVtbl->Release(self->relay);
		raven_event_close(&self->tick);
		DeleteCriticalSection(&self->tick.lock);
		DeleteCriticalSection(&self->lock);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return refs;
}
static HRESULT WINAPI timer_owner_query(void *owner, REFIID iid, void **out)
{
	return timer_query(&((struct dispatcher_timer_object *)owner)->iface, iid, out);
}
static HRESULT WINAPI timer_query(dispatcher_timer *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &timer_iid))
		*out = iface;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource))
		*out = &timer_owner(iface)->weak;
	else
		return E_NOINTERFACE;
	timer_addref(iface);
	return S_OK;
}
static HRESULT WINAPI timer_iids(dispatcher_timer *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return one_iid(count, iids, &timer_iid);
}
static HRESULT WINAPI timer_name(dispatcher_timer *iface, HSTRING *out) { (void)iface; return class_string(out); }
static HRESULT WINAPI timer_trust(dispatcher_timer *iface, TrustLevel *out) { (void)iface; return trust_level(out); }
static HRESULT WINAPI timer_get_interval(dispatcher_timer *iface, timer_timespan *out)
{
	if (!out) return E_POINTER;
	struct dispatcher_timer_object *self = timer_owner(iface);
	return self->queue_timer->lpVtbl->get_Interval(self->queue_timer, out);
}
static HRESULT WINAPI timer_put_interval(dispatcher_timer *iface, timer_timespan value)
{
	if (value.Duration < 0) return E_INVALIDARG;
	struct dispatcher_timer_object *self = timer_owner(iface);
	return self->queue_timer->lpVtbl->put_Interval(self->queue_timer, value);
}
static HRESULT WINAPI timer_get_enabled(dispatcher_timer *iface, boolean *out)
{
	if (!out) return E_POINTER;
	struct dispatcher_timer_object *self = timer_owner(iface);
	return self->queue_timer->lpVtbl->get_IsRunning(self->queue_timer, out);
}
static HRESULT WINAPI timer_add_tick(dispatcher_timer *iface, tick_handler *handler, EventRegistrationToken *token)
{
	return raven_event_add(&timer_owner(iface)->tick, (IUnknown *)handler, token);
}
static HRESULT WINAPI timer_remove_tick(dispatcher_timer *iface, EventRegistrationToken token)
{
	return raven_event_remove(&timer_owner(iface)->tick, token);
}
static HRESULT WINAPI timer_start(dispatcher_timer *iface)
{
	struct dispatcher_timer_object *self = timer_owner(iface);
	HRESULT result = self->queue_timer->lpVtbl->Start(self->queue_timer);
	trace_timer("raven-xaml: DispatcherTimer Start\n");
	return result;
}
static HRESULT WINAPI timer_stop(dispatcher_timer *iface)
{
	struct dispatcher_timer_object *self = timer_owner(iface);
	return self->queue_timer->lpVtbl->Stop(self->queue_timer);
}
static const struct dispatcher_timer_vtbl timer_vtbl = {
	timer_query, timer_addref, timer_release, timer_iids, timer_name, timer_trust,
	timer_get_interval, timer_put_interval, timer_get_enabled, timer_add_tick, timer_remove_tick, timer_start, timer_stop
};

static HRESULT WINAPI relay_query(queue_tick_handler *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID___FITypedEventHandler_2_Windows__CSystem__CDispatcherQueueTimer_IInspectable))
		return E_NOINTERFACE;
	*out = iface;
	iface->lpVtbl->AddRef(iface);
	return S_OK;
}
static struct timer_relay *relay_owner(queue_tick_handler *iface)
{
	return CONTAINING_RECORD(iface, struct timer_relay, iface);
}
static ULONG WINAPI relay_addref(queue_tick_handler *iface) { return InterlockedIncrement(&relay_owner(iface)->refs); }
static ULONG WINAPI relay_release(queue_tick_handler *iface)
{
	struct timer_relay *self = relay_owner(iface);
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) FREE(self);
	return refs;
}
static HRESULT WINAPI relay_invoke(queue_tick_handler *iface, queue_timer *sender, IInspectable *args)
{
	(void)sender; (void)args;
	struct timer_relay *relay = relay_owner(iface);
	dispatcher_timer *owner = relay->owner;
	if (!owner) return S_OK;
	timer_addref(owner);
	IUnknown **handlers = NULL;
	ULONG count = 0;
	HRESULT result = raven_event_snapshot(&timer_owner(owner)->tick, &handlers, &count);
	trace_timer("raven-xaml: DispatcherTimer Tick\n");
	ULONG i = 0;
	for (; SUCCEEDED(result) && i < count; ++i) {
		HRESULT invoke_result = __FIEventHandler_1_IInspectable_Invoke((tick_handler *)handlers[i], (IInspectable *)owner, NULL);
		IUnknown_Release(handlers[i]);
		if (FAILED(invoke_result)) { result = invoke_result; ++i; break; }
	}
	for (; i < count; ++i) IUnknown_Release(handlers[i]);
	FREE(handlers);
	timer_release(owner);
	return result;
}
static const struct relay_vtbl relay_vtable = {relay_query, relay_addref, relay_release, relay_invoke};

static HRESULT create_timer(struct dispatcher_timer_object **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	struct dispatcher_timer_object *self = ALLOC(sizeof *self);
	if (!self) return E_OUTOFMEMORY;
	self->iface.lpVtbl = &timer_vtbl;
	self->refs = 1;
	InitializeCriticalSection(&self->lock);
	InitializeCriticalSection(&self->tick.lock);
	struct timer_relay *relay = ALLOC(sizeof *relay);
	HRESULT result = relay ? S_OK : E_OUTOFMEMORY;
	if (relay) {
		relay->iface.lpVtbl = (__FITypedEventHandler_2_Windows__CSystem__CDispatcherQueueTimer_IInspectableVtbl *)&relay_vtable;
		relay->refs = 1;
		relay->owner = &self->iface;
		self->relay = &relay->iface;
	}
	queue_iface *queue = NULL;
	if (SUCCEEDED(result)) result = raven_dispatcher_queue_current(&queue);
	if (SUCCEEDED(result)) result = queue->lpVtbl->CreateTimer(queue, &self->queue_timer);
	if (queue) queue->lpVtbl->Release(queue);
	if (SUCCEEDED(result)) result = self->queue_timer->lpVtbl->put_IsRepeating(self->queue_timer, TRUE);
	if (SUCCEEDED(result)) result = self->queue_timer->lpVtbl->add_Tick(self->queue_timer, (queue_tick_handler *)self->relay, &self->relay_token);
	if (FAILED(result)) {
		if (self->queue_timer) self->queue_timer->lpVtbl->Release(self->queue_timer);
		if (self->relay) self->relay->lpVtbl->Release(self->relay);
		raven_event_close(&self->tick);
		DeleteCriticalSection(&self->tick.lock);
		DeleteCriticalSection(&self->lock);
		FREE(self);
		return result;
	}
	raven_weak_source_init(&self->weak, self, &self->refs, timer_owner_query);
	InterlockedIncrement(&raven_xaml_objects);
	trace_timer("raven-xaml: DispatcherTimer Create\n");
	*out = self;
	return S_OK;
}

static ULONG WINAPI factory_addref(IActivationFactory *iface) { return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI factory_release(IActivationFactory *iface) { (void)iface; return (ULONG)InterlockedDecrement(&factory.refs); }
static HRESULT factory_query_common(REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IActivationFactory))
		*out = &factory.activation;
	else if (IsEqualIID(iid, &timer_factory_iid))
		*out = &factory.timer_factory;
	else return E_NOINTERFACE;
	InterlockedIncrement(&factory.refs);
	return S_OK;
}
static HRESULT WINAPI factory_query(IActivationFactory *iface, REFIID iid, void **out) { (void)iface; return factory_query_common(iid, out); }
static HRESULT WINAPI factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { (void)iface; return one_iid(count, iids, &timer_factory_iid); }
static HRESULT WINAPI factory_name(IActivationFactory *iface, HSTRING *out) { (void)iface; return class_string(out); }
static HRESULT WINAPI factory_trust(IActivationFactory *iface, TrustLevel *out) { (void)iface; return trust_level(out); }
static HRESULT WINAPI factory_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	struct dispatcher_timer_object *timer = NULL;
	HRESULT result = create_timer(&timer);
	if (SUCCEEDED(result)) *out = (IInspectable *)&timer->iface;
	return result;
}
static HRESULT WINAPI timer_factory_query(timer_factory_iface *iface, REFIID iid, void **out) { (void)iface; return factory_query_common(iid, out); }
static ULONG WINAPI timer_factory_addref(timer_factory_iface *iface) { (void)iface; return InterlockedIncrement(&factory.refs); }
static ULONG WINAPI timer_factory_release(timer_factory_iface *iface) { (void)iface; return (ULONG)InterlockedDecrement(&factory.refs); }
static HRESULT WINAPI timer_factory_iids(timer_factory_iface *iface, ULONG *count, IID **iids) { (void)iface; return one_iid(count, iids, &timer_factory_iid); }
static HRESULT WINAPI timer_factory_name(timer_factory_iface *iface, HSTRING *out) { (void)iface; return class_string(out); }
static HRESULT WINAPI timer_factory_trust(timer_factory_iface *iface, TrustLevel *out) { (void)iface; return trust_level(out); }
static HRESULT WINAPI timer_factory_create(timer_factory_iface *iface, IInspectable *outer, IInspectable **inner, dispatcher_timer **instance)
{
	(void)iface;
	if (!inner || !instance) return E_POINTER;
	*inner = NULL;
	*instance = NULL;
	if (outer) return CLASS_E_NOAGGREGATION;
	struct dispatcher_timer_object *timer = NULL;
	HRESULT result = create_timer(&timer);
	if (SUCCEEDED(result)) *instance = &timer->iface;
	return result;
}
static const struct timer_factory_vtbl timer_factory_vtable = {
	timer_factory_query, timer_factory_addref, timer_factory_release, timer_factory_iids,
	timer_factory_name, timer_factory_trust, timer_factory_create
};
static const IActivationFactoryVtbl activation_vtable = {
	factory_query, factory_addref, factory_release, factory_iids, factory_name, factory_trust, factory_activate
};
static struct activation_factory factory = {{(IActivationFactoryVtbl *)&activation_vtable}, {(struct timer_factory_vtbl *)&timer_factory_vtable}, 0};

HRESULT raven_dispatcher_timer_factory(HSTRING name, IActivationFactory **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (length != ARRAYSIZE(class_name) - 1 ||
		CompareStringOrdinal(text, (int)length, class_name, (int)(ARRAYSIZE(class_name) - 1), FALSE) != CSTR_EQUAL)
		return CLASS_E_CLASSNOTAVAILABLE;
	InterlockedIncrement(&factory.refs);
	*out = &factory.activation;
	return S_OK;
}
