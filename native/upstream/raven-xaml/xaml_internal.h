/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
#ifndef RAVEN_XAML_INTERNAL_H
#define RAVEN_XAML_INTERNAL_H

#include <windows.h>
#include <stdint.h>
#include <activation.h>
#include <weakreference.h>
#include <windows.ui.core.h>
#include <windows.system.h>
#include <windows.ui.h>

/* ---- Weak references (implemented in resources.c, shared by every object .NET Native projects) ----
 *
 * .NET Native takes IWeakReferenceSource on every WinRT object it projects and treats its absence as a hard error, so the
 * source is a part any owner can embed. The source's IUnknown and lifetime are the owner's; the reference it hands out is a
 * standalone object over a shared target block that holds no reference on the owner: the owner calls
 * raven_weak_source_disconnect from its release path as it frees itself, and a resolution after that answers a null
 * interface — the documented weak contract. A resolution racing the owner's destruction is the caller's synchronization
 * failure, as in Windows.
 *
 * IMarshal is not implemented anywhere in the component: honest apartment marshaling needs cross-apartment invocation
 * infrastructure the engine does not have. Objects answer the IAgileObject marker only where they are genuinely
 * free-threaded (each QI path states its thread-safety justification) and refuse it where they are thread-affine; the
 * traced Shapr3D run survives both refusals. */
typedef HRESULT (WINAPI *raven_weak_query_fn)(void *owner, REFIID iid, void **out);

void raven_trace_invalidarg_site(const char *source, unsigned line);
#define RAVEN_XAML_INVALIDARG() raven_trace_invalidarg_site(__FILE__, __LINE__)

/* mingw's weakreference.h models both interfaces as IUnknown-only; the Windows ABI derives them from IInspectable, with the
 * one method at vtable slot 6, which is the layout .NET Native is compiled against. */
struct raven_weak_source_vtbl {
	HRESULT (WINAPI *QueryInterface)(IWeakReferenceSource *, REFIID, void **);
	ULONG (WINAPI *AddRef)(IWeakReferenceSource *);
	ULONG (WINAPI *Release)(IWeakReferenceSource *);
	HRESULT (WINAPI *GetIids)(IWeakReferenceSource *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(IWeakReferenceSource *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(IWeakReferenceSource *, TrustLevel *);
	HRESULT (WINAPI *GetWeakReference)(IWeakReferenceSource *, IWeakReference **);
};

struct raven_weak_source {
	const struct raven_weak_source_vtbl *lpVtbl;
	void *target;
};

/* the owner embeds the part, gives it its refcount and its QueryInterface, and disconnects it exactly once on release */
void raven_weak_source_init(struct raven_weak_source *weak, void *owner, LONG *owner_refs, raven_weak_query_fn owner_query);
void raven_weak_source_disconnect(struct raven_weak_source *weak);
extern const struct raven_weak_source_vtbl raven_weak_source_table;

/* ---- Reference tracking (implemented in reference_tracker.c) ----
 *
 * The IReferenceTracker face most XAML framework objects carry and the .NET runtime negotiates with when a
 * XAML object is handed to managed code; the traced Shapr3D run asks it of the Frame exactly once and treats
 * the refusal as the prelude to tearing a cached managed wrapper down twice. The owner embeds the part and
 * forwards its IUnknown exactly as the weak source does; the tracker notifications keep per-owner counters,
 * and GetReferenceTrackerManager hands out the one process-wide manager. */
#include "windows_ui_xaml_hosting_referencetracker.h"

struct raven_tracker_part {
	const __x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTrackerVtbl *lpVtbl;
	void *owner;
	LONG *owner_refs;
	raven_weak_query_fn owner_query;
	uint32_t connected; /* tracker sources currently connected (Connect/DisconnectFromTrackerSource) */
	int64_t tracker_refs; /* the AddRef/ReleaseFromTrackerSource balance */
	boolean pegged;
};

void raven_tracker_part_init(struct raven_tracker_part *part, void *owner, LONG *owner_refs,
	raven_weak_query_fn owner_query);

/* The composition interfaces the rendering bridge passes between modules; only pointers appear here. */
typedef struct __x_ABI_CWindows_CUI_CComposition_CICompositor __x_ABI_CWindows_CUI_CComposition_CICompositor;
typedef struct __x_ABI_CWindows_CUI_CComposition_CIVisual __x_ABI_CWindows_CUI_CComposition_CIVisual;

extern LONG raven_xaml_objects;
HRESULT raven_current_window(__x_ABI_CWindows_CUI_CCore_CICoreWindow **out);
HRESULT raven_window_minimum_size(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, __x_ABI_CWindows_CFoundation_CSize size);
HRESULT raven_application_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_application_enter_xaml(void);
void raven_application_leave_xaml(void);
HRESULT raven_xaml_application_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_window_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_controls_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_message_dialog_factory(HSTRING name, IActivationFactory **out);
const WCHAR *raven_xaml_class_by_stable(uint32_t stable);
const WCHAR *raven_xaml_property_by_stable(uint32_t stable);
HRESULT raven_xaml_create_named(const WCHAR *name, UINT32 length, IInspectable **out);
HRESULT raven_xaml_create_stable(uint32_t stable, IInspectable **out);
HRESULT raven_uri_factory(HSTRING name, IActivationFactory **out);
/* Frame.Navigate's application page types: the TypeName the app passed rides the Application object's managed
 * IXamlMetadataProvider (GetXamlType(TypeName) with the struct unchanged, then ActivateInstance). */
struct __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName;
HRESULT raven_xaml_create_from_type(const struct __x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName *type, IInspectable **out);
void raven_xaml_page_set_frame(IInspectable *page, IInspectable *frame);
HRESULT raven_xaml_element_set_name(IInspectable *object, const WCHAR *text, UINT32 length);
HRESULT raven_xaml_element_set_integer(IInspectable *object, const WCHAR *name, UINT32 length, int64_t value);
HRESULT raven_xaml_element_set_text(IInspectable *object, const WCHAR *name, UINT32 length, const WCHAR *text, UINT32 text_length);
/* A compiled type reference applied to a property whose value is a type name (SetValueTypeConvertedResolvedType). The
 * engine's only such property is Style.TargetType, which stores the authored short name; other properties answer S_FALSE
 * so the loader refuses the form instead of applying a guess. */
HRESULT raven_xaml_element_set_type(IInspectable *object, const WCHAR *name, UINT32 length, const WCHAR *type_name,
	UINT32 type_length);
HRESULT raven_xaml_element_apply_value(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable *value);
HRESULT raven_xaml_element_resources_existing(IInspectable *object, IInspectable **out);
HRESULT raven_xaml_element_get_resources(IInspectable *object, IInspectable **out);
HRESULT raven_xaml_dictionary_lookup(IInspectable *dictionary, const WCHAR *text, UINT32 length, IInspectable **out);
HRESULT raven_xaml_dictionary_lookup_theme(IInspectable *dictionary, const WCHAR *text, UINT32 length,
	const WCHAR *theme, UINT32 theme_length, IInspectable **out);
/* The framework theme dictionary: the WinUI framework package's own theme documents (the ones XamlControlsResources
 * merges on Windows), consulted once as the shared fallback behind every dictionary read that misses — the framework
 * styles an application looks up by key live there, not in the application's own documents. */
HRESULT raven_xaml_dictionary_lookup_framework(const WCHAR *text, UINT32 length, IInspectable **out);
BOOL raven_xaml_dictionary_framework_contains(const WCHAR *text, UINT32 length);
/* The deferred resource value ProvideStaticResourceValue/ProvideThemeResourceValue install: the entry names another
 * resource, and the loader follows the reference when it reads the entry (xaml_dictionary.c). */
HRESULT raven_xaml_resource_reference_create(const WCHAR *key, UINT32 length, BOOL theme, IInspectable **out);
BOOL raven_xaml_resource_reference_key(IInspectable *object, const WCHAR **key, UINT32 *length, BOOL *theme);
HRESULT raven_xaml_element_set_object(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable *value);
HRESULT raven_xaml_window_set_name(IInspectable *object, const WCHAR *text, UINT32 length);
BOOL raven_xaml_window_notify(DWORD reason, void *reserved);
HRESULT raven_language_override_read(HSTRING *out);
HRESULT raven_language_override_write(HSTRING value);
HRESULT raven_xaml_application_languages_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_globalization_preferences_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_resource_context_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_memory_manager_factory(HSTRING name, IActivationFactory **out);
/* Launch an app-generated sign-in URI through the same host-browser path as Launcher.LaunchUriAsync. */
HRESULT raven_xaml_launch_uri_text(HSTRING text);
/* Shapr3D 26.220 compatibility for its two WelcomePage buttons whose XBF
 * connection IDs are missing from the generated IComponentConnector switch. */
HRESULT raven_xaml_shapr_login_fallback(IInspectable *connector, IInspectable *button, INT32 connection_id);
/* SystemDiagnosticInfo lives in system_diagnostics.c beside the usage and report objects its statics hand out. */
HRESULT raven_xaml_system_diagnostics_factory(HSTRING name, IActivationFactory **out);
/* BitmapTransform lives in imaging.c with the transform object its factory activates. */
HRESULT raven_xaml_imaging_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_image_decode_uri(const WCHAR *uri, UINT32 uri_length, BYTE **pixels, UINT32 *width,
	UINT32 *height, UINT32 *stride);
HRESULT raven_xaml_element_render_image(IInspectable *object, const BYTE **pixels, UINT32 *width, UINT32 *height,
	UINT32 *stride);
HRESULT raven_composition_sprite_image(IInspectable *visual, const BYTE *pixels, UINT32 width, UINT32 height, UINT32 stride);
/* DisplayMonitor lives in display_monitor.c beside the monitor object its statics resolve and the boxed size
 * PhysicalSizeInInches hands out. */
HRESULT raven_xaml_display_monitor_factory(HSTRING name, IActivationFactory **out);
/* DeviceInformation lives in device_information.c beside the empty-set enumeration operation its statics hand out. */
HRESULT raven_xaml_device_information_factory(HSTRING name, IActivationFactory **out);
/* The refused QI on a core-family object (the property-value boxes, the dispatcher wrappers, the device faces the
 * casts still miss), traced with the full identifier under RAVEN_TRACE_CORE_QI — the note rides raven-shell's
 * RavenTrace host call, which the traced launch carries without the debugger play. */
void raven_xaml_qi_refuse(const char *face, REFIID iid);
/* The stream accessor storage.c serves imaging.c: the underlying file handle of a stream raven's storage face
 * created, duplicated for independent reading. */
HRESULT raven_xaml_storage_stream_handle(IUnknown *stream, HANDLE *out);
HRESULT raven_xaml_buffer_create(UINT32 capacity, struct __x_ABI_CWindows_CStorage_CStreams_CIBuffer **out);
HRESULT raven_xaml_xml_dom_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_api_information_factory(HSTRING name, IActivationFactory **out);
struct __x_ABI_CWindows_CStorage_CIStorageFolder;
HRESULT raven_storage_installed_folder(const WCHAR *path, struct __x_ABI_CWindows_CStorage_CIStorageFolder **out);
HRESULT raven_storage_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_style_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_automation_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_automation_properties_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_data_writer_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_dictionary_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_dictionary_create_controls_resources(IInspectable **out);
HRESULT raven_mrt_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_package_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_elements_factory(HSTRING name, IActivationFactory **out);
HRESULT raven_xaml_elements_set_name(IInspectable *object, const WCHAR *text, UINT32 length);
/* The named collections the shape elements and the visual-state tree carry (VisualStateGroups, States, Setters):
 * S_FALSE when the object has no such collection, S_OK with the live vector when it does. */
HRESULT raven_xaml_elements_named_collection(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable **out);
HRESULT raven_xaml_elements_set_text(IInspectable *object, const WCHAR *name, UINT32 length, const WCHAR *text, UINT32 text_length);
HRESULT raven_xaml_elements_set_object(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable *value);
HRESULT raven_xaml_elements_inline_append_string(IInspectable *collection, const WCHAR *text, UINT32 length);
/* The engine's SolidColorBrush (xaml_styles.c) and its colour reader: the loader creates the class the compiled theme
 * dictionaries name and applies the kind-8 colour constants to it, and the element side reads the colour back. */
HRESULT raven_solid_brush_create(IInspectable **out);
HRESULT raven_solid_brush_put_color(IInspectable *brush, const __x_ABI_CWindows_CUI_CColor *color);
HRESULT raven_solid_brush_get_color(IInspectable *brush, __x_ABI_CWindows_CUI_CColor *color);
HRESULT raven_acrylic_brush_create(IInspectable **out);
HRESULT raven_acrylic_brush_set_text(IInspectable *brush, const WCHAR *name, UINT32 length, const WCHAR *value, UINT32 value_length);
HRESULT raven_acrylic_brush_set_float(IInspectable *brush, const WCHAR *name, UINT32 length, float value);
HRESULT raven_acrylic_brush_set_color(IInspectable *brush, const WCHAR *name, UINT32 length, const __x_ABI_CWindows_CUI_CColor *value);
/* The boxed Windows.UI.Color value (property_value.c): the struct a PushScopeCreateTypeWithConstant node carries is not
 * activatable, so the loader boxes the four bytes into this object. */
HRESULT raven_double_value_create(DOUBLE value, IInspectable **out);
HRESULT raven_color_value_create(const __x_ABI_CWindows_CUI_CColor *color, IInspectable **out);
HRESULT raven_xaml_thickness_value_create(double left, double top, double right, double bottom, IInspectable **out);
BOOL raven_xaml_thickness_value_get(IInspectable *value, double *left, double *top, double *right, double *bottom);
HRESULT raven_color_value_of(IInspectable *object, __x_ABI_CWindows_CUI_CColor *color);
HRESULT raven_enum_value_create(const WCHAR *type_name, UINT32 type_length, INT32 value, IInspectable **out);
BOOL raven_enum_value_of(IInspectable *object, INT32 *value);
HRESULT raven_xaml_system_color(const WCHAR *key, UINT32 length, const WCHAR *theme, UINT32 theme_length, IInspectable **out);
/* The platform's authored default styles (the Default*Style family and the named typography styles the OS theme
 * resources define), what a compiled document's BasedOn names: S_OK with the style, S_FALSE for any other key. */
HRESULT raven_xaml_platform_resource(const WCHAR *key, UINT32 length, IInspectable **out);
typedef HRESULT (*raven_resource_realize_fn)(void *context, IInspectable *dictionary, UINT32 token);
typedef void (*raven_resource_release_fn)(void *context);
HRESULT raven_xaml_dictionary_defer(IInspectable *dictionary, const WCHAR *key, UINT32 length, void *context,
	UINT32 token, raven_resource_realize_fn realize, raven_resource_release_fn release);
HRESULT raven_xaml_application_current(IInspectable **out);
HRESULT raven_xaml_window_current(IInspectable **out);
HRESULT raven_launch_arguments_create(IInspectable **out);
HRESULT raven_protocol_arguments_create(const WCHAR *uri, UINT32 length, IInspectable **out);
HRESULT raven_protocol_arguments_create_with_state(const WCHAR *uri, UINT32 length,
	INT32 previous_state, IInspectable **out);
void raven_xaml_protocol_dispatch_pending(void);
HRESULT raven_application_dispatch_protocol_activation(IInspectable *args);
HRESULT raven_xaml_load_into(const void *data, uint32_t size, IInspectable *target);
/* The tolerant form: the framework dictionary's merge skips what the engine cannot apply instead of refusing. */
HRESULT raven_xaml_load_into_tolerant(const void *data, uint32_t size, IInspectable *target);
BOOL raven_xaml_loader_notify(DWORD reason, void *reserved);
HRESULT raven_pri_get_blob(const WCHAR *name, UINT32 name_length, const BYTE **data, UINT32 *length);
/* A package dependency's own resource map: registered from the manifest's PackageDependency elements with the index
 * the dependency's package root carries, so an ms-appx URI whose host names the package resolves there. */
HRESULT raven_pri_open_map(const WCHAR *package, UINT32 package_length, const WCHAR *path);
/* The dependency index a package-qualified name resolves against: NULL reads the main map, a package name its map
 * (E_BOUNDS when no map carries that name, the miss a missing resource answers). */
HRESULT raven_pri_get_blob_from(const WCHAR *package, UINT32 package_length, const WCHAR *name, UINT32 name_length,
	const BYTE **data, UINT32 *length);
/* The application manifest's package dependencies: the engine-internal reads package.c serves the loader from, with the
 * dependency's own package root located in the layouts a deployment produces. */
HRESULT raven_xaml_package_dependency(UINT32 index, const WCHAR **name, const WCHAR **publisher, const WCHAR **min_version);
HRESULT raven_xaml_package_dependency_path(UINT32 index, WCHAR *path, UINT32 capacity);
/* The engine-internal Uri creation and boxed string the loader uses for the properties a compiled document sets directly
 * (a ResourceDictionary's Source) and for the keys it inserts (a dictionary's keyed value): the same object the public
 * factory and the style defaults hand out, without a RoGetActivationFactory round trip. Boxed strings come back with one
 * reference; the caller releases through IInspectable. */
HRESULT raven_xaml_uri_create(const WCHAR *text, UINT32 length, IInspectable **out);
IInspectable *raven_xaml_boxed_string(const WCHAR *text, UINT32 length);
/* A non-owning read of a string box's stored handle, for the dictionary's hashing and key comparison: the caller keeps
 * the box alive for the duration of the call, so no duplicate get_Value hands out is needed. Anything that is not this
 * component's string box (a PropertyValue string, say) answers E_NOINTERFACE and the caller keeps the copy path. */
HRESULT raven_xaml_string_box_handle(IInspectable *object, HSTRING *handle);
HRESULT raven_dispatcher_queue_current(__x_ABI_CWindows_CSystem_CIDispatcherQueue **out);
HRESULT raven_window_post(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window,
	__x_ABI_CWindows_CUI_CCore_CIDispatchedHandler *callback, LONG priority, boolean *accepted);
void raven_window_signal(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window);
HRESULT raven_window_timer(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, UINT_PTR id, BOOL *handled);
HRESULT raven_window_composition_surface(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, HWND *hwnd, float *scale);
HRESULT raven_composition_factory(HSTRING name, IActivationFactory **out);
void raven_composition_size(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window);
BOOL raven_composition_notify(DWORD reason, void *reserved);
HRESULT raven_composition_instance(__x_ABI_CWindows_CUI_CComposition_CICompositor **out);
HRESULT raven_composition_text_extent(const WCHAR *text, UINT32 length, float font_size, float scale,
	float *width, float *height);
HRESULT raven_composition_attach(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window,
	__x_ABI_CWindows_CUI_CComposition_CIVisual *root);
HRESULT raven_render_hosted(__x_ABI_CWindows_CUI_CCore_CICoreWindow *window, IInspectable *element);
void raven_render_defer_begin(void);
void raven_render_defer_end(void);
void raven_render_changed(void);
HRESULT raven_xaml_elements_set_float(IInspectable *object, const WCHAR *name, UINT32 length, float value);
HRESULT raven_xaml_elements_set_thickness(IInspectable *object, const WCHAR *name, UINT32 length,
	double left, double top, double right, double bottom);
HRESULT raven_xaml_elements_set_gridlength(IInspectable *object, const WCHAR *name, UINT32 length, UINT32 unit, double value);

/* What the rendering pass reads from an element: the grids fill their area, the frames show their page, the content controls
 * show their content. */
enum element_render_kind { element_render_none, element_render_grid, element_render_frame, element_render_page, element_render_panel,
	element_render_button, element_render_rectangle, element_render_image };
struct raven_xaml_element_layout {
	UINT32 horizontal_alignment, vertical_alignment, orientation;
	float spacing, margin_left, margin_top, margin_right, margin_bottom;
};
HRESULT raven_xaml_element_render_info(IInspectable *object, enum element_render_kind *kind, COLORREF *color, BYTE *alpha,
	float *width, float *height, UINT32 *child_count);
HRESULT raven_xaml_element_render_layout(IInspectable *object, struct raven_xaml_element_layout *layout);
IInspectable *raven_xaml_routed_event_args_create(void);
void raven_xaml_element_loaded_tree(IInspectable *root);
HRESULT raven_xaml_grid_render_child(IInspectable *object, UINT32 index, IInspectable **out);
HRESULT raven_xaml_panel_render_child(IInspectable *object, UINT32 index, IInspectable **out);
HRESULT raven_xaml_splitview_render_child(IInspectable *object, IInspectable **out);
HRESULT raven_xaml_frame_render_child(IInspectable *object, IInspectable **out);
void raven_xaml_render_page_changed(IInspectable *page);
BOOL raven_application_notify(DWORD reason, void *reserved);

/* The ControlTemplate surface (xaml_controls.c): raven_xaml_control_template_root answers S_OK for an engine
 * ControlTemplate (root possibly NULL, the caller's AddRef) and S_FALSE for any other object — the kind check the
 * Template puts, the "Template" setter route and the loader's template-node handling share. The is-template probe
 * drives the same vtable check without a root read, and the factory builds templates for the loader path. */
HRESULT raven_xaml_control_template_root(IInspectable *template_object, IInspectable **out);
HRESULT raven_xaml_control_template_put_root(IInspectable *template_object, IInspectable *root);
int raven_xaml_object_is_control_template(IInspectable *object);
HRESULT raven_xaml_control_template_factory(IActivationFactory **out);
HRESULT raven_xaml_data_template_create(IInspectable **out);
int raven_xaml_object_is_data_template(IInspectable *object);
HRESULT raven_xaml_data_template_put_root(IInspectable *object, IInspectable *root);
/* The templated control's single visual child, what the render walk consults first: the root of the applied
 * ControlTemplate, and — for an engine ContentPresenter — the templated parent's Content, which is how a template
 * shows the control's logical content. */
HRESULT raven_xaml_element_template_child(IInspectable *object, IInspectable **out);

/* What the layout pass reads back from a grid beyond its children: the fixed lengths of its row and column definitions and the
 * attached Grid.Row and Grid.Column each element was given, plus the attached Grid.RowSpan and Grid.ColumnSpan (the span out
 * parameters are optional; a stored span below one reads back as one). Only the fixed pixel lengths lay out; an Auto or Star
 * definition is reported with its unit and the pass treats it as zero until the measure stage distributes the free space. */
struct raven_xaml_grid_track { double value; UINT32 unit; };
HRESULT raven_xaml_grid_render_rows(IInspectable *object, struct raven_xaml_grid_track *tracks, UINT32 capacity, UINT32 *count);
HRESULT raven_xaml_grid_render_columns(IInspectable *object, struct raven_xaml_grid_track *tracks, UINT32 capacity, UINT32 *count);
HRESULT raven_xaml_element_render_slot(IInspectable *object, UINT32 *row, UINT32 *column, UINT32 *row_span, UINT32 *column_span);
HRESULT raven_xaml_elements_set_integer(IInspectable *object, const WCHAR *name, UINT32 length, int64_t value);

#endif

/* A member the component does not serve names itself in the trace, so the guest's next wall is legible. */
void raven_trace_not_implemented(const char *function);
void raven_trace_note(const char *text);
void raven_trace_resource_note(const char *text);
void raven_trace_frame_content(const char *text);
void raven_trace_frame_content_pair(const char *label, const void *first, const void *second);
