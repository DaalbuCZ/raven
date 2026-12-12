/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven XAML loader: reads a compiled XAML (XBF) document and builds the element tree its node stream describes.
 *
 * The parser follows the format documented by the XBF tooling: a header with the metadata and node-stream sizes, a metadata
 * section with the string, assembly, type-namespace, type and property tables, a substream table whose entries delimit node
 * streams and line-info streams, and node records. Types and properties are resolved either by their stable index (framework
 * members) or through the document's own tables (application types and members), and the values a node names are applied to the
 * element on the scope stack: names through the element, integer/enum/boolean/string properties through the interfaces the
 * element implements, and object values through a pending property that the next created object fills.
 *
 * Property values outside the implemented subset are skipped rather than guessed; a node whose payload cannot be measured is
 * refused so the caller is not handed a half-built tree.
 *
 * Templates ride the object-property path: a ControlTemplate node opens a template scope that defers its application to
 * the target until the scope pops (so the root element the document declares inside it attaches first, through the
 * engine-internal put_root), and a ContentPresenter inside the template resolves its templated parent's Content at render
 * time through the element side's hook. Both classes build through the engine-internal factories when a stable-index
 * reference names them — the runtime catalog does not list ContentPresenter — and a document's own type table resolves
 * them by name through the same factories.
 *
 * The entry point is exported as RavenXamlLoad so the engine and its tests can hand it a compiled page. */
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include "dispatcher_timer.h"
#include "windows_ui_xaml_application.h"
#include "windows_ui_xaml_dictionary.h"
#include "windows_ui_xaml_style.h"
#include "windows_ui_xaml_controls.h"
#include "windows_ui_xaml_elements.h"
#include "xaml_styles.h"
#include <stdint.h>
#include <winstring.h>
#include <roapi.h>
#include "xbf_type_names.h"
static const WCHAR *g_current_effective_theme;
static UINT32 g_current_effective_theme_length;
static const WCHAR *g_pending_effective_theme;
static UINT32 g_pending_effective_theme_length;

#define MAX_NAME 256

struct reader {
	const uint8_t *data;
	size_t at, end;
	int invalid;
};

struct metadata {
	const uint8_t *data;
	size_t size;
	int null_terminated;
	size_t strings, string_count;
	size_t assemblies, assembly_count;
	size_t namespaces, namespace_count;
	size_t types, type_count;
	size_t properties, property_count;
	size_t xmlns, xmlns_count;
};

/* The document's substream table. A SetCustomRuntimeData node names one substream that carries a deferred object's
 * content; the table entries are (node offset, line offset) pairs relative to the first substream's node bytes. */
struct load_context {
	const struct metadata *m;
	size_t table; /* absolute offset of the substream count */
	size_t nodes; /* absolute offset of the first substream's nodes */
	size_t size; /* complete document bytes retained by deferred dictionaries */
	uint32_t count;
	int tolerant; /* a framework dictionary's merge skips what the engine cannot store instead of refusing the document */
};

enum value_kind { value_none, value_string, value_bool, value_integer, value_float, value_color, value_enum, value_thickness, value_gridlength };
struct value {
	enum value_kind kind;
	const WCHAR *text;
	UINT32 length;
	int64_t integer;
	double real;
	uint16_t enum_type;
	double thickness[4];
	uint32_t grid_unit;
};

static uint16_t read_u16(const uint8_t *data) { return (uint16_t)(data[0] | (data[1] << 8)); }
static uint32_t read_u32(const uint8_t *data)
{
	return (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}
static uint64_t read_u64(const uint8_t *data)
{
	uint64_t value = 0;
	for (int index = 0; index < 8; ++index)
		value |= (uint64_t)data[index] << (index * 8);
	return value;
}

static uint8_t next_byte(struct reader *r)
{
	if (r->at >= r->end) {
		r->invalid = 1;
		return 0;
	}
	return r->data[r->at++];
}
static uint16_t next_u16(struct reader *r)
{
	uint16_t value;
	if (r->end - r->at < 2) {
		r->invalid = 1;
		return 0;
	}
	value = read_u16(r->data + r->at);
	r->at += 2;
	return value;
}
static int32_t next_i32(struct reader *r)
{
	int32_t value;
	if (r->end - r->at < 4) {
		r->invalid = 1;
		return 0;
	}
	value = (int32_t)read_u32(r->data + r->at);
	r->at += 4;
	return value;
}
static double next_f32(struct reader *r)
{
	union { uint32_t bits; float number; } converter;
	converter.bits = (uint32_t)next_i32(r);
	return converter.number;
}
static int32_t next_vint(struct reader *r)
{
	uint32_t value = 0;
	for (int shift = 0; shift <= 28; shift += 7) {
		const uint8_t byte = next_byte(r);
		/* The fifth 7-bit group carries the remaining four bits of a 32-bit value. Reject bits 4–6,
		 * while allowing 0x0f so full-width tokens such as 0xffffffff decode correctly. */
		if (r->invalid || (shift == 28 && (byte & 0xf0))) {
			r->invalid = 1;
			return 0;
		}
		value |= (uint32_t)(byte & 0x7F) << shift;
		if (!(byte & 0x80))
			return (int32_t)value;
	}
	r->invalid = 1;
	return 0;
}

static HRESULT read_string_ref(struct reader *r, const WCHAR **text, UINT32 *length)
{
	const int32_t size = next_i32(r);
	if (r->invalid || size < 0 || (size_t)size > (r->end - r->at) / 2)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:151\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	*text = (const WCHAR *)(const void *)(r->data + r->at);
	*length = (UINT32)size;
	r->at += (size_t)size * 2;
	return S_OK;
}

static HRESULT skip_string(struct reader *r)
{
	const WCHAR *text;
	UINT32 length;
	return read_string_ref(r, &text, &length);
}

static int metadata_bounds(const struct metadata *m, size_t position, size_t count, size_t width)
{
	return position <= m->size && count <= (m->size - position) / width;
}

static HRESULT metadata_parse(struct metadata *m, const uint8_t *data, size_t size)
{
	uint64_t offsets[6];
	size_t start = 12, position;
	for (size_t index = 0; index < sizeof *m; ++index)
		((uint8_t *)m)[index] = 0;
	m->data = data;
	m->size = size;
	if (start + 56 > size)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:179\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	for (int index = 0; index < 6; ++index) {
		offsets[index] = read_u64(data + start + 8 + index * 8);
		if (offsets[index] > size - start || size - start - (size_t)offsets[index] < 4)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:183\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	m->strings = start + (size_t)offsets[0];
	m->assemblies = start + (size_t)offsets[1];
	m->namespaces = start + (size_t)offsets[2];
	m->types = start + (size_t)offsets[3];
	m->properties = start + (size_t)offsets[4];
	m->xmlns = start + (size_t)offsets[5];
	m->string_count = read_u32(data + m->strings);
	m->assembly_count = read_u32(data + m->assemblies);
	m->namespace_count = read_u32(data + m->namespaces);
	m->type_count = read_u32(data + m->types);
	m->property_count = read_u32(data + m->properties);
	m->xmlns_count = read_u32(data + m->xmlns);
	if (!metadata_bounds(m, m->assemblies + 4, m->assembly_count, 8) ||
		!metadata_bounds(m, m->namespaces + 4, m->namespace_count, 8) ||
		!metadata_bounds(m, m->types + 4, m->type_count, 12) ||
		!metadata_bounds(m, m->properties + 4, m->property_count, 12) ||
		!metadata_bounds(m, m->xmlns + 4, m->xmlns_count, 4))
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:202\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	/* Test both encodings independently: a bad plain-string interpretation must not reject a terminated table. */
	for (int terminated = 0; terminated < 2; ++terminated) {
		BOOL valid = TRUE;
		position = m->strings + 4;
		for (uint32_t index = 0; index < m->string_count; ++index) {
			int32_t length;
			if (position > m->assemblies || m->assemblies - position < 4) { valid = FALSE; break; }
			length = (int32_t)read_u32(data + position);
			if (length < 0 || (size_t)length > (m->assemblies - position - 4) / 2) { valid = FALSE; break; }
			position += 4 + (size_t)length * 2;
			if (terminated) {
				if (m->assemblies - position < 2 || read_u16(data + position) != 0) { valid = FALSE; break; }
				position += 2;
			}
		}
		if (valid && position == m->assemblies) {
			m->null_terminated = terminated;
			return S_OK;
		}
	}
	{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:223\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
}

static HRESULT metadata_string(const struct metadata *m, uint32_t id, const WCHAR **text, UINT32 *length)
{
	size_t position = m->strings + 4;
	if (id >= m->string_count)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:230\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	for (uint32_t index = 0; index < id; ++index) {
		int32_t size;
		if (position + 4 > m->size)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:234\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		size = (int32_t)read_u32(m->data + position);
		if (size < 0)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:237\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		position += 4 + (size_t)size * 2 + (m->null_terminated ? 2 : 0);
	}
	if (position + 4 > m->size)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:241\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	*length = read_u32(m->data + position);
	if ((size_t)*length * 2 > m->size - (position + 4))
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:244\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	*text = (const WCHAR *)(const void *)(m->data + position + 4);
	return S_OK;
}

/* A type record's first field names the table its second field indexes. Value 2 is the XML namespace table: app XBFs usually
 * carry compiler "using:<CLR namespace>" directives there, while WinUI theme XBFs also use the legacy client/2007 URI, which
 * can refer to platform or WinUI control/media namespaces. Other values keep the type-namespace table older documents and
 * hand-built fixtures use. A "using:" entry carrying an assembly qualifier is refused rather than dropped: the provider is
 * asked by type name only, so dropping it could resolve a same-named type from the wrong assembly. */
static HRESULT metadata_type_name(const struct metadata *m, uint32_t id, WCHAR *buffer, size_t capacity, UINT32 *length)
{
	static const WCHAR using_prefix[] = L"using:";
	static const WCHAR client_namespace[] = L"http://schemas.microsoft.com/client/2007";
	static const WCHAR controls_namespace[] = L"Microsoft.UI.Xaml.Controls";
	static const WCHAR media_namespace[] = L"Microsoft.UI.Xaml.Media";
	static const WCHAR framework_namespace[] = L"Windows.UI.Xaml";
	static const WCHAR windows_controls_namespace[] = L"Windows.UI.Xaml.Controls";
	size_t position;
	uint32_t namespace_kind, namespace_id, name_id, namespace_name_id;
	const WCHAR *resolved_namespace = NULL;
	const WCHAR *namespace_text = NULL, *name_text = NULL;
	UINT32 namespace_length = 0, name_length = 0, resolved_namespace_length = 0;
	if (id >= m->type_count)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:264\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	position = m->types + 4 + (size_t)id * 12;
	namespace_kind = read_u32(m->data + position);
	namespace_id = read_u32(m->data + position + 4);
	name_id = read_u32(m->data + position + 8);
	if (FAILED(metadata_string(m, name_id, &name_text, &name_length)))
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:270\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (namespace_kind == 2) {
		if (namespace_id >= m->xmlns_count)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:273\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		namespace_name_id = read_u32(m->data + m->xmlns + 4 + (size_t)namespace_id * 4);
		if (FAILED(metadata_string(m, namespace_name_id, &namespace_text, &namespace_length)))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:278\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (namespace_length >= ARRAYSIZE(using_prefix) - 1 &&
			CompareStringOrdinal(namespace_text, ARRAYSIZE(using_prefix) - 1, using_prefix, -1, TRUE) == CSTR_EQUAL) {
			resolved_namespace = namespace_text + ARRAYSIZE(using_prefix) - 1;
			resolved_namespace_length = namespace_length - (ARRAYSIZE(using_prefix) - 1);
		} else if (CompareStringOrdinal(namespace_text, (int)namespace_length, client_namespace,
			ARRAYSIZE(client_namespace) - 1, FALSE) == CSTR_EQUAL) {
			/* WinUI's legacy client namespace can name both the platform controls and the WinUI
			 * controls/media namespaces. Resolve the names used by Shapr and WinUI's theme XBFs. */
			if (CompareStringOrdinal(name_text, (int)name_length, L"AcrylicBrush", -1, FALSE) == CSTR_EQUAL)
				resolved_namespace = media_namespace;
			else if (CompareStringOrdinal(name_text, (int)name_length, L"NavigationView", -1, FALSE) == CSTR_EQUAL ||
				CompareStringOrdinal(name_text, (int)name_length, L"NavigationViewItem", -1, FALSE) == CSTR_EQUAL ||
				CompareStringOrdinal(name_text, (int)name_length, L"NavigationViewItemPresenter", -1, FALSE) == CSTR_EQUAL ||
				CompareStringOrdinal(name_text, (int)name_length, L"DropDownButton", -1, FALSE) == CSTR_EQUAL ||
				CompareStringOrdinal(name_text, (int)name_length, L"CommandBarFlyoutCommandBar", -1, FALSE) == CSTR_EQUAL)
				resolved_namespace = controls_namespace;
			else if (CompareStringOrdinal(name_text, (int)name_length, L"FrameworkElement", -1, FALSE) == CSTR_EQUAL)
				resolved_namespace = framework_namespace;
			else
				resolved_namespace = windows_controls_namespace;
			resolved_namespace_length = (UINT32)lstrlenW(resolved_namespace);
		} else {
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:278\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		}
		if (!resolved_namespace_length)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:282\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		for (UINT32 index = 0; index < resolved_namespace_length; ++index)
			if (resolved_namespace[index] == L';')
				{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:285\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	} else {
		if (namespace_id >= m->namespace_count)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:288\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		namespace_name_id = read_u32(m->data + m->namespaces + 4 + (size_t)namespace_id * 8 + 4);
		if (FAILED(metadata_string(m, namespace_name_id, &namespace_text, &namespace_length)))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:291\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		resolved_namespace = namespace_text;
		resolved_namespace_length = namespace_length;
	}
	if ((size_t)resolved_namespace_length + 1 + name_length + 1 > capacity)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:294\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	for (UINT32 index = 0; index < resolved_namespace_length; ++index)
		buffer[index] = resolved_namespace[index];
	buffer[resolved_namespace_length] = L'.';
	for (UINT32 index = 0; index < name_length; ++index)
		buffer[resolved_namespace_length + 1 + index] = name_text[index];
	*length = resolved_namespace_length + 1 + name_length;
	return S_OK;
}

/* The authored short name of a type record, the form a XAML type property carries ("Button", not
 * "Windows.UI.Xaml.Controls.Button"): the record's name field alone, without its namespace. */
static HRESULT metadata_type_short_name(const struct metadata *m, uint32_t id, const WCHAR **name, UINT32 *length)
{
	size_t position;
	uint32_t name_id;
	if (id >= m->type_count)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:311\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	position = m->types + 4 + (size_t)id * 12;
	name_id = read_u32(m->data + position + 8);
	return metadata_string(m, name_id, name, length);
}

/* A type-valued property can name a framework type even when the engine cannot instantiate that class. */
static HRESULT type_reference_name(const struct metadata *m, uint16_t reference, const WCHAR **name, UINT32 *length)
{
	if (reference & 0x8000) {
		const UINT32 index = reference & 0x7fff;
		if (index >= ARRAYSIZE(xbf_type_names) || !xbf_type_names[index])
			return CLASS_E_CLASSNOTAVAILABLE;
		*name = xbf_type_names[index];
		*length = (UINT32)lstrlenW(*name);
		return S_OK;
	}
	return metadata_type_short_name(m, reference, name, length);
}

static HRESULT metadata_property_name(const struct metadata *m, uint32_t id, const WCHAR **name, UINT32 *length)
{
	size_t position;
	uint32_t name_id;
	if (id >= m->property_count)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:336\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	position = m->properties + 4 + (size_t)id * 12;
	name_id = read_u32(m->data + position + 8);
	return metadata_string(m, name_id, name, length);
}

static HRESULT property_reference(const struct metadata *m, uint16_t reference, const WCHAR **name, UINT32 *length)
{
	if (reference & 0x8000) {
		const uint16_t stable = reference & 0x7FFF;
		const WCHAR *resolved = raven_xaml_property_by_stable(stable);
		if (!resolved) {
			/* The curated table answers the properties the engine stores; the compiled documents name every
			 * property by its stable index, so the full generated table is the fallback (the same source the
			 * inspection tools decode with). A name the element machinery does not model answers the S_FALSE
			 * skip, the convention the without-target walk already gives unknown properties. */
			if (stable >= ARRAYSIZE(xbf_property_names) || !xbf_property_names[stable])
				return CLASS_E_CLASSNOTAVAILABLE;
			resolved = xbf_property_names[stable];
		}
		*name = resolved;
		*length = (UINT32)lstrlenW(resolved);
		return S_OK;
	}
	return metadata_property_name(m, reference, name, length);
}

static HRESULT create_known(const WCHAR *name, UINT32 length, IInspectable **out);

static HRESULT create_reference(const struct metadata *m, uint16_t reference, IInspectable **out)
{
	WCHAR buffer[MAX_NAME];
	UINT32 length = 0;
	if (reference & 0x8000) {
		const uint32_t stable = reference & 0x7FFF;
		if (stable == 542) { /* CommandBar: render its dashboard slot as a plain panel until command-bar behavior exists. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 552) { /* ScrollViewer: preserve the dashboard nudge's single content subtree without scroll behavior. */
			static const WCHAR presenter_name[] = L"Windows.UI.Xaml.Controls.ContentPresenter";
			return create_known(presenter_name, ARRAYSIZE(presenter_name) - 1, out);
		}
		if (stable == 557) { /* AppBarButton: its clickable surface is covered by the engine's Button implementation. */
			static const WCHAR button_name[] = L"Windows.UI.Xaml.Controls.Button";
			return create_known(button_name, ARRAYSIZE(button_name) - 1, out);
		}
		if (stable == 945) { /* AppBarElementContainer: its dashboard contents can sit directly in a panel. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 427) { /* AppBarSeparator: an empty panel occupies the dashboard separator slot. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 489) { /* ToggleSwitch in the dashboard sync menu; keep the surrounding page loadable. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 482) { /* SymbolIcon: the FontIcon element provides the same lightweight glyph surface. */
			static const WCHAR fonticon_name[] = L"Windows.UI.Xaml.Controls.FontIcon";
			return create_known(fonticon_name, ARRAYSIZE(fonticon_name) - 1, out);
		}
		if (stable == 749) { /* MenuFlyoutSubItem in the sync menu is an inert text-only menu placeholder. */
			static const WCHAR item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
			return create_known(item_name, ARRAYSIZE(item_name) - 1, out);
		}
		if (stable == 435) { /* ContentControl: Button supplies the content-control base interface and content slot. */
			static const WCHAR button_name[] = L"Windows.UI.Xaml.Controls.Button";
			return create_known(button_name, ARRAYSIZE(button_name) - 1, out);
		}
		if (stable == 177 || stable == 190 || stable == 210 || stable == 261) {
			/* DashboardStyles stores only transition behavior here; preserve the collection shape with inert elements. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 238) { /* MenuFlyout: the dashboard's flyout template is not rendered yet. */
			static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.MenuFlyout";
			return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
		}
		if (stable == 440) { /* FontIcon: used by the dashboard's built-in icon elements. */
			static const WCHAR fonticon_name[] = L"Windows.UI.Xaml.Controls.FontIcon";
			const HRESULT result = create_known(fonticon_name, ARRAYSIZE(fonticon_name) - 1, out);
			char note[96];
			wsprintfA(note, "raven-xaml: FontIcon activation hr=0x%08lx\n", (unsigned long)result);
			raven_trace_note(note);
			return result;
		}
		if (stable == 213) { /* Flyout: the dashboard declares a few empty flyout controls. */
			static const WCHAR flyout_name[] = L"Windows.UI.Xaml.Controls.Flyout";
			return create_known(flyout_name, ARRAYSIZE(flyout_name) - 1, out);
		}
		if (stable == 523) { /* MenuFlyoutSeparator: an empty UIElement in the dashboard menu. */
			static const WCHAR separator_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutSeparator";
			return create_known(separator_name, ARRAYSIZE(separator_name) - 1, out);
		}
		if (stable == 521) { /* MenuFlyoutItem: retain menu item content in the dashboard template. */
			static const WCHAR item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
			return create_known(item_name, ARRAYSIZE(item_name) - 1, out);
		}
		if (stable == 554) { /* ToggleMenuFlyoutItem: the dashboard uses it only for an inert nav menu entry. */
			static const WCHAR item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
			return create_known(item_name, ARRAYSIZE(item_name) - 1, out);
		}
		if (stable == 499) { /* AutoSuggestBox: used for dashboard project filtering. */
			static const WCHAR box_name[] = L"Windows.UI.Xaml.Controls.AutoSuggestBox";
			return create_known(box_name, ARRAYSIZE(box_name) - 1, out);
		}
		if (stable == 571) { /* ListView: the dashboard's recent project list. */
			static const WCHAR listview_name[] = L"Windows.UI.Xaml.Controls.ListView";
			return create_known(listview_name, ARRAYSIZE(listview_name) - 1, out);
		}
		if (stable == 570) { /* GridView: preserve the CLR runtime type while using the shared inert list-control surface. */
			static const WCHAR gridview_name[] = L"Windows.UI.Xaml.Controls.GridView";
			return create_known(gridview_name, ARRAYSIZE(gridview_name) - 1, out);
		}
		if (stable == 429) { /* BitmapIcon: the lightweight Image element preserves the dashboard icon slot. */
			static const WCHAR image_name[] = L"Windows.UI.Xaml.Controls.Image";
			return create_known(image_name, ARRAYSIZE(image_name) - 1, out);
		}
		if (stable == 515) { /* ItemsWrapGrid: a plain panel is enough for the dashboard's inactive item templates. */
			static const WCHAR grid_name[] = L"Windows.UI.Xaml.Controls.Grid";
			return create_known(grid_name, ARRAYSIZE(grid_name) - 1, out);
		}
		if (stable == 194) /* DataTemplate */
			return raven_xaml_data_template_create(out);
		if (stable == 227) /* ItemsPanelTemplate: retain the dashboard's inert panel template as a data-template placeholder. */
			return raven_xaml_data_template_create(out);
		if (stable == 199 || stable == 380 || stable == 447 || stable == 566 || stable == 728) {
			static const WCHAR run_name[] = L"Windows.UI.Xaml.Documents.Run";
		static const WCHAR hyperlink_name[] = L"Windows.UI.Xaml.Documents.Hyperlink";
		static const WCHAR combo_name[] = L"Windows.UI.Xaml.Controls.ComboBox";
		static const WCHAR splitview_name[] = L"Windows.UI.Xaml.Controls.SplitView";
		static const WCHAR timer_name[] = L"Windows.UI.Xaml.DispatcherTimer";
			HSTRING key = NULL;
			IActivationFactory *factory = NULL;
			const WCHAR *class_name = stable == 199 ? timer_name : stable == 728 ? splitview_name :
				stable == 380 ? run_name : stable == 447 ? hyperlink_name : combo_name;
			HRESULT made = WindowsCreateString(class_name, (UINT32)lstrlenW(class_name), &key);
			if (SUCCEEDED(made))
				made = stable == 199 ? raven_dispatcher_timer_factory(key, &factory) : raven_xaml_elements_factory(key, &factory);
			if (key) WindowsDeleteString(key);
			if (SUCCEEDED(made) && factory) {
				made = factory->lpVtbl->ActivateInstance(factory, out);
				factory->lpVtbl->Release(factory);
			}
			/* NavigationView's implicit WinUI style owns the template that creates its visible content
			 * hierarchy. The headless control is implemented by the SplitView surface, so give it that
			 * style at construction just as the platform applies the framework default style. */
			if (stable == 728 && SUCCEEDED(made) && *out) {
				static const WCHAR navigation_view_short_key[] = L"NavigationView";
				static const WCHAR navigation_view_key[] = L"Microsoft.UI.Xaml.Controls.NavigationView";
				IInspectable *style = NULL;
				/* XBF's resolved TargetType is retained by Style as the authored short type name. The
				 * implicit dictionary key therefore uses NavigationView, not its metadata namespace. */
				HRESULT style_result = raven_xaml_dictionary_lookup_framework(navigation_view_short_key,
					ARRAYSIZE(navigation_view_short_key) - 1, &style);
				if (style_result != S_OK || !style) {
					if (style) {
						IInspectable_Release(style);
						style = NULL;
					}
					style_result = raven_xaml_dictionary_lookup_framework(navigation_view_key,
						ARRAYSIZE(navigation_view_key) - 1, &style);
				}
				if (SUCCEEDED(style_result) && style) {
					style_result = raven_xaml_element_put_style(*out, style);
					IInspectable_Release(style);
				}
				if (GetEnvironmentVariableA("RAVEN_TRACE_NAVIGATION_VIEW_STYLE", NULL, 0)) {
					char note[128];
					wsprintfA(note, "raven-xaml: NavigationView default style lookup hr=0x%08lx\n",
						(unsigned long)style_result);
					raven_trace_note(note);
				}
			}
			return made;
		}
		const HRESULT made = raven_xaml_create_stable(stable, out);
		if (SUCCEEDED(made))
			return made;
		/* The catalog does not list every class the stable table carries (ContentPresenter), so a failed RoActivateInstance
		 * still falls to the engine-internal factories when the stable table names a class they serve. */
		const WCHAR *class_name = raven_xaml_class_by_stable(stable);
		if (!class_name)
			return made;
		const HRESULT known = create_known(class_name, (UINT32)lstrlenW(class_name), out);
		if (stable == 380) {
			char note[160], ascii[100] = {0};
			WideCharToMultiByte(CP_UTF8, 0, class_name, -1, ascii, sizeof ascii - 1, NULL, NULL);
			wsprintfA(note, "raven-xaml: stable Run type name='%s' activate=0x%08lx known=0x%08lx\n",
				ascii, (unsigned long)made, (unsigned long)known);
			raven_trace_note(note);
		}
		return known != CLASS_E_CLASSNOTAVAILABLE ? known : made;
	}
	if (FAILED(metadata_type_name(m, reference, buffer, MAX_NAME, &length)))
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:375\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	/* Dashboard XBF names these WinUI controls through its local metadata provider. Route the repeater through
	 * the engine factory (the provider's projected ActivateInstance returns E_NOINTERFACE here), and use a plain
	 * panel for the implementation-only scroll host so its subtree can still be loaded and rendered. */
	if (CompareStringOrdinal(buffer, (int)length, L"Microsoft.UI.Xaml.Controls.ItemsRepeater", -1, FALSE) == CSTR_EQUAL) {
		static const WCHAR repeater_name[] = L"Microsoft.UI.Xaml.Controls.ItemsRepeater";
		return create_known(repeater_name, ARRAYSIZE(repeater_name) - 1, out);
	}
	if (CompareStringOrdinal(buffer, (int)length, L"Microsoft.UI.Xaml.Controls.ItemsRepeaterScrollHost", -1, FALSE) == CSTR_EQUAL) {
		static const WCHAR grid_name[] = L"Windows.UI.Xaml.Controls.Grid";
		return create_known(grid_name, ARRAYSIZE(grid_name) - 1, out);
	}
	if (CompareStringOrdinal(buffer, (int)length, L"Shapr3D.UILibrary.RotatingIcon", -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(buffer, (int)length, L"Shapr3D.Dashboard.OpenDownCommandBar", -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(buffer, (int)length, L"Shapr3D.Dashboard.IndentPanel", -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(buffer, (int)length, L"Microsoft.UI.Xaml.Controls.AnimatedIcon", -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(buffer, (int)length, L"Shapr3D.Editor.NonModals.NonModalPanel", -1, FALSE) == CSTR_EQUAL) {
		static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
		return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
	}
	if (CompareStringOrdinal(buffer, (int)length, L"Microsoft.UI.Xaml.Controls.TextCommandBarFlyout", -1, FALSE) == CSTR_EQUAL) {
		static const WCHAR flyout_name[] = L"Windows.UI.Xaml.Controls.MenuFlyout";
		return create_known(flyout_name, ARRAYSIZE(flyout_name) - 1, out);
	}
	static const WCHAR toggle_menu_item_suffix[] = L"ToggleMenuFlyoutItem";
	if (length >= ARRAYSIZE(toggle_menu_item_suffix) - 1 &&
		CompareStringOrdinal(buffer + length - (ARRAYSIZE(toggle_menu_item_suffix) - 1),
			ARRAYSIZE(toggle_menu_item_suffix) - 1, toggle_menu_item_suffix, -1, FALSE) == CSTR_EQUAL) {
		/* DashboardPage.xaml names ToggleMenuFlyoutItem through its local metadata table, not a stable type id. */
		static const WCHAR item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
		return create_known(item_name, ARRAYSIZE(item_name) - 1, out);
	}
	if (CompareStringOrdinal(buffer, (int)length, L"Shapr3D.Dashboard.NavMenuItemTemplateSelector", -1, FALSE) == CSTR_EQUAL) {
		/* The dashboard's nav selector only customizes a menu that Raven currently leaves inert. */
		static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
		return create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, out);
	}
	{
		const HRESULT known = create_known(buffer, length, out);
		if (CompareStringOrdinal(buffer, (int)length, L"Windows.UI.Xaml.Documents.Run", -1, FALSE) == CSTR_EQUAL) {
			char note[128], ascii[80] = {0};
			WideCharToMultiByte(CP_UTF8, 0, buffer, (int)length, ascii, sizeof ascii - 1, NULL, NULL);
			wsprintfA(note, "raven-xaml: create Run type '%s' known=0x%08lx\n", ascii, (unsigned long)known);
			raven_trace_note(note);
		}
		if (known != CLASS_E_CLASSNOTAVAILABLE)
			return known;
	}
	{
		const HRESULT result = raven_xaml_create_named(buffer, length, out);
		if (FAILED(result)) {
			static unsigned trace_count;
			char note[384], ascii[MAX_NAME * 4] = {0};
			if (trace_count++ < 256) {
				WideCharToMultiByte(CP_UTF8, 0, buffer, (int)length, ascii, sizeof ascii - 1, NULL, NULL);
				wsprintfA(note, "raven-xaml: unavailable local type ref=0x%04x name='%s' hr=0x%08lx\n",
					reference, ascii, (unsigned long)result);
				raven_trace_note(note);
			}
		}
		return result;
	}
}

/* The template-path classes a compiled document names by stable index or through its own tables: ControlTemplate (the
 * value a "Template" property declares) and ContentPresenter (the element inside a template that shows the control's
 * content). Both build through the engine-internal factories, so a document resolves them without a running
 * application's metadata provider and without a catalog entry for the presenter; every other document-named type keeps
 * the provider path. */
static HRESULT create_known(const WCHAR *name, UINT32 length, IInspectable **out)
{
	static const WCHAR grid_name[] = L"Windows.UI.Xaml.Controls.Grid";
	static const WCHAR button_name[] = L"Windows.UI.Xaml.Controls.Button";
	static const WCHAR template_name[] = L"Windows.UI.Xaml.Controls.ControlTemplate";
	static const WCHAR presenter_name[] = L"Windows.UI.Xaml.Controls.ContentPresenter";
	static const WCHAR fonticon_name[] = L"Windows.UI.Xaml.Controls.FontIcon";
	static const WCHAR flyout_name[] = L"Windows.UI.Xaml.Controls.Flyout";
	static const WCHAR menu_flyout_name[] = L"Windows.UI.Xaml.Controls.MenuFlyout";
	static const WCHAR separator_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutSeparator";
	static const WCHAR items_repeater_name[] = L"Microsoft.UI.Xaml.Controls.ItemsRepeater";
	static const WCHAR menu_flyout_item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
	static const WCHAR autosuggestbox_name[] = L"Windows.UI.Xaml.Controls.AutoSuggestBox";
	static const WCHAR listview_name[] = L"Windows.UI.Xaml.Controls.ListView";
	static const WCHAR gridview_name[] = L"Windows.UI.Xaml.Controls.GridView";
	static const WCHAR image_name[] = L"Windows.UI.Xaml.Controls.Image";
	static const WCHAR run_name[] = L"Windows.UI.Xaml.Documents.Run";
	static const WCHAR hyperlink_name[] = L"Windows.UI.Xaml.Documents.Hyperlink";
	static const WCHAR combo_name[] = L"Windows.UI.Xaml.Controls.ComboBox";
	static const WCHAR ellipse_name[] = L"Windows.UI.Xaml.Shapes.Ellipse";
	static const WCHAR data_template_name[] = L"Windows.UI.Xaml.DataTemplate";
	static const WCHAR controls_resources_name[] = L"Microsoft.UI.Xaml.Controls.XamlControlsResources";
	static const WCHAR solid_brush_name[] = L"Microsoft.UI.Xaml.Media.SolidColorBrush";
	static const WCHAR acrylic_brush_name[] = L"Microsoft.UI.Xaml.Media.AcrylicBrush";
	IActivationFactory *factory = NULL;
	HRESULT result;
	*out = NULL;
	if (CompareStringOrdinal(name, (int)length, data_template_name, -1, FALSE) == CSTR_EQUAL)
		return raven_xaml_data_template_create(out);
	if (CompareStringOrdinal(name, (int)length, acrylic_brush_name, -1, FALSE) == CSTR_EQUAL) {
		return raven_acrylic_brush_create(out);
	} else if (CompareStringOrdinal(name, (int)length, solid_brush_name, -1, FALSE) == CSTR_EQUAL) {
		/* The media brush the theme dictionaries build: a projected runtime class the runtime catalog does not carry,
		 * served by the engine (see xaml_styles.c). The Microsoft.UI namespace is what the documents' own xmlns
		 * declares ("using:Microsoft.UI.Xaml.Media"). */
		return raven_solid_brush_create(out);
	} else if (CompareStringOrdinal(name, (int)length, template_name, -1, FALSE) == CSTR_EQUAL) {
		result = raven_xaml_control_template_factory(&factory);
	} else if (CompareStringOrdinal(name, (int)length, grid_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, button_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, presenter_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, fonticon_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, flyout_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, menu_flyout_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, separator_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, items_repeater_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, menu_flyout_item_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, autosuggestbox_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, listview_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, gridview_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, image_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, run_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, hyperlink_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, combo_name, -1, FALSE) == CSTR_EQUAL ||
		CompareStringOrdinal(name, (int)length, ellipse_name, -1, FALSE) == CSTR_EQUAL) {
		HSTRING key = NULL;
		result = WindowsCreateString(name, length, &key);
		if (SUCCEEDED(result)) {
			result = raven_xaml_elements_factory(key, &factory);
			WindowsDeleteString(key);
		}
	} else if (CompareStringOrdinal(name, (int)length, controls_resources_name, -1, FALSE) == CSTR_EQUAL) {
		/* The WinUI 2.x controls dictionary: a real ResourceDictionary of the right runtime class whose WinUI default
		 * content this runtime does not ship (see xaml_dictionary.c). */
		return raven_xaml_dictionary_create_controls_resources(out);
	} else {
		return CLASS_E_CLASSNOTAVAILABLE;
	}
	if (FAILED(result))
		return result;
	if (!factory)
		return CLASS_E_CLASSNOTAVAILABLE;
	result = factory->lpVtbl->ActivateInstance(factory, out);
	factory->lpVtbl->Release(factory);
	return result;
}

static HRESULT read_constant(struct reader *r, const struct metadata *m, struct value *v)
{
	const uint8_t kind = next_byte(r);
	v->kind = value_none;
	v->text = NULL;
	v->length = 0;
	v->integer = 0;
	v->real = 0;
	v->enum_type = 0;
	v->grid_unit = 0;
	memset(v->thickness, 0, sizeof v->thickness);
	switch (kind) {
	case 0:
		return S_OK;
	case 1:
		v->kind = value_bool;
		return S_OK;
	case 2:
		v->kind = value_bool;
		v->integer = 1;
		return S_OK;
	case 3:
		v->kind = value_float;
		v->real = next_f32(r);
		return r->invalid ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : S_OK;
	case 4:
		v->kind = value_integer;
		v->integer = next_i32(r);
		return r->invalid ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : S_OK;
	case 5: {
		const uint16_t reference = next_u16(r);
		if (r->invalid)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:461\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (reference & 0x8000)
			return S_OK;
		v->kind = value_string;
		return metadata_string(m, reference, &v->text, &v->length);
	}
	case 6:
		if (r->end - r->at < 16)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:469\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		for (UINT32 i = 0; i < 4; ++i) v->thickness[i] = next_f32(r);
		v->kind = value_thickness;
		break;
	case 7:
		if (r->end - r->at < 8)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:474\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		v->grid_unit = (uint32_t)next_i32(r);
		v->real = next_f32(r);
		v->kind = value_gridlength;
		break;
	case 11:
		v->enum_type = next_u16(r);
		v->kind = value_enum;
		v->integer = next_i32(r);
		break;
	case 8:
		/* A packed Windows.UI.Color: the constant the theme dictionaries apply to SolidColorBrush.Color and the one the
		 * PushScopeCreateTypeWithConstant nodes build the colour structs from. The four bytes read ARGB, high byte
		 * first — the spelling xbf-dump prints (#aarrggbb). */
		v->kind = value_color;
		v->integer = (uint32_t)next_i32(r);
		break;
	case 9:
		v->kind = value_string;
		return read_string_ref(r, &v->text, &v->length);
	case 10:
		return S_OK;
	default:
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	}
	return r->invalid ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : S_OK;
}

static HRESULT apply_value(IInspectable *object, const WCHAR *name, UINT32 length, const struct value *value)
{
	static const WCHAR name_property[] = L"Name";
	static const WCHAR source_property[] = L"Source";
	__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *dictionary = NULL;

	/* A scope whose object was skipped (a struct the runtime does not activate) still walks its property
	 * assignments; there is nothing to apply them to, the skip convention. */
	if (!object)
		return S_FALSE;
	if (length == ARRAYSIZE(name_property) - 1 && CompareStringOrdinal(name, (int)length, name_property, -1, FALSE) == CSTR_EQUAL) {
		if (value->kind == value_string)
			return raven_xaml_element_set_name(object, value->text, value->length);
		return S_FALSE;
	}
	/* A compiled ResourceDictionary carries its contents by reference: SetValueTypeConvertedConstant ResourceDictionary_Source
	 * names the dictionary document to load, and the setter does the PRI resolution and the nested load. */
	if (length == ARRAYSIZE(source_property) - 1 &&
		CompareStringOrdinal(name, (int)length, source_property, -1, FALSE) == CSTR_EQUAL &&
		SUCCEEDED(IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary))) {
		IInspectable *uri = NULL;
		HRESULT result;
		if (value->kind != value_string) {
			dictionary->lpVtbl->Release(dictionary);
			return value->kind == value_none ? S_FALSE : E_NOTIMPL;
		}
		result = raven_xaml_uri_create(value->text, value->length, &uri);
		if (SUCCEEDED(result)) {
			result = dictionary->lpVtbl->put_Source(dictionary, (uint64_t)(uintptr_t)uri);
			IInspectable_Release(uri);
		}
		dictionary->lpVtbl->Release(dictionary);
		return result;
	}
	switch (value->kind) {
	case value_string:
		{
			HRESULT result = raven_acrylic_brush_set_text(object, name, length, value->text, value->length);
			return result != S_FALSE ? result : raven_xaml_element_set_text(object, name, length, value->text, value->length);
		}
	case value_bool:
	case value_integer:
	case value_enum:
		return raven_xaml_element_set_integer(object, name, length, value->integer);
	case value_float:
		{
			HRESULT result = raven_acrylic_brush_set_float(object, name, length, (float)value->real);
			return result != S_FALSE ? result : raven_xaml_elements_set_float(object, name, length, (float)value->real);
		}
	case value_thickness:
		return raven_xaml_elements_set_thickness(object, name, length, value->thickness[0], value->thickness[1],
			value->thickness[2], value->thickness[3]);
	case value_gridlength:
		return raven_xaml_elements_set_gridlength(object, name, length, value->grid_unit, value->real);
	case value_color:
		/* Apply packed colors to the supported brush properties. */
		if (!object)
			return S_FALSE;
		{
			__x_ABI_CWindows_CUI_CColor color;
			color.A = (BYTE)((value->integer >> 24) & 0xff);
			color.R = (BYTE)((value->integer >> 16) & 0xff);
			color.G = (BYTE)((value->integer >> 8) & 0xff);
			color.B = (BYTE)(value->integer & 0xff);
			HRESULT result = raven_acrylic_brush_set_color(object, name, length, &color);
			return result != S_FALSE ? result : raven_solid_brush_put_color(object, &color);
		}
	default:
		return S_FALSE;
	}
}

static HRESULT use_target(const struct metadata *m, uint16_t reference, IInspectable *target, IInspectable **out)
{
	WCHAR buffer[MAX_NAME];
	const WCHAR *expected;
	UINT32 length;
	HSTRING actual = NULL;
	HRESULT result;
	if (reference == (0x8000 | 31)) {
		IInspectable *application = NULL;
		result = IInspectable_QueryInterface(target, &IID__x_ABI_CWindows_CUI_CXaml_CIApplication, (void **)&application);
		if (application) IInspectable_Release(application);
		if (FAILED(result)) return result;
	} else {
		if (reference & 0x8000) {
			expected = raven_xaml_class_by_stable(reference & 0x7fff);
			if (!expected) { raven_trace_not_implemented(__func__); return E_NOTIMPL; }
			length = (UINT32)lstrlenW(expected);
		} else {
			result = metadata_type_name(m, reference, buffer, ARRAYSIZE(buffer), &length);
			if (FAILED(result)) return result;
			expected = buffer;
		}
		if (reference == (0x8000 | 525)) {
			/* The compiled page binds its root by the stable Page entry while the instance is the app's derived
			 * class, and the managed CCW's runtime class name is not a usable class name (the traced Shapr3D page
			 * answers "Windows.UI.Xaml.IDependencyObject"). The IPage face is the binding the document needs: a
			 * target that answers it is the page the document was compiled for. */
			__x_ABI_CWindows_CUI_CXaml_CControls_CIPage *page_face = NULL;
			result = IInspectable_QueryInterface(target, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPage, (void **)&page_face);
			if (SUCCEEDED(result) && page_face) {
				page_face->lpVtbl->Release(page_face);
				IInspectable_AddRef(target);
				*out = target;
				return S_OK;
			}
		}
		if (reference == (0x8000 | 491)) {
			/* The same derivation for the UserControl roots the UILibrary controls' XBFs bind: the derived class's
			 * runtime class name does not carry the base segment, but the instance the framework created derives
			 * from UserControl, so the IUserControl face is the binding the document needs (the IID is the winmd's
			 * A7A69EC9-EA35-4679-BF29-F4F09286D314, the one xaml_controls.c's factory composes). */
			static const IID IID_loader_usercontrol = {0xa7a69ec9, 0xea35, 0x4679,
				{0xbf, 0x29, 0xf4, 0xf0, 0x92, 0x86, 0xd3, 0x14}};
			IUnknown *usercontrol_face = NULL;
			result = IInspectable_QueryInterface(target, &IID_loader_usercontrol, (void **)&usercontrol_face);
			if (SUCCEEDED(result) && usercontrol_face) {
				IUnknown_Release(usercontrol_face);
				IInspectable_AddRef(target);
				*out = target;
				return S_OK;
			}
		}
		result = IInspectable_GetRuntimeClassName(target, &actual);
		if (FAILED(result)) return result;
		UINT32 actual_length = 0;
		const WCHAR *actual_text = WindowsGetStringRawBuffer(actual, &actual_length);
		BOOL matches = actual_length == length && CompareStringOrdinal(actual_text, (int)actual_length, expected, (int)length, FALSE) == CSTR_EQUAL;
		if (!matches) {
			/* A compiled page binds its root by the base class the stable table carries ("Page" for the app's
			 * WelcomePage) while the instance is the derived class, whose runtime class name the CCW reports
			 * most-derived. Windows binds the document to the instance it created for it, so the derived name
			 * satisfies the base reference when its final segment carries the expected segment as a suffix. */
			const WCHAR *expected_short = expected + length;
			while (expected_short > expected && expected_short[-1] != L'.') --expected_short;
			UINT32 expected_short_length = length - (UINT32)(expected_short - expected);
			const WCHAR *actual_short = actual_text + actual_length;
			while (actual_short > actual_text && actual_short[-1] != L'.') --actual_short;
			UINT32 actual_short_length = actual_length - (UINT32)(actual_short - actual_text);
			matches = actual_short_length >= expected_short_length &&
				CompareStringOrdinal(actual_short + actual_short_length - expected_short_length,
					(int)expected_short_length, expected_short, (int)expected_short_length, FALSE) == CSTR_EQUAL;
			if (matches) {
				char note[96];
				wsprintfA(note, "raven-xaml: target bound by derived name (%ls)\n", actual_short);
				raven_trace_note(note);
			} else if (length < 8 || CompareStringOrdinal(expected, 8, L"Windows.", 8, FALSE) != CSTR_EQUAL) {
				/* A root can also name an app type the document's xmlns binds (`using:Shapr3D.AppCommon` roots
				 * like ConfirmDialogBase — the type table carries the namespaced name, so the Windows.-namespace
				 * guard is what separates system roots from app roots). The managed CCW cannot name its class at
				 * all — it answers the documented IDependencyObject placeholder — and Windows binds the document
				 * to the instance the caller created for it, the very object LoadComponent received. A
				 * non-Windows expected name against that placeholder is the identity binding, not a mismatch. */
				static const WCHAR placeholder[] = L"Windows.UI.Xaml.IDependencyObject";
				matches = actual_length == ARRAYSIZE(placeholder) - 1 &&
					CompareStringOrdinal(actual_text, (int)actual_length, placeholder, -1, FALSE) == CSTR_EQUAL;
				if (matches) {
					char note[96];
					wsprintfA(note, "raven-xaml: target bound by identity for the app root (%ls)\n", expected_short);
					raven_trace_note(note);
				}
			}
		}
		WindowsDeleteString(actual);
		if (!matches) {
			char note[128];
			UINT32 shown = actual_length < 90 ? actual_length : 90;
			wsprintfA(note, "raven-xaml: target runtime class '");
			for (UINT32 index = 0; index < shown; ++index)
				note[32 + index] = (char)actual_text[index];
			lstrcpyA(note + 32 + shown, "' refused the documented root type\n");
			raven_trace_note(note);
			{ RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
		}
	}
	IInspectable_AddRef(target);
	*out = target;
	return S_OK;
}

typedef __x_ABI_CWindows_CUI_CXaml_CIApplication application_i;
typedef __x_ABI_CWindows_CUI_CXaml_CIResourceDictionary dictionary_i;
typedef __FIVector_1_Windows__CUI__CXaml__CResourceDictionary dictionary_vector_i;

static BOOL is_application_dictionary(IInspectable *parent, IInspectable *child)
{
	application_i *app = NULL;
	dictionary_i *dictionary = NULL;
	BOOL found = SUCCEEDED(IInspectable_QueryInterface(parent, &IID__x_ABI_CWindows_CUI_CXaml_CIApplication, (void **)&app)) && app &&
		SUCCEEDED(IInspectable_QueryInterface(child, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary)) && dictionary;
	if (dictionary) dictionary->lpVtbl->Release(dictionary);
	if (app) app->lpVtbl->Release(app);
	return found;
}
static HRESULT set_application_resources(IInspectable *parent, IInspectable *child)
{
	application_i *app = NULL;
	HRESULT result = IInspectable_QueryInterface(parent, &IID__x_ABI_CWindows_CUI_CXaml_CIApplication, (void **)&app);
	if (FAILED(result)) return result;
	result = app->lpVtbl->put_Resources(app, child);
	app->lpVtbl->Release(app);
	return result;
}
/* One open scope. kind 0 is an element scope; 1 a ControlTemplate whose root element has not arrived; 2 a
 * ControlTemplate whose root is attached. A template scope defers its application to the target the pending property
 * named until the scope pops — the compiled document creates the template object before the elements inside it, and the
 * control must store the template only once its root is attached, so the presenter binding (and every later read of the
 * template) sees the final tree. The deferred target is a borrowed pointer into the scope below. */
struct scope {
	IInspectable *object;
	unsigned char kind;
	IInspectable *deferred_target;
	const WCHAR *deferred_name;
	UINT32 deferred_length;
};

/* A Source setter can synchronously start another load before its parent's resources are published. */
struct ambient_frame {
	const struct scope *stack;
	size_t depth;
	struct ambient_frame *previous;
};
static DWORD ambient_tls = TLS_OUT_OF_INDEXES;
static DWORD deferred_tls = TLS_OUT_OF_INDEXES;

BOOL raven_xaml_loader_notify(DWORD reason, void *reserved)
{
	(void)reserved;
	if (reason == DLL_PROCESS_ATTACH) {
		ambient_tls = TlsAlloc();
		deferred_tls = TlsAlloc();
		return ambient_tls != TLS_OUT_OF_INDEXES && deferred_tls != TLS_OUT_OF_INDEXES;
	}
	if (reason == DLL_PROCESS_DETACH && ambient_tls != TLS_OUT_OF_INDEXES) {
		TlsFree(ambient_tls);
		if (deferred_tls != TLS_OUT_OF_INDEXES) TlsFree(deferred_tls);
		ambient_tls = TLS_OUT_OF_INDEXES;
	}
	return TRUE;
}

/* The application's resource dictionary: the last stage of a lookup. Owned by the caller. */
static HRESULT application_resources(IInspectable **out)
{
	IInspectable *current = NULL;
	application_i *app = NULL;
	HRESULT result;
	*out = NULL;
	result = raven_xaml_application_current(&current);
	if (FAILED(result) || !current)
		return E_BOUNDS;
	result = IInspectable_QueryInterface(current, &IID__x_ABI_CWindows_CUI_CXaml_CIApplication, (void **)&app);
	IInspectable_Release(current);
	if (FAILED(result) || !app)
		return E_BOUNDS;
	result = app->lpVtbl->get_Resources(app, out);
	app->lpVtbl->Release(app);
	if (SUCCEEDED(result) && !*out)
		return E_BOUNDS;
	return result;
}

/* The theme a ThemeResource lookup selects: the application's requested theme, named the way ThemeDictionaries keys are.
 * Without an application (or with the default Light theme) the "Light" selector applies; "Default" is the fallback. */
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

/* The value a StaticResource or ThemeResource names: the resources of the innermost scope first, then each enclosing scope,
 * then Application.Resources. Within one dictionary the lookup handles merged dictionaries (newest-first) and, for a theme
 * resource, the theme stage. An entry may itself be a resource reference from ProvideStaticResourceValue/
 * ProvideThemeResourceValue; the reference is followed through the same lookup, bounded so a cycle ends the search. */
#define RESOURCE_HOPS 16
static BOOL trace_dashboard_resource(const WCHAR *text);

static BOOL is_map_object(IInspectable *object);
static HRESULT materialize_resource(IInspectable *dictionary, const WCHAR *key, UINT32 length);
static HRESULT lookup_resource(IInspectable *dictionary, const WCHAR *key, UINT32 length,
	const WCHAR *theme, UINT32 theme_length, IInspectable **out)
{
	HRESULT result = materialize_resource(dictionary, key, length);
	if (result == E_NOINTERFACE) {
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) && trace_dashboard_resource(key)) {
			char note[192];
			wsprintfA(note, "resource materialization unsupported key=<%.*S> dictionary=%p\r\n",
				length < 100 ? (int)length : 100, key, dictionary);
			raven_trace_resource_note(note);
		}
		/* The active deferred stream may not own this dictionary or may be unable to realize its deferred entry. That
		 * does not make the dictionary itself unreadable: still try its materialized map entries and merged children. */
		result = E_BOUNDS;
	}
	if (FAILED(result) && result != E_BOUNDS) return result;
	/* StaticResource shares initial theme selection; ThemeResource can also reevaluate after a theme change. */
	result = raven_xaml_dictionary_lookup_theme(dictionary, key, length, theme, theme_length, out);
	if (result == E_NOINTERFACE) {
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) && trace_dashboard_resource(key)) {
			char note[192];
			wsprintfA(note, "resource lookup unsupported key=<%.*S> dictionary=%p\r\n",
				length < 100 ? (int)length : 100, key, dictionary);
			raven_trace_resource_note(note);
		}
		return E_BOUNDS;
	}
	return result;
}

static HRESULT resolve_resource(const struct scope *stack, size_t depth, int theme_resource, const WCHAR *key,
	UINT32 length, IInspectable **out, int hops, const WCHAR *effective_theme, UINT32 effective_theme_length);

static HRESULT resolve_follow(const struct scope *stack, size_t depth, IInspectable *value, IInspectable **out, int hops,
	const WCHAR *effective_theme, UINT32 effective_theme_length)
{
	const WCHAR *key = NULL;
	UINT32 length = 0;
	BOOL theme = FALSE;
	if (!raven_xaml_resource_reference_key(value, &key, &length, &theme))
		return S_OK;
	value->lpVtbl->Release(value);
	*out = NULL;
	if (hops >= RESOURCE_HOPS)
		return E_BOUNDS;
	return resolve_resource(stack, depth, theme, key, length, out, hops + 1, effective_theme, effective_theme_length);
}

static HRESULT resolve_resource(const struct scope *stack, size_t depth, int theme_resource, const WCHAR *key,
	UINT32 length, IInspectable **out, int hops, const WCHAR *effective_theme, UINT32 effective_theme_length)
{
	const WCHAR *theme = NULL;
	UINT32 theme_length = 0;
	IInspectable *dictionary = NULL;
	HRESULT result = E_BOUNDS;
	*out = NULL;
	if (effective_theme) { theme = effective_theme; theme_length = effective_theme_length; }
	else requested_theme_name(&theme, &theme_length);
	for (size_t index = depth; index; ) {
		IInspectable *scope_object = stack[--index].object;
		BOOL dictionary_owned = TRUE;
		result = raven_xaml_element_resources_existing(scope_object, &dictionary);
		if (trace_dashboard_resource(key)) {
			char note[320];
			wsprintfA(note, "resource scope key=<%.*S> index=%u scope=%08lx%08lx getter=0x%08lx dictionary=%08lx%08lx\r\n",
				length < 100 ? (int)length : 100, key, (unsigned)index,
				(unsigned long)((uintptr_t)scope_object >> 32), (unsigned long)(uintptr_t)scope_object,
				(unsigned long)result,
				(unsigned long)((uintptr_t)dictionary >> 32), (unsigned long)(uintptr_t)dictionary);
			raven_trace_note(note);
		}
		if (FAILED(result) && result != E_BOUNDS) return result;
		if (!dictionary && scope_object && is_map_object(scope_object)) { dictionary = scope_object; dictionary_owned = FALSE; }
		if (!dictionary)
			continue;
		result = lookup_resource(dictionary, key, length, theme, theme_length, out);
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) && trace_dashboard_resource(key)) {
			char note[384];
			wsprintfA(note, "probe key=<%.*S> scope=%08lx%08lx dictionary=%08lx%08lx result=0x%08lx value=%08lx%08lx\r\n",
				length < 100 ? (int)length : 100, key,
				(unsigned long)((uintptr_t)scope_object >> 32), (unsigned long)(uintptr_t)scope_object,
				(unsigned long)((uintptr_t)dictionary >> 32), (unsigned long)(uintptr_t)dictionary,
				(unsigned long)result,
				(unsigned long)((uintptr_t)(*out) >> 32), (unsigned long)(uintptr_t)(*out));
			raven_trace_resource_note(note);
		}
		if (dictionary_owned) IInspectable_Release(dictionary);
		dictionary = NULL;
		if (FAILED(result) && result != E_BOUNDS) return result;
		if (result == S_OK && *out)
			return resolve_follow(stack, depth, *out, out, hops, effective_theme, effective_theme_length);
	}
	for (struct ambient_frame *frame = TlsGetValue(ambient_tls); frame; frame = frame->previous) {
		for (size_t index = frame->depth; index; ) {
			IInspectable *scope_object = frame->stack[--index].object;
			BOOL dictionary_owned = TRUE;
			result = raven_xaml_element_resources_existing(scope_object, &dictionary);
			if (FAILED(result) && result != E_BOUNDS) return result;
			if (!dictionary && scope_object && is_map_object(scope_object)) { dictionary = scope_object; dictionary_owned = FALSE; }
			if (!dictionary) continue;
			result = lookup_resource(dictionary, key, length, theme, theme_length, out);
			if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) && trace_dashboard_resource(key)) {
				char note[384];
				wsprintfA(note, "ambient probe key=<%.*S> scope=%08lx%08lx dictionary=%08lx%08lx result=0x%08lx value=%08lx%08lx\r\n",
					length < 100 ? (int)length : 100, key,
					(unsigned long)((uintptr_t)scope_object >> 32), (unsigned long)(uintptr_t)scope_object,
					(unsigned long)((uintptr_t)dictionary >> 32), (unsigned long)(uintptr_t)dictionary,
					(unsigned long)result,
					(unsigned long)((uintptr_t)(*out) >> 32), (unsigned long)(uintptr_t)(*out));
				raven_trace_resource_note(note);
			}
			if (dictionary_owned) IInspectable_Release(dictionary);
			dictionary = NULL;
			if (FAILED(result) && result != E_BOUNDS) return result;
			if (result == S_OK && *out)
				return resolve_follow(stack, depth, *out, out, hops, effective_theme, effective_theme_length);
		}
	}
	result = application_resources(&dictionary);
	if (SUCCEEDED(result) && dictionary) {
		result = lookup_resource(dictionary, key, length, theme, theme_length, out);
		IInspectable_Release(dictionary);
		if (FAILED(result) && result != E_BOUNDS) return result;
		if (result == S_OK && *out)
			return resolve_follow(stack, depth, *out, out, hops, effective_theme, effective_theme_length);
	}
	/* Below the application's own chain: the framework theme dictionary, the WinUI package's theme documents — the
	 * styles and theme resources an application looks up by key live there when its own dictionaries do not carry
	 * them (the same fallback the map face serves). */
	result = raven_xaml_dictionary_lookup_framework(key, length, out);
	if (SUCCEEDED(result) && *out)
		return resolve_follow(stack, depth, *out, out, hops, effective_theme, effective_theme_length);
	if (!effective_theme) requested_theme_name(&effective_theme, &effective_theme_length);
	result = raven_xaml_system_color(key, length, effective_theme, effective_theme_length, out);
	if (result != S_FALSE)
		return result;
	/* Below every dictionary: the platform's own default styles, which compiled documents base their styles on. */
	result = raven_xaml_platform_resource(key, length, out);
	return result == S_FALSE ? E_BOUNDS : result;
}

static void trace_resource_failure(const WCHAR *key, UINT32 length, IInspectable *value)
{
	HSTRING text = NULL;
	OutputDebugStringA("raven-xaml: resource ");
	if (SUCCEEDED(WindowsCreateString(key, length, &text))) {
		OutputDebugStringW(WindowsGetStringRawBuffer(text, NULL));
		WindowsDeleteString(text); text = NULL;
	}
	if (value && SUCCEEDED(value->lpVtbl->GetRuntimeClassName(value, &text))) {
		OutputDebugStringA(" resolved as ");
		OutputDebugStringW(WindowsGetStringRawBuffer(text, NULL));
		WindowsDeleteString(text);
	} else OutputDebugStringA(" was not resolved");
	OutputDebugStringA("\n");
}

static HRESULT get_merged_dictionaries(IInspectable *object, IInspectable **out)
{
	dictionary_i *dictionary = NULL;
	if (!object || !out) return E_POINTER;
	*out = NULL;
	HRESULT result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary);
	if (FAILED(result)) return result;
	result = dictionary->lpVtbl->get_MergedDictionaries(dictionary, (void **)out);
	dictionary->lpVtbl->Release(dictionary);
	return result;
}
static HRESULT get_theme_dictionaries(IInspectable *object, IInspectable **out)
{
	dictionary_i *dictionary = NULL;
	if (!object || !out) return E_POINTER;
	*out = NULL;
	HRESULT result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary);
	if (FAILED(result)) return result;
	result = dictionary->lpVtbl->get_ThemeDictionaries(dictionary, (uint64_t)(uintptr_t)out);
	dictionary->lpVtbl->Release(dictionary);
	return result;
}

/* The element collection a panel or grid owns: Children on the panel face, the layout tracks on the grid. */
static HRESULT element_collection_property(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable **out)
{
	if (!object || !out) return E_POINTER;
	*out = NULL;
	/* The dashboard's CommandBar stand-in is a Grid: keep its primary command controls as panel children. */
	if (length == 15 && !memcmp(name, L"PrimaryCommands", 15 * sizeof(WCHAR))) {
		__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel *panel = NULL;
		HRESULT result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel);
		if (FAILED(result)) return result;
		result = panel->lpVtbl->get_Children(panel, (uint64_t)(uintptr_t)out);
		panel->lpVtbl->Release(panel);
		return result;
	}
	/* The visual-state tree's collections (VisualStateManager.VisualStateGroups, a group's States, a state's
	 * Setters) before the panel and grid faces: the shape elements and the visual-state objects answer them. */
	if ((length == 5 && !memcmp(name, L"Items", 5 * sizeof(WCHAR))) ||
		(length == 17 && !memcmp(name, L"VisualStateGroups", 17 * sizeof(WCHAR))) ||
		(length == 6 && !memcmp(name, L"States", 6 * sizeof(WCHAR))) ||
		(length == 7 && !memcmp(name, L"Setters", 7 * sizeof(WCHAR)))) {
		HRESULT result = raven_xaml_elements_named_collection(object, name, length, out);
		const BOOL visual_states = length == 17 && !memcmp(name, L"VisualStateGroups", 17 * sizeof(WCHAR));
		if (result != S_FALSE && !(visual_states && result == E_NOINTERFACE))
			return result;
		*out = NULL;
		/* VisualStateManager groups are declarative state wiring. The renderer starts from the authored base state,
		 * so a control without a native visual-state collection can safely skip this scope instead of failing its XBF. */
		if ((length == 5 && !memcmp(name, L"Items", 5 * sizeof(WCHAR))) ||
			visual_states)
			return S_FALSE;
	}
	if (length == 7 && !memcmp(name, L"Inlines", 7 * sizeof(WCHAR))) {
		__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock *textblock = NULL;
		HRESULT result = IInspectable_QueryInterface(object,
			&IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock);
		if (FAILED(result)) return result;
		result = textblock->lpVtbl->get_Inlines(textblock, (uint64_t)(uintptr_t)out);
		textblock->lpVtbl->Release(textblock);
		return result;
	}
	if (length == 8 && !memcmp(name, L"Children", 8 * sizeof(WCHAR))) {
		__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel *panel = NULL;
		HRESULT result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel);
		if (FAILED(result)) return result;
		result = panel->lpVtbl->get_Children(panel, (uint64_t)(uintptr_t)out);
		panel->lpVtbl->Release(panel);
		return result;
	}
	{
		__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid *grid = NULL;
		HRESULT result = IInspectable_QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid);
		if (FAILED(result)) return result;
		result = length == 14 ? grid->lpVtbl->get_RowDefinitions(grid, (uint64_t)(uintptr_t)out) :
			grid->lpVtbl->get_ColumnDefinitions(grid, (uint64_t)(uintptr_t)out);
		grid->lpVtbl->Release(grid);
		return result;
	}
}
/* The engine's interface faces live inside raven-xaml.dll's image; a face answering from outside it is freed
 * memory reused by another allocation. The module range comes from this translation unit's own address. */
static HRESULT append_dictionary(IInspectable *collection, IInspectable *item);
static int vector_face_plausible(const void *face)
{
	if ((uintptr_t)face <= 0x10000 || ((uintptr_t)face & 7) != 0)
		return 0;
	const void *const vtable = *(const void *const *)face;
	if ((uintptr_t)vtable <= 0x10000 || ((uintptr_t)vtable & 7) != 0)
		return 0;
	HMODULE module = NULL;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		(LPCWSTR)append_dictionary, &module) || !module)
		return 0;
	MEMORY_BASIC_INFORMATION info;
	if (!VirtualQuery(vtable, &info, sizeof info))
		return 0;
	return info.AllocationBase == module;
}

static HRESULT append_dictionary(IInspectable *collection, IInspectable *item)
{
	dictionary_vector_i *vector = NULL;
	dictionary_i *dictionary = NULL;
	HRESULT result;
	if (!collection || !item) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	result = IInspectable_QueryInterface(collection, &IID___FIVector_1_Windows__CUI__CXaml__CResourceDictionary, (void **)&vector);
	if (SUCCEEDED(result)) result = IInspectable_QueryInterface(item, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary);
	if (SUCCEEDED(result)) result = vector->lpVtbl->Append(vector, dictionary);
	if (dictionary) dictionary->lpVtbl->Release(dictionary);
	if (vector) vector->lpVtbl->Release(vector);
	if (SUCCEEDED(result)) return result;
	/* The element collections a compiled page pushes (Children, RowDefinitions, ColumnDefinitions): the
	 * parameterized IVector`1 instances the engine's panels and grids hand out. The GUIDs are the instantiations
	 * xaml_elements.c derives and validates; the vtable is the twelve IVector`1 methods after the IInspectable
	 * six and the loader only appends. */
	{
		static const IID vector_ui_element_iid = {0xb4c1e3ac, 0x8768, 0x5b9d, {0xa6, 0x61, 0xf6, 0x33, 0x30, 0xb8, 0x50, 0x7b}};
		static const IID vector_row_definition_iid = {0x2a17524a, 0x48ef, 0x579b, {0x9e, 0x63, 0xe1, 0xce, 0x52, 0xad, 0xca, 0xe2}};
		static const IID vector_column_definition_iid = {0xcaf7c66c, 0x1ccb, 0x5ada, {0xaf, 0xce, 0xfc, 0x62, 0xd2, 0xdb, 0x2c, 0x66}};
		struct element_vector_vtbl {
			HRESULT (STDMETHODCALLTYPE *QueryInterface)(IInspectable *, REFIID, void **);
			ULONG (STDMETHODCALLTYPE *AddRef)(IInspectable *);
			ULONG (STDMETHODCALLTYPE *Release)(IInspectable *);
			HRESULT (STDMETHODCALLTYPE *GetIids)(IInspectable *, ULONG *, IID **);
			HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IInspectable *, HSTRING *);
			HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IInspectable *, TrustLevel *);
			HRESULT (STDMETHODCALLTYPE *GetAt)(IInspectable *, UINT32, void **);
			HRESULT (STDMETHODCALLTYPE *get_Size)(IInspectable *, UINT32 *);
			HRESULT (STDMETHODCALLTYPE *GetView)(IInspectable *, void **);
			HRESULT (STDMETHODCALLTYPE *IndexOf)(IInspectable *, void *, UINT32 *, boolean *);
			HRESULT (STDMETHODCALLTYPE *SetAt)(IInspectable *, UINT32, void *);
			HRESULT (STDMETHODCALLTYPE *InsertAt)(IInspectable *, UINT32, void *);
			HRESULT (STDMETHODCALLTYPE *RemoveAt)(IInspectable *, UINT32);
			HRESULT (STDMETHODCALLTYPE *Append)(IInspectable *, void *);
		};
		struct element_vector { const struct element_vector_vtbl *lpVtbl; } *vector2 = NULL;
		const IID element_iids[3] = {vector_ui_element_iid, vector_row_definition_iid, vector_column_definition_iid};
		for (int attempt = 0; attempt < 3; ++attempt) {
			result = IInspectable_QueryInterface(collection, &element_iids[attempt], (void **)&vector2);
			if (FAILED(result) || !vector2) continue;
			/* A face whose vtable leaves this module means the collection was freed and its memory reused —
			 * the engine's vectors live in raven-xaml.dll's image, so a call through such a face is a jump
			 * into foreign memory. The element-face guards in xaml_elements.c cover delivery; the append
			 * path needs its own. */
			if (!vector_face_plausible(vector2)) {
				char line[130];
				wsprintfA(line, "raven-xaml: append into %p answered %p with foreign vtable %p; freed, append skipped\n",
					(void *)collection, (void *)vector2, vector2 ? vector2->lpVtbl : NULL);
				raven_trace_note(line);
				IInspectable_Release((IInspectable *)vector2);
				vector2 = NULL;
				result = E_NOINTERFACE;
				continue;
			}
			/* The vtbl-typed alias must go through the face's lpVtbl: reading the member off the object
			 * itself walks past the engine's 56-byte children_vector into heap reuse (the wild call the
			 * traced Shapr3D launch died in). */
			result = vector2->lpVtbl->Append((IInspectable *)vector2, item);
			IInspectable_Release((IInspectable *)vector2);
			if (SUCCEEDED(result)) return result;
		}
	}
	return result;
}

/* A map scope is the ThemeDictionaries property or a dictionary document's own object: either way the node that closes a
 * value scope hands the value to a keyed insertion instead of a collection append. */
static BOOL is_map_object(IInspectable *object)
{
	__FIMap_2_IInspectable_IInspectable *map = NULL;
	BOOL found;
	if (!object) return FALSE;
	found = SUCCEEDED(IInspectable_QueryInterface(object, &IID___FIMap_2_IInspectable_IInspectable, (void **)&map)) && map;
	if (map) map->lpVtbl->Release(map);
	return found;
}

/* AddToDictionaryWithKey: the value is the object the just-closed scope attached, or the constant the PushConstant node before
 * the key carried (the encoding for a primitive entry such as a string resource). The key is an XBF string, boxed so the
 * dictionary's content comparison sees it exactly as the compiled markup's other string keys. Only string values have a box
 * the loader can build today; the numeric and color constants arrive with the resource-value boxing of the style stage and
 * are refused here rather than inserted as the wrong type. */
static HRESULT add_to_dictionary(IInspectable *object, const struct value *key, IInspectable *value,
	const struct value *constant)
{
	__FIMap_2_IInspectable_IInspectable *map = NULL;
	IInspectable *key_object = NULL, *value_object = NULL;
	boolean replaced = FALSE;
	HRESULT result;
	if (!key)
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	if (!object) {
		char note[256], key_name[128] = {0};
		if (key->kind == value_string && key->text)
			WideCharToMultiByte(CP_UTF8, 0, key->text, (int)key->length, key_name, sizeof key_name - 1, NULL, NULL);
		wsprintfA(note, "raven-xaml: dictionary entry skipped (missing dictionary target key='%s')\n", key_name);
		raven_trace_note(note);
		return S_FALSE;
	}
	if (key->kind != value_string || !key->text) {
		/* XBF dictionaries can use projected value objects as keys. This loader can preserve string keys but has no
		 * reliable identity box for every struct/type key; skip that resource entry instead of aborting the owning page. */
		raven_trace_note("raven-xaml: dictionary entry skipped (non-string key)\n");
		return S_FALSE;
	}
	result = IInspectable_QueryInterface(object, &IID___FIMap_2_IInspectable_IInspectable, (void **)&map);
	if (FAILED(result))
		return result;
	key_object = raven_xaml_boxed_string(key->text, key->length);
	if (!key_object) { result = E_OUTOFMEMORY; goto done; }
	if (value)
		value_object = value;
	else if (constant && constant->kind == value_string && constant->text)
		value_object = raven_xaml_boxed_string(constant->text, constant->length);
	else if (constant && constant->kind == value_color) {
		/* The value constants the framework dictionaries key directly: a packed ARGB colour boxes into the engine's
		 * colour value, the same object the node-22 choreography builds for the app's own dictionaries. */
		__x_ABI_CWindows_CUI_CColor color;
		color.A = (BYTE)((constant->integer >> 24) & 0xff);
		color.R = (BYTE)((constant->integer >> 16) & 0xff);
		color.G = (BYTE)((constant->integer >> 8) & 0xff);
		color.B = (BYTE)(constant->integer & 0xff);
		if (FAILED(raven_color_value_create(&color, &value_object)))
			value_object = NULL;
	} else if (constant && constant->kind == value_enum) {
		/* An enum constant boxes through the engine's enum value, the runtime class the stable table names. */
		const WCHAR *enum_name = raven_xaml_class_by_stable(constant->enum_type);
		if (enum_name && FAILED(raven_enum_value_create(enum_name, (UINT32)lstrlenW(enum_name),
			(INT32)constant->integer, &value_object)))
			value_object = NULL;
	}

	if (!value_object) {
		result = E_NOTIMPL;
		goto done;
	}
	result = map->lpVtbl->Insert(map, key_object, value_object, &replaced);
done:
	if (value_object && value_object != value) IInspectable_Release(value_object);
	if (key_object) IInspectable_Release(key_object);
	if (map) map->lpVtbl->Release(map);
	return result;
}

/* AddToDictionary: the entry whose key the value carries itself. A Style enters under its TargetType — the implicit key
 * a compiled dictionary uses for the un-keyed style form — read back from the style's own TargetType slot and boxed like
 * every other string key. A value without a TargetType, or a target that is not a map, refuses. */
static HRESULT add_with_implicit_key(IInspectable *object, IInspectable *value)
{
	__FIMap_2_IInspectable_IInspectable *map = NULL;
	__x_ABI_CWindows_CUI_CXaml_CIStyle *style = NULL;
	__x_ABI_CWindows_CUI_CXaml_CInterop_CTypeName target_type;
	IInspectable *key = NULL;
	HSTRING name = NULL;
	INT32 length = 0;
	const WCHAR *text;
	boolean replaced = FALSE;
	HRESULT result;
	if (!object || !value)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:923\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (FAILED(value->lpVtbl->QueryInterface(value, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle, (void **)&style)) || !style)
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	target_type.Name = NULL;
	target_type.Kind = TypeKind_Metadata;
	result = style->lpVtbl->get_TargetType(style, &target_type);
	style->lpVtbl->Release(style);
	if (FAILED(result))
		return result;
	name = target_type.Name;
	if (!name) {
		WindowsDeleteString(name);
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	}
	text = WindowsGetStringRawBuffer(name, &length);
	if (!text || length <= 0) {
		WindowsDeleteString(name);
		{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
	}
	result = IInspectable_QueryInterface(object, &IID___FIMap_2_IInspectable_IInspectable, (void **)&map);
	if (FAILED(result)) {
		WindowsDeleteString(name);
		return result;
	}
	key = raven_xaml_boxed_string(text, (UINT32)length);
	WindowsDeleteString(name);
	if (!key) {
		map->lpVtbl->Release(map);
		return E_OUTOFMEMORY;
	}
	result = map->lpVtbl->Insert(map, key, value, &replaced);
	map->lpVtbl->Release(map);
	key->lpVtbl->Release(key);
	return result;
}

#define LOADER_DEPTH 64
/* The containers a SetCustomRuntimeData payload is built from. Every reader answers whether the stream stayed inside its
 * declared extent; a payload that runs past the substream is a malformed document, not an unapplied feature. */
static int skip_token_vector(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index)
		next_vint(r);
	return !r->invalid;
}

/* A legacy resource map: xstring key to stream token. */
static int skip_resource_map(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index) {
		next_u16(r);
		next_vint(r);
	}
	return !r->invalid;
}

static int skip_string_vector(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index)
		next_u16(r);
	return !r->invalid;
}

/* A conditional resource map: xstring key to a vector of stream tokens (the objects the predicates guard). */
static int skip_conditional_map(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index) {
		next_u16(r);
		if (!skip_token_vector(r))
			return 0;
	}
	return !r->invalid;
}

/* The v4 key carries a fixed-width 64-bit hash beside the string. */
static int skip_key_pair(struct reader *r)
{
	next_u16(r);
	if (r->invalid || r->end - r->at < 8) {
		r->invalid = 1;
		return 0;
	}
	r->at += 8;
	return 1;
}

static int skip_key_map(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index)
		if (!skip_key_pair(r))
			return 0;
	return !r->invalid;
}

static int skip_conditional_key_map(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index)
		if (!skip_key_pair(r) || !skip_token_vector(r))
			return 0;
	return !r->invalid;
}

/* The conditionally declared objects: an object token and the predicates that guard it (a type reference and its
 * arguments string). */
static int skip_predicates(struct reader *r)
{
	const uint32_t count = (uint32_t)next_vint(r);
	if (r->invalid || count > 0x10000)
		return 0;
	for (uint32_t index = 0; index < count; ++index) {
		next_vint(r); /* guarded object token */
		const uint32_t guarded = (uint32_t)next_vint(r);
		if (r->invalid || guarded > 0x10000)
			return 0;
		for (uint32_t predicate = 0; predicate < guarded; ++predicate) {
			next_u16(r);
			next_u16(r);
		}
	}
	return !r->invalid;
}

/* Style_v2 setters carry a property and either a constant, string, or deferred stream offset. */
static int skip_style_v2_setters(struct reader *r, const struct metadata *m)
{
	const uint32_t setters = (uint32_t)next_vint(r);
	if (r->invalid || setters > 0x10000)
		return 0;
	for (uint32_t index = 0; index < setters; ++index) {
		const uint32_t flags = (uint32_t)next_vint(r);
		const uint32_t value_flags = flags & 0x6f;
		if (r->invalid || flags > 0xff || (value_flags && (value_flags & (value_flags - 1))))
			return 0;
		next_u16(r); /* resolved property, or property name */
		if (!(flags & 0x10))
			next_u16(r); /* owner type */
		if (value_flags == 0x20) {
			struct value ignored = {value_none, NULL, 0, 0, 0};
			if (FAILED(read_constant(r, m, &ignored)))
				return 0;
		} else if (value_flags == 0x04) {
			next_u16(r); /* shared string */
		} else if (value_flags) {
			next_vint(r); /* deferred value or setter offset */
		}
		if (r->invalid)
			return 0;
	}
	return 1;
}

/* The VisualStateGroupCollection custom runtime data (the CustomWriterRuntimeDataTypeIndex values 1-5, the shapes the
 * microsoft-ui-xaml reader source publishes: VisualStateGroupCollection_v2..v5, and 420 for v1). The collections the
 * engine does not model — the visual states of a template — are consumed to their end so the node stream continues;
 * the deferred storyboards they name load through their own nodes. The field ladder follows the reader's version
 * checks: the setter and trigger token vectors arrive from v2, the extendable and collection token vectors from v3,
 * the static-resource trigger tokens only in v5, and the seen-name directives in v4 and v5. */
static int skip_visual_state_group_collection(struct reader *r, const struct metadata *m, uint32_t type)
{
	uint32_t count, inner, i;
	(void)m;
	/* the state-to-group map: a vector of unsigned ints */
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) next_vint(r);
	/* the visual states: a name string, a storyboard token, a bool, and the token vectors the version ladder adds */
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) {
		struct value ignored = {value_none, NULL, 0, 0, 0};
		next_u16(r); /* the state's name, a shared string reference */
		next_vint(r); /* the deferred storyboard token */
		if (FAILED(read_constant(r, m, &ignored))) { /* hasStoryboard, a CValue */
			char note[128];
			wsprintfA(note, "raven-xaml: visual state constant invalid state=%u at=%u type=%u\n",
				i, (unsigned)r->at, type);
			raven_trace_note(note);
			return 0;
		}
		if (type != 420) {
			uint32_t tokens = (uint32_t)next_vint(r);
			for (inner = 0; inner < tokens; ++inner) next_vint(r);
			tokens = (uint32_t)next_vint(r); /* the state trigger values: a vector of vectors of ints */
			for (inner = 0; inner < tokens; ++inner) {
				uint32_t values = (uint32_t)next_vint(r);
				uint32_t v;
				for (v = 0; v < values; ++v) next_vint(r);
			}
			if (type != 1) {
				tokens = (uint32_t)next_vint(r);
				for (inner = 0; inner < tokens; ++inner) next_vint(r);
				tokens = (uint32_t)next_vint(r);
				for (inner = 0; inner < tokens; ++inner) next_vint(r);
				if (type == 5) {
					tokens = (uint32_t)next_vint(r);
					for (inner = 0; inner < tokens; ++inner) next_vint(r);
				}
			}
		}
		if (r->invalid) {
			char note[128];
			wsprintfA(note, "raven-xaml: visual state runtime data invalid state=%u at=%u type=%u\n",
				i, (unsigned)r->at, type);
			raven_trace_note(note);
			return 0;
		}
	}
	/* the groups: a name, a bool, a token */
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) {
		struct value ignored = {value_none, NULL, 0, 0, 0};
		next_u16(r);
		if (FAILED(read_constant(r, m, &ignored)))
			return 0;
		next_vint(r);
	}
	/* the transitions: two name strings and a token */
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) {
		next_u16(r);
		next_u16(r);
		next_vint(r);
	}
	/* unexpectedTokensDetected: a bool */
	{
		struct value ignored = {value_none, NULL, 0, 0, 0};
		if (FAILED(read_constant(r, m, &ignored)))
			return 0;
	}
	/* the transition lookup: a vector of (from, to, token) triples and a vector of ints */
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) {
		next_vint(r);
		next_vint(r);
		next_vint(r);
	}
	count = (uint32_t)next_vint(r);
	for (i = 0; i < count; ++i) next_vint(r);
	/* the entire-collection token */
	next_vint(r);
	/* the seen-name directives of v4 and v5: a vector of name strings */
	if (type == 4 || type == 5) {
		count = (uint32_t)next_vint(r);
		for (i = 0; i < count; ++i) next_u16(r);
	}
	return !r->invalid;
}

/* The DeferredElement custom runtime data (CustomWriterRuntimeDataTypeIndex 6 and 9, and 745 for v1, per the
 * microsoft-ui-xaml reader source): the element's name, the properties it carries as literal values, and — from v3 —
 * a realize flag. A deferred element's real content is the substream the node names; the engine consumes this payload
 * so the node stream continues. */
static int skip_deferred_element(struct reader *r, const struct metadata *m, uint32_t type)
{
	uint32_t count, i;
	next_u16(r); /* the element's name, a shared string reference */
	if (type != 745) {
		count = (uint32_t)next_vint(r);
		for (i = 0; i < count; ++i) {
			struct value ignored = {value_none, NULL, 0, 0, 0};
			next_u16(r); /* the property */
			if (FAILED(read_constant(r, m, &ignored))) /* the literal value, a CValue */
				return 0;
		}
		if (type != 6) {
			struct value realize = {value_none, NULL, 0, 0, 0};
			if (FAILED(read_constant(r, m, &realize))) /* the realize flag, a CValue */
				return 0;
		}
	}
	return !r->invalid;
}

/* The runtime-data payload of a SetCustomRuntimeData node, by the type index Microsoft's XBF reader dispatches on. The
 * ResourceDictionary versions and the Style_v2 setter table are decoded to their end so the node stream can continue; a
 * deferred element's payload is not decoded here, and the node refuses rather than guess its length. */
static HRESULT read_custom_runtime_data(struct reader *r, const struct metadata *m, uint32_t *type_index)
{
	const size_t payload_start = r->at;
	const uint32_t type = (uint32_t)next_vint(r);
	int complete = 0;
	switch (type) {
	case 371: /* ResourceDictionary_v1 */
		complete = skip_resource_map(r) && skip_string_vector(r) && skip_resource_map(r) &&
			skip_string_vector(r) && skip_string_vector(r);
		break;
	case 7: /* ResourceDictionary_v2 */
		complete = skip_resource_map(r) && skip_string_vector(r) && skip_resource_map(r) && skip_string_vector(r);
		break;
	case 10: /* ResourceDictionary_v3 */
		complete = skip_resource_map(r) && skip_string_vector(r) && skip_resource_map(r) &&
			skip_conditional_map(r) && skip_conditional_map(r);
		break;
	case 12: /* ResourceDictionary_v4 */
		complete = skip_key_map(r) && skip_string_vector(r) && skip_conditional_key_map(r);
		break;
	case 8: /* Style_v2 */
		complete = skip_style_v2_setters(r, m);
		break;
	case 9: /* ElementContent: the DeferredElement payload the traced Shapr3D pages carry — the four vints observed
			 * beside the substream index (token, two zeros, a flag) carry no field the engine reads; the content
			 * is the substream the SetCustomRuntimeData node itself named. */
		next_vint(r);
		next_vint(r);
		next_vint(r);
		next_vint(r);
		complete = !r->invalid;
		break;
	case 1: case 2: case 3: case 4: case 5: case 420:
		/* VisualStateGroupCollection custom runtime data is consumed for templates the renderer does not model. */
		complete = skip_visual_state_group_collection(r, m, type);
		break;
	default:
		{
			char note[128];
			wsprintfA(note, "raven-xaml: unsupported custom runtime data type=%u offset=%u\n", type, (unsigned)r->at);
			raven_trace_note(note);
			raven_trace_not_implemented(__func__);
			return E_NOTIMPL;
		}
	}
	if (complete && (type == 10 || type == 12))
		complete = skip_predicates(r);
	if (!complete || r->invalid) {
		char note[160];
		wsprintfA(note, "raven-xaml: custom runtime data incomplete type=%u start=%u at=%u end=%u invalid=%u\n",
			type, (unsigned)payload_start, (unsigned)r->at, (unsigned)r->end, (unsigned)r->invalid);
		raven_trace_note(note);
		RAVEN_XAML_INVALIDARG();
		return E_INVALIDARG;
	}
	*type_index = type;
	return S_OK;
}

/* The substream a SetCustomRuntimeData node names, as a node range. Only substream 0 of a document is a page stream; the
 * rest carry deferred objects. */
static int substream_range(const struct load_context *context, uint32_t index, size_t *begin, size_t *end)
{
	const uint8_t *data;
	if (!context || !context->m || index >= context->count)
		return 0;
	data = context->m->data;
	*begin = context->nodes + read_u32(data + context->table + 4 + (size_t)index * 8);
	*end = context->nodes + read_u32(data + context->table + 8 + (size_t)index * 8);
	return *begin <= *end;
}

/* The last node a load refused: the offset is relative to the document start (the absolute position within the bytes
 * the caller passed), the status the HRESULT the load answered. Both zero-meaning: no failure recorded yet. */
static UINT32 last_failure_offset;
static HRESULT last_failure_status;

struct resource_map_entry { uint32_t token; uint32_t key; BOOL seen; BOOL applied; BOOL implicit; BOOL loading; size_t end; };
struct resource_map { struct resource_map_entry *entries; uint32_t capacity; uint32_t remaining; };

/* Active deferred dictionaries stay on the calling thread while a lookup realizes a later entry. */
struct deferred_frame {
	struct resource_map *map;
	const struct metadata *m;
	const struct load_context *context;
	const struct scope *stack;
	size_t *depth;
	size_t begin, end;
	int deferral_depth;
	const WCHAR *theme;
	UINT32 theme_length;
	IInspectable *dictionary;
	unsigned resource_depth;
	struct deferred_frame *previous;
};

static HRESULT load_nodes(const struct metadata *m, size_t begin, size_t end, IInspectable **root,
	IInspectable *target, BOOL *target_used, const struct load_context *context, int deferral_depth,
	const WCHAR *effective_theme, UINT32 effective_theme_length, size_t map_start, size_t map_limit,
	struct deferred_frame *entry_frame);

/* A Style_v2 runtime table is the compact setter list for a compiled Style. Its offset values point into the
 * companion substream named by the SetCustomRuntimeData node. Materialize those values into the engine Style before
 * the dictionary publishes it, so implicit control styles retain their template and resource setters. */
static HRESULT materialize_style_v2(const struct metadata *m, size_t runtime_data, size_t runtime_limit,
	uint32_t stream_index, IInspectable *style, const struct scope *stack, size_t depth,
	const struct load_context *context, int deferral_depth, const WCHAR *theme, UINT32 theme_length)
{
	struct style_v2_entry { uint16_t property; uint32_t flags, offset; struct value constant; };
	struct reader r = {m->data, runtime_data, runtime_limit, 0};
	const uint32_t type = (uint32_t)next_vint(&r);
	const uint32_t count = (uint32_t)next_vint(&r);
	struct style_v2_entry *entries = NULL;
	size_t stream_begin = 0, stream_end = 0;
	HRESULT result = S_OK;
	if (r.invalid || type != 8 || count > 0x10000)
		return E_INVALIDARG;
	if (count) {
		entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)count * sizeof *entries);
		if (!entries)
			return E_OUTOFMEMORY;
	}
	for (uint32_t i = 0; i < count; ++i) {
		struct style_v2_entry *entry = &entries[i];
		uint32_t value_flags;
		entry->flags = (uint32_t)next_vint(&r);
		entry->property = next_u16(&r);
		if (!(entry->flags & 0x10))
			next_u16(&r); /* the property's declaring type */
		value_flags = entry->flags & 0x6f;
		if (value_flags == 0x20) {
			result = read_constant(&r, m, &entry->constant);
		} else if (value_flags == 0x04) {
			const uint16_t string_reference = next_u16(&r);
			if (string_reference & 0x8000)
				result = E_NOTIMPL;
			else {
				entry->constant.kind = value_string;
				result = metadata_string(m, string_reference, &entry->constant.text, &entry->constant.length);
			}
		} else if (value_flags) {
			entry->offset = (uint32_t)next_vint(&r);
		}
		if (FAILED(result) || r.invalid) {
			result = FAILED(result) ? result : E_INVALIDARG;
			goto done;
		}
	}
	if (!substream_range(context, stream_index, &stream_begin, &stream_end) || stream_begin >= stream_end) {
		result = E_INVALIDARG;
		goto done;
	}
	for (uint32_t i = 0; i < count; ++i) {
		struct style_v2_entry *entry = &entries[i];
		const uint32_t value_flags = entry->flags & 0x6f;
		const WCHAR *property = NULL;
		UINT32 property_length = 0;
		IInspectable *value = NULL;
		if (FAILED(property_reference(m, entry->property, &property, &property_length)))
			continue;
		if (value_flags == 0x20) {
			switch (entry->constant.kind) {
			case value_bool:
				/* Boolean constants are uncommon in the framework's default styles; leave them to the normal
				 * node path until the engine exposes a boxed Boolean helper. */
				break;
			case value_float:
				result = raven_double_value_create(entry->constant.real, &value);
				break;
			case value_integer:
				result = raven_double_value_create((double)entry->constant.integer, &value);
				break;
			case value_string:
				value = raven_xaml_boxed_string(entry->constant.text, entry->constant.length);
				result = value ? S_OK : E_OUTOFMEMORY;
				break;
			case value_color: {
				__x_ABI_CWindows_CUI_CColor color;
				color.A = (BYTE)((entry->constant.integer >> 24) & 0xff);
				color.R = (BYTE)((entry->constant.integer >> 16) & 0xff);
				color.G = (BYTE)((entry->constant.integer >> 8) & 0xff);
				color.B = (BYTE)(entry->constant.integer & 0xff);
				result = raven_color_value_create(&color, &value);
				break;
			}
			case value_enum: {
				const WCHAR *enum_name = raven_xaml_class_by_stable(entry->constant.enum_type);
				result = enum_name ? raven_enum_value_create(enum_name, (UINT32)lstrlenW(enum_name),
					(INT32)entry->constant.integer, &value) : CLASS_E_CLASSNOTAVAILABLE;
				break;
			}
			default:
				break;
			}
		} else if (value_flags == 0x04) {
			value = raven_xaml_boxed_string(entry->constant.text, entry->constant.length);
			result = value ? S_OK : E_OUTOFMEMORY;
		} else if (entry->offset) {
			const size_t value_begin = stream_begin + entry->offset;
			size_t value_end = stream_end;
			if (value_begin >= stream_end) {
				result = E_INVALIDARG;
				goto done;
			}
			for (uint32_t next = i + 1; next < count; ++next) {
				if (entries[next].offset > entry->offset) {
					value_end = stream_begin + entries[next].offset;
					break;
				}
			}
			struct reader item = {m->data, value_begin, value_end, 0};
			const uint8_t node = next_byte(&item);
			if (node == 30 || node == 36) {
				const uint16_t ignored_property = next_u16(&item);
				struct value key = {value_none, NULL, 0, 0, 0};
				(void)ignored_property;
				result = read_constant(&item, m, &key);
				if (SUCCEEDED(result) && key.kind == value_string && key.text)
					result = resolve_resource(stack, depth, node == 36, key.text, key.length, &value, 0, theme, theme_length);
				else if (SUCCEEDED(result))
					result = E_INVALIDARG;
			} else {
				BOOL used = FALSE;
				result = load_nodes(m, value_begin, value_end, &value, NULL, &used, context,
					deferral_depth + 1, theme, theme_length, 0, 0, NULL);
			}
		}
		if (SUCCEEDED(result) && value)
			result = raven_style_add_setter(style, property, property_length, value);
		if (value)
			IInspectable_Release(value);
		/* A missing theme resource does not invalidate its Style. The element will retain its built-in default for
		 * that setter while the template and all other available resources still apply. */
		if (result == E_BOUNDS || result == S_FALSE)
			result = S_OK;
		if (FAILED(result)) {
			if (GetEnvironmentVariableA("RAVEN_TRACE_NAVIGATION_VIEW_STYLE", NULL, 0)) {
				char note[192];
				wsprintfA(note, "raven-xaml: Style_v2 setter skipped property=<%.*S> hr=0x%08lx\n",
					property_length < 80 ? (int)property_length : 80, property, (unsigned long)result);
				raven_trace_note(note);
			}
			result = S_OK;
		}
	}
done:
	if (entries)
		HeapFree(GetProcessHeap(), 0, entries);
	return result;
}

static BOOL trace_dashboard_resource(const WCHAR *text)
{
	static const WCHAR *prefixes[] = {L"Dashboard", L"ProjectsGridView", L"ContentSection", L"WrapGrid"};
	if (!text) return FALSE;
	for (UINT32 i = 0; i < ARRAYSIZE(prefixes); ++i) {
		const WCHAR *left = text, *right = prefixes[i];
		while (*right && *left == *right) { ++left; ++right; }
		if (!*right) return TRUE;
	}
	return FALSE;
}

/* ResourceDictionary's map and resource faces may be different interface pointers for one COM object. */
static BOOL same_inspectable_identity(IInspectable *left, IInspectable *right)
{
	IUnknown *left_identity = NULL, *right_identity = NULL;
	BOOL same = FALSE;
	if (left == right) return TRUE;
	if (!left || !right) return FALSE;
	if (SUCCEEDED(IInspectable_QueryInterface(left, &IID_IUnknown, (void **)&left_identity)) && left_identity &&
		SUCCEEDED(IInspectable_QueryInterface(right, &IID_IUnknown, (void **)&right_identity)) && right_identity)
		same = left_identity == right_identity;
	if (left_identity) IUnknown_Release(left_identity);
	if (right_identity) IUnknown_Release(right_identity);
	return same;
}

static HRESULT materialize_resource(IInspectable *dictionary, const WCHAR *key, UINT32 length)
{
	for (struct deferred_frame *frame = TlsGetValue(deferred_tls); frame; frame = frame->previous) {
		IInspectable *owner = frame->dictionary;
		for (size_t i = 0; !owner && i < *frame->depth; ++i)
			if (frame->stack[i].object && is_map_object(frame->stack[i].object)) owner = frame->stack[i].object;
		if (!same_inspectable_identity(owner, dictionary)) continue;
		for (uint32_t i = 0; i < frame->map->capacity; ++i) {
			struct resource_map_entry *entry = &frame->map->entries[i];
			const WCHAR *text;
			UINT32 text_length;
			IInspectable *root = NULL;
			HRESULT result;
			if (!entry->token || entry->applied) continue;
			result = metadata_string(frame->m, entry->key, &text, &text_length);
			if (FAILED(result)) return result;
			if (entry->implicit) {
				const WCHAR *short_name = text;
				for (UINT32 j = 0; j < text_length; ++j) if (text[j] == L'.') short_name = text + j + 1;
				text_length -= (UINT32)(short_name - text);
				text = short_name;
			}
			if (length != text_length || memcmp(key, text, length * sizeof(WCHAR))) continue;
			/* A deferred entry can request its own key while its value is being built (common in default style
			 * templates). Treat that lookup as not materialized yet; the ordinary dictionary lookup can still find an
			 * already-installed value or continue through merged dictionaries. */
			if (entry->loading || frame->resource_depth >= RESOURCE_HOPS)
				return E_BOUNDS;
			for (uint32_t j = 0; j < frame->map->capacity; ++j)
				if (frame->map->entries[j].token == entry->token) frame->map->entries[j].loading = TRUE;
			struct deferred_frame request = *frame;
			request.dictionary = dictionary;
			BOOL used = TRUE;
			result = load_nodes(frame->m, frame->begin + entry->token - 1, frame->end, &root, dictionary, &used,
				frame->context, frame->deferral_depth, frame->theme, frame->theme_length, 0, 0, &request);
			if (root) IInspectable_Release(root);
			for (uint32_t j = 0; j < frame->map->capacity; ++j)
				if (frame->map->entries[j].token == entry->token) frame->map->entries[j].loading = FALSE;
			if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) && trace_dashboard_resource(text)) {
				char note[384];
				wsprintfA(note, "materialize dictionary=%08lx%08lx frame=%08lx%08lx result=0x%08lx applied=%u key=<%.*S>\r\n",
					(unsigned long)((uintptr_t)dictionary >> 32), (unsigned long)(uintptr_t)dictionary,
					(unsigned long)((uintptr_t)frame->dictionary >> 32), (unsigned long)(uintptr_t)frame->dictionary,
					(unsigned long)result, entry->applied,
					text_length < 100 ? (int)text_length : 100, text);
				raven_trace_resource_note(note);
			}
			return FAILED(result) ? result : entry->applied ? S_OK : E_BOUNDS;
		}
	}
	return E_BOUNDS;
}

/* ResourceDictionary_v3 maps keys to offsets of value-creation nodes within its deferred stream. */
static HRESULT resource_map_init(struct resource_map *map, const struct metadata *m, size_t start, size_t limit,
	size_t stream_size)
{
	struct reader r = {m->data, start, limit, 0}, implicit;
	uint32_t count, explicit_count, implicit_count, capacity = 1;
	map->entries = NULL;
	map->capacity = 0;
	map->remaining = 0;
	if (!start) return S_OK;
	if (next_vint(&r) != 10) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	implicit = r;
	if (!skip_resource_map(&implicit) || !skip_string_vector(&implicit)) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	implicit_count = (uint32_t)next_vint(&implicit);
	explicit_count = (uint32_t)next_vint(&r);
	if (r.invalid || implicit.invalid || implicit_count > 0x10000 || explicit_count > 0x10000) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	count = explicit_count + implicit_count;
	if (!count) return S_OK;
	while (capacity < count * 2) capacity <<= 1;
	map->entries = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)capacity * sizeof *map->entries);
	if (!map->entries) return E_OUTOFMEMORY;
	map->capacity = capacity;
	map->remaining = count;
	for (uint32_t i = 0; i < count; ++i) {
		if (i == explicit_count) r = implicit;
		const uint16_t key = next_u16(&r);
		const uint32_t offset = (uint32_t)next_vint(&r);
		const WCHAR *text;
		UINT32 length, slot;
		if (r.invalid || offset >= stream_size || FAILED(metadata_string(m, key, &text, &length))) {
			HeapFree(GetProcessHeap(), 0, map->entries);
			map->entries = NULL;
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:1352\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		}
		slot = ((offset + 1) * 2654435761u) & (capacity - 1);
		while (map->entries[slot].token) slot = (slot + 1) & (capacity - 1);
		map->entries[slot].token = offset + 1;
		map->entries[slot].key = key;
		map->entries[slot].implicit = i >= explicit_count;
	}
	return S_OK;
}

struct deferred_stream {
	LONG refs;
	struct metadata metadata;
	struct load_context context;
	struct resource_map map;
	size_t begin, end;
	int deferral_depth;
	HSTRING theme;
};

static void deferred_stream_release(void *context)
{
	struct deferred_stream *stream = context;
	if (InterlockedDecrement(&stream->refs)) return;
	HeapFree(GetProcessHeap(), 0, stream->map.entries);
	HeapFree(GetProcessHeap(), 0, (void *)stream->metadata.data);
	WindowsDeleteString(stream->theme);
	HeapFree(GetProcessHeap(), 0, stream);
}

static HRESULT deferred_stream_realize(void *context, IInspectable *dictionary, UINT32 token)
{
	struct deferred_stream *stream = context;
	struct deferred_frame *previous = TlsGetValue(deferred_tls);
	struct deferred_frame request = {0};
	IInspectable *root = NULL;
	BOOL used = TRUE;
	UINT32 theme_length = 0;
	HRESULT result;
	const size_t at = stream->begin + token - 1;
	uint32_t slot = (token * 2654435761u) & (stream->map.capacity - 1);
	if (at >= stream->end || (previous && previous->resource_depth >= RESOURCE_HOPS)) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	while (stream->map.entries[slot].token && stream->map.entries[slot].token != token)
		slot = (slot + 1) & (stream->map.capacity - 1);
	if (!stream->map.entries[slot].token) { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; }
	/* A reentrant resource reference can reach the same deferred stream before its first realization has finished.
	 * Report it as unresolved so dictionary lookup can continue, rather than aborting the entire XBF load. */
	if (stream->map.entries[slot].loading)
		return E_BOUNDS;
	const BYTE kind = stream->metadata.data[at];
	if (kind != 1 && kind != 4 && kind != 20 && kind != 21 && kind != 22 && kind != 34 && kind != 35)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:1400\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	InterlockedIncrement(&stream->refs);
	for (uint32_t i = 0; i < stream->map.capacity; ++i)
		if (stream->map.entries[i].token == token) stream->map.entries[i].loading = TRUE;
	request.map = &stream->map;
	request.m = &stream->metadata; request.context = &stream->context;
	request.begin = stream->begin; request.end = stream->end;
	request.deferral_depth = stream->deferral_depth;
	request.dictionary = dictionary;
	request.resource_depth = previous ? previous->resource_depth : 0;
	const WCHAR *theme = stream->theme ? WindowsGetStringRawBuffer(stream->theme, &theme_length) : NULL;
	result = load_nodes(&stream->metadata, at, stream->end, &root, dictionary, &used, &stream->context,
		stream->deferral_depth, theme, theme_length, 0, 0, &request);
	if (root) IInspectable_Release(root);
	for (uint32_t i = 0; i < stream->map.capacity; ++i)
		if (stream->map.entries[i].token == token) stream->map.entries[i].loading = FALSE;
	if (SUCCEEDED(result) && !stream->map.entries[slot].applied) result = E_BOUNDS;
	deferred_stream_release(stream);
	return result;
}

/* Register compiled entries without constructing their values. Each entry owns a reference to the shared document. */
static HRESULT load_dictionary_content(const struct metadata *m, size_t begin, size_t end, IInspectable **root,
	IInspectable *target, BOOL *target_used, const struct load_context *context, int deferral_depth,
	const WCHAR *theme, UINT32 theme_length, size_t map_start, size_t map_limit)
{
	struct deferred_stream *stream;
	HRESULT result;
	size_t first = end;
	if (!map_start || !target)
		return load_nodes(m, begin, end, root, target, target_used, context, deferral_depth,
			theme, theme_length, map_start, map_limit, NULL);
	stream = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *stream);
	if (!stream) return E_OUTOFMEMORY;
	stream->refs = 1;
	stream->metadata = *m;
	stream->metadata.data = HeapAlloc(GetProcessHeap(), 0, context->size);
	if (!stream->metadata.data) { deferred_stream_release(stream); return E_OUTOFMEMORY; }
	memcpy((void *)stream->metadata.data, m->data, context->size);
	stream->context = *context; stream->context.m = &stream->metadata;
	stream->begin = begin; stream->end = end; stream->deferral_depth = deferral_depth;
	result = theme ? WindowsCreateString(theme, theme_length, &stream->theme) : S_OK;
	if (SUCCEEDED(result)) result = resource_map_init(&stream->map, &stream->metadata, map_start, map_limit, end - begin);
	if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0) &&
		stream->map.capacity == 32 && stream->map.remaining == 15) {
		char note[192];
		wsprintfA(note, "content map start=%u capacity=%u remaining=%u hr=0x%08lx target=%08lx%08lx\r\n",
			(unsigned)map_start, stream->map.capacity, stream->map.remaining, (unsigned long)result,
			(unsigned long)((uintptr_t)target >> 32), (unsigned long)(uintptr_t)target);
		raven_trace_resource_note(note);
	}
	if (FAILED(result)) { deferred_stream_release(stream); return result; }
	if (!stream->map.capacity) {
		deferred_stream_release(stream);
		return load_nodes(m, begin, end, root, target, target_used, context, deferral_depth,
			theme, theme_length, map_start, map_limit, NULL);
	}
	for (uint32_t i = 0; i < stream->map.capacity; ++i)
		if (stream->map.entries[i].token && begin + stream->map.entries[i].token - 1 < first)
			first = begin + stream->map.entries[i].token - 1;
	/* The prefix declares namespaces and the dictionary itself, before any deferred value starts. */
	result = load_nodes(&stream->metadata, begin, first, root, target, target_used, &stream->context,
		deferral_depth, theme, theme_length, 0, 0, NULL);
	for (uint32_t i = 0; SUCCEEDED(result) && i < stream->map.capacity; ++i) {
		struct resource_map_entry *entry = &stream->map.entries[i];
		const WCHAR *key;
		UINT32 length;
		if (!entry->token) continue;
		result = metadata_string(&stream->metadata, entry->key, &key, &length);
		if (FAILED(result)) break;
		if (entry->implicit) {
			const WCHAR *short_name = key;
			for (UINT32 j = 0; j < length; ++j) if (key[j] == L'.') short_name = key + j + 1;
			length -= (UINT32)(short_name - key); key = short_name;
		}
		InterlockedIncrement(&stream->refs);
		result = raven_xaml_dictionary_defer(target, key, length, stream, entry->token,
			deferred_stream_realize, deferred_stream_release);
		if (FAILED(result)) deferred_stream_release(stream);
	}
	/* Named objects marked by the compiler must be created even if nobody requests their resource key. */
	if (SUCCEEDED(result)) {
		struct reader auto_entries = {stream->metadata.data, map_start, map_limit, 0};
		next_vint(&auto_entries);
		if (!skip_resource_map(&auto_entries)) result = E_INVALIDARG;
		const uint32_t count = (uint32_t)next_vint(&auto_entries);
		for (uint32_t i = 0; SUCCEEDED(result) && i < count; ++i) {
			const uint16_t key_index = next_u16(&auto_entries);
			const WCHAR *key;
			UINT32 length;
			IInspectable *value = NULL;
			result = metadata_string(&stream->metadata, key_index, &key, &length);
			if (SUCCEEDED(result)) result = raven_xaml_dictionary_lookup(target, key, length, &value);
			if (value) IInspectable_Release(value);
		}
	}
	deferred_stream_release(stream);
	return result;
}

/* The diagnostic a probe or a test reads after a failed RavenXamlLoad: which node and why. Engine-internal, __cdecl. */
__declspec(dllexport) void __cdecl RavenXamlLastFailure(UINT32 *offset, HRESULT *status)
{
	if (offset) *offset = last_failure_offset;
	if (status) *status = last_failure_status;
}

static HRESULT load_nodes(const struct metadata *m, size_t begin, size_t end, IInspectable **root,
	IInspectable *target, BOOL *target_used, const struct load_context *context, int deferral_depth,
	const WCHAR *effective_theme, UINT32 effective_theme_length, size_t map_start, size_t map_limit,
	struct deferred_frame *entry_frame)
{
	raven_render_defer_begin();
	struct reader r = {m->data, begin, end, 0};
	struct scope stack[LOADER_DEPTH];
	uint32_t scope_tokens[LOADER_DEPTH] = {0};
	uint16_t scope_type_references[LOADER_DEPTH] = {0};
	struct resource_map local_map;
	struct resource_map *resource_map = entry_frame ? entry_frame->map : &local_map;
	struct deferred_frame frame;
	const size_t stream_begin = entry_frame ? entry_frame->begin : begin;
	size_t depth = 0;
	const WCHAR *pending_name = NULL;
	IInspectable *last_object = NULL;
	BOOL nested_failed = FALSE;
	IInspectable *completed_value = NULL;
	IInspectable *pending_resource_property_value = NULL;

	IInspectable *pending_object = NULL;
	uint32_t pending_token = 0;
	IInspectable *pending_theme_dictionary = NULL;
	size_t pending_theme_begin = 0, pending_theme_end = 0;
	size_t pending_map_start = 0, pending_map_limit = 0;
	struct value pending_value = {value_none, NULL, 0, 0, 0};
	BOOL pending_value_valid = FALSE;
	UINT32 pending_length = 0;
	HRESULT status = S_OK;
	const WCHAR *previous_theme = g_current_effective_theme;
	const UINT32 previous_theme_length = g_current_effective_theme_length;
	/* The byte offset of the node being decoded: the last failure records it so a probe can name the form that refused
	 * (RavenXamlLastFailure below); a nested Source load overwrites the outer document's record, which is the evidence
	 * the caller wants — the deepest failure is the one that propagates. */
	size_t node_at = begin;
	uint8_t failed_kind = 0;
	uint16_t failed_type_reference = 0xffff;
	if (!entry_frame) {
		status = resource_map_init(resource_map, m, map_start, map_limit, end - begin);
		if (FAILED(status)) { if (status == E_INVALIDARG) RAVEN_XAML_INVALIDARG(); raven_render_defer_end(); return status; }
	} else {
		stack[0] = (struct scope){entry_frame->dictionary, 0, NULL, NULL, 0};
		IInspectable_AddRef(stack[0].object);
		depth = 1;
	}
	frame = (struct deferred_frame){resource_map, m, context, stack, &depth, stream_begin, end, deferral_depth,
		effective_theme, effective_theme_length, entry_frame ? entry_frame->dictionary : NULL, entry_frame ? entry_frame->resource_depth + 1 : 0,
		TlsGetValue(deferred_tls)};
	if (!TlsSetValue(deferred_tls, &frame)) {
		if (entry_frame) IInspectable_Release(stack[0].object);
		else HeapFree(GetProcessHeap(), 0, resource_map->entries);
		raven_render_defer_end();
		return E_OUTOFMEMORY;
	}
	g_current_effective_theme = effective_theme;
	g_current_effective_theme_length = effective_theme_length;
	while (r.at < r.end) {
		const uint8_t kind = next_byte(&r);
		failed_kind = kind;
		node_at = r.at - 1;
		if (resource_map->capacity) {
			uint32_t token = (uint32_t)(node_at - stream_begin) + 1;
			uint32_t slot = (token * 2654435761u) & (resource_map->capacity - 1);
			while (resource_map->entries[slot].token) {
				if (resource_map->entries[slot].token == token) {
					/* A forward lookup already built this entry; keep its object identity. */
					if (resource_map->entries[slot].end) {
						r.at = resource_map->entries[slot].end;
						break;
					}
					resource_map->entries[slot].seen = TRUE;
				}
				slot = (slot + 1) & (resource_map->capacity - 1);
			}
		}
		if (r.at != node_at + 1) continue;
		if (depth < LOADER_DEPTH && (kind == 1 || kind == 18 || kind == 19 ||
			(kind >= 20 && kind <= 22) || (!depth && kind >= 23 && kind <= 25))) {
			scope_tokens[depth] = kind >= 20 && kind <= 22 ? (uint32_t)(node_at - stream_begin) + 1 : 0;
			scope_type_references[depth] = 0;
		}
		/* A pushed constant is the value of the dictionary entry the next keyed insertion consumes; any other node in
		 * between leaves it unused, the way an ignored PushConstant always behaved. A provided resource reference is
		 * consumed the same way. */
		if (kind != 4 && kind != 8 && kind != 10)
			pending_value_valid = FALSE;
		if (kind != 4 && kind != 10 && kind != 34 && kind != 35) pending_token = 0;
		/* Page.Resources follows the ResourceDictionary's close and precedes the page's main Grid. */
		if (pending_resource_property_value && kind != 7 && kind != 32) {
			IInspectable_Release(pending_resource_property_value);
			pending_resource_property_value = NULL;
		}
		if (kind != 10 && kind != 34 && kind != 35 && pending_object) {
			IInspectable_Release(pending_object);
			pending_object = NULL;
		}
		switch (kind) {
		case 1:
			if (depth < LOADER_DEPTH) {
				stack[depth].object = NULL;
				stack[depth].kind = 0;
				stack[depth].deferred_target = NULL;
				stack[depth].deferred_name = NULL;
				stack[depth].deferred_length = 0;
				++depth;
			} else {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			break;
		case 2: case 33: case 39: case 40:
			if (!depth && target) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
			if (depth) {
				struct scope *scope = &stack[--depth];
				const uint32_t closed_token = scope_tokens[depth];
				/* A namespace scope carries no object: a value completed inside it rides over it to the collection or
				 * map scope beneath, the choreography the compiled App.xaml runs for every merged dictionary
				 * (GetValue MergedDictionaries, PushScopeAddNamespace, create, EndInitPopScope, AddToCollection). */
				if (depth >= 2 && stack[depth - 1].kind == 6 && !stack[depth - 1].object &&
					(stack[depth - 2].kind == 3 || stack[depth - 2].kind == 5))
					--depth;
				/* The deferred template application: the template scope closes with its root attached, so the control
				 * stores the finished tree. A failed application fails the document the way a failed scoped property
				 * does — the caller is not handed a tree that silently lost its template. */
				if (scope->kind && scope->deferred_target && scope->object) {
					const HRESULT applied = scope->kind == 4 ? set_application_resources(scope->deferred_target, scope->object) :
						raven_xaml_element_set_object(scope->deferred_target, scope->deferred_name, scope->deferred_length, scope->object);
					if (FAILED(applied)) {
						if (scope->object)
							IInspectable_Release(scope->object);
						status = applied;
						goto done;
					}
					/* The attached application dictionary is the value the following assignment node consumes: the
					 * compiled App.xaml names Application.Resources after the dictionary's scope closes. */
					if (scope->kind == 4) {
						if (completed_value) IInspectable_Release(completed_value);
						completed_value = scope->object;
						IInspectable_AddRef(completed_value);
					}
				}
				/* A pending property assignment that outlived the value's own scope (the compiled App.xaml ends
				 * SetValue Application.Resources, PopScope): the value is the one the previous scope completed, and the
				 * assignment lands on the scope the pop closes — the application dictionary through the application's
				 * own property when the pair is that shape. */
				if (pending_name && scope->object) {
					/* The value the assignment takes is the one the previous scope completed; an object the
					 * just-closed scope attached (last_object, the compiled page's SetContentProperty form) is
					 * the same choreography with the value built before the property node. */
					IInspectable *value = completed_value;
					if (!value && last_object)
						value = last_object;
					const HRESULT applied = !value ? S_FALSE :
						is_application_dictionary(scope->object, value) ?
						set_application_resources(scope->object, value) :
						raven_xaml_element_apply_value(scope->object, pending_name, pending_length, value);
					if (value && value == last_object && SUCCEEDED(applied)) {
						IInspectable_Release(last_object);
						last_object = NULL;
					}
					pending_name = NULL;
					/* S_FALSE skips the way set_object's contract defines it: a property the engine does not
					 * model (an application-defined member) takes no value here and the document stands. */
					if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) {
						if (scope->object)
							IInspectable_Release(scope->object);
						status = FAILED(applied) ? applied : E_NOTIMPL;
						goto done;
					}
				}
				/* Compiled Page XBF closes its ResourceDictionary, names FrameworkElement.Resources, then starts the page's
				 * content Grid. Preserve that closed dictionary so the following SetValue(Resources) does not take the Grid. */
				if (scope->object && r.at < r.end && (r.data[r.at] == 7 || r.data[r.at] == 32)) {
					__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *resource_dictionary = NULL;
					if (SUCCEEDED(IInspectable_QueryInterface(scope->object,
						&IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&resource_dictionary)) && resource_dictionary) {
						resource_dictionary->lpVtbl->Release(resource_dictionary);
						if (pending_resource_property_value)
							IInspectable_Release(pending_resource_property_value);
						pending_resource_property_value = scope->object;
						IInspectable_AddRef(pending_resource_property_value);
					}
				}
				if (scope->object && depth && (stack[depth - 1].kind == 3 ||
					(scope->kind == 6 && is_map_object(stack[depth - 1].object)) ||
					(scope->kind == 0 && is_map_object(stack[depth - 1].object)))) {
					/* A value a collection or map scope receives: the append or the keyed insertion takes it. */
					if (last_object) IInspectable_Release(last_object);
					last_object = scope->object;
					if (resource_map->capacity && closed_token) {
						uint32_t token = closed_token;
						uint32_t slot = (token * 2654435761u) & (resource_map->capacity - 1);
						BOOL inserted = FALSE;
						while (resource_map->entries[slot].token) {
							if (resource_map->entries[slot].token == token) {
								struct value key = {0};
								key.kind = value_string;
								status = metadata_string(m, resource_map->entries[slot].key, &key.text, &key.length);
								if (SUCCEEDED(status)) status = resource_map->entries[slot].implicit ?
									add_with_implicit_key(stack[depth - 1].object, last_object) :
									add_to_dictionary(stack[depth - 1].object, &key, last_object, NULL);
								if (FAILED(status)) goto done;
								if (!resource_map->entries[slot].applied) {
									resource_map->entries[slot].applied = TRUE;
									--resource_map->remaining;
								}
								inserted = TRUE;
							}
							slot = (slot + 1) & (resource_map->capacity - 1);
						}
						if (inserted && (r.at == r.end || (r.data[r.at] != 8 && r.data[r.at] != 9 && r.data[r.at] != 10))) {
							IInspectable_Release(last_object);
							last_object = NULL;
						}
					}
				} else if (scope->object) IInspectable_Release(scope->object);
			}
			break;
		case 8:
			/* TransitionCollection is represented by an empty placeholder; its animation entries are deliberately inert. */
			if (depth && stack[depth - 1].kind == 6) {
				if (last_object) {
					IInspectable_Release(last_object);
					last_object = NULL;
				}
				pending_value_valid = FALSE;
				break;
			}
			if (!last_object && depth && stack[depth - 1].kind == 3 && pending_value_valid &&
				pending_value.kind == value_string) {
				status = raven_xaml_elements_inline_append_string(stack[depth - 1].object,
					pending_value.text, pending_value.length);
				pending_value_valid = FALSE;
				if (status == S_OK)
					break;
				if (status != S_FALSE)
					goto done;
			}
			if (!depth || (stack[depth - 1].kind != 3 && stack[depth - 1].kind != 6) || !last_object) {
				/* With a target the document must hand the collection its value; without one the skip convention
				 * applies (an object whose creation was skipped leaves nothing to append, and a scope pushed
				 * object-less over an unmodeled or unbuilt collection has nothing to receive it). */
				if (target && !context->tolerant) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
				break;
			}
			if (!stack[depth - 1].object || stack[depth - 1].kind == 6) {
				IInspectable_Release(last_object); last_object = NULL;
				break;
			}
			status = append_dictionary(stack[depth - 1].object, last_object);
			IInspectable_Release(last_object); last_object = NULL;
			if (FAILED(status)) goto done;
			break;
		case 9: {
			/* AddToDictionary: the keyed insertion whose key the value carries itself — a Style enters the dictionary
			 * under its TargetType, the implicit key. The key is the type name the style stored, boxed like every
			 * other string key. */
			IInspectable *value_object = last_object;
			if (!depth || !value_object) {
				if (target) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
				break;
			}
			status = add_with_implicit_key(stack[depth - 1].object, value_object);
			IInspectable_Release(last_object); last_object = NULL;
			if (FAILED(status) && target) goto done;
			if (FAILED(status)) status = S_OK;
			break;
		}
		case 20: case 21: case 22: {
			const uint16_t reference = next_u16(&r);
			failed_type_reference = reference;
			if (depth < LOADER_DEPTH) scope_type_references[depth] = reference;
			IInspectable *object = NULL;
			struct value value = {value_none, NULL, 0, 0, 0};
			if (r.invalid || depth == LOADER_DEPTH) {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			if (kind == 20 && reference == (0x8000 | 412)) {
				/* TransitionCollection owns ITransition elements, not visual children. Keep an empty placeholder
				 * object for resource dictionaries; discard its animation entries in the renderer. */
				static const WCHAR placeholder_name[] = L"Windows.UI.Xaml.Controls.Grid";
				status = create_known(placeholder_name, ARRAYSIZE(placeholder_name) - 1, &object);
				if (FAILED(status)) goto done;
				memset(&stack[depth], 0, sizeof stack[depth]);
				stack[depth].object = object;
				stack[depth].kind = 6;
				++depth;
				pending_name = NULL;
				break;
			}
			if (reference == (0x8000 | 746) && kind == 20) {
				/* DeferredElement: the placeholder whose content the SetCustomRuntimeData node that follows names.
				 * The engine has no lazily-realized element, so the scope opens object-less under the target too,
				 * and the runtime-data handler fills it from the named substream. RAVEN_XAML_SKIP_DEFERRED_CONTENT
				 * (a temporary diagnostic) substitutes an empty engine Grid instead of realizing the substream —
				 * the deferred subtrees build through the WinUI dependency's own control composition, which has
				 * its own unimplemented surface; the diagnostic isolates the navigation path from it. */
				IInspectable *placeholder = NULL;
				static int skip_deferred = -1;
				if (skip_deferred < 0)
					skip_deferred = GetEnvironmentVariableA("RAVEN_XAML_SKIP_DEFERRED_CONTENT", NULL, 0) > 0 ? 1 : 0;
				if (skip_deferred) {
					static const WCHAR grid_name[] = L"Windows.UI.Xaml.Controls.Grid";
					HSTRING name_h = NULL;
					if (SUCCEEDED(WindowsCreateString(grid_name, (UINT32)lstrlenW(grid_name), &name_h))) {
						const HRESULT made = RoActivateInstance(name_h, &placeholder);
						WindowsDeleteString(name_h);
						if (FAILED(made))
							placeholder = NULL;
					}
					if (placeholder)
						raven_trace_note("raven-xaml: deferred element replaced with the skip placeholder\n");
				}
				if (depth < LOADER_DEPTH) {
					stack[depth].object = placeholder; /* the scope owns the placeholder reference */
					stack[depth].kind = 0;
					stack[depth].deferred_target = NULL;
					stack[depth].deferred_name = NULL;
					stack[depth].deferred_length = 0;
					++depth;
				}
				pending_name = NULL;
				break;
			}
			if (kind != 20) {
				status = read_constant(&r, m, &value);
				if (FAILED(status))
					goto done;
			}
			if (target && !*target_used) {
				status = use_target(m, reference, target, &object);
				if (FAILED(status)) goto done;
				*target_used = TRUE;
			} else {
				status = create_reference(m, reference, &object);
				if (FAILED(status)) {
					char note[128];
					wsprintfA(note, "raven-xaml: create type ref=0x%04x kind=%u hr=0x%08lx object=%p\n",
						reference, kind, (unsigned long)status, object);
					raven_trace_note(note);
				}
				/* A Windows.UI.Color struct (stable 42, the index the stable table names) is not activatable: the
				 * kind-8 constant beside the node is the colour, so it boxes into the engine's colour value — the
				 * same object the dictionary then keys it under. Any other failed create keeps the skip. */
				if (FAILED(status) && !object && reference == (0x8000 | 42) && value.kind == value_color) {
					__x_ABI_CWindows_CUI_CColor color;
					color.A = (BYTE)((value.integer >> 24) & 0xff);
					color.R = (BYTE)((value.integer >> 16) & 0xff);
					color.G = (BYTE)((value.integer >> 8) & 0xff);
					color.B = (BYTE)(value.integer & 0xff);
					status = raven_color_value_create(&color, &object);
					if (FAILED(status))
						object = NULL;
				}
				if (FAILED(status) && !object && reference == (0x8000 | 52) && value.kind == value_float)
					status = raven_double_value_create(value.real, &object);
				if (FAILED(status) && !object && reference == (0x8000 | 124) && value.kind == value_thickness)
					status = raven_xaml_thickness_value_create(value.thickness[0], value.thickness[1],
						value.thickness[2], value.thickness[3], &object);
				if (FAILED(status) && !object && reference == (0x8000 | 601) && value.kind == value_enum) {
					const WCHAR *enum_name = raven_xaml_class_by_stable(601);
					if (value.enum_type != 601) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
					status = raven_enum_value_create(enum_name, (UINT32)lstrlenW(enum_name), (INT32)value.integer, &object);
				}
			}
			if (target && (FAILED(status) || !object) && !context->tolerant) { if (SUCCEEDED(status)) status = E_UNEXPECTED; goto done; }
			/* The skip convention: a type the runtime cannot build is an unapplied value when no target demands it, and
			 * a failed create must not poison the rest of the load. A malformed reference (E_INVALIDARG: the metadata
			 * does not name a type at all) is not a skip — it refuses the document. */
			if (FAILED(status) && status != E_INVALIDARG) status = S_OK;
			if (object) {
				if (raven_xaml_object_is_control_template(object)) {
					/* The template scope opens; the pending property name rides the scope as the deferred
					 * application. A template is never the visual root of the scope above, so no property applies
					 * it now. */
					if (depth < LOADER_DEPTH) {
						stack[depth].object = object;
						stack[depth].kind = 1;
						stack[depth].deferred_target = (pending_name && depth) ? stack[depth - 1].object : NULL;
						stack[depth].deferred_name = pending_name;
						stack[depth].deferred_length = pending_length;
						++depth;
					} else {
						IInspectable_Release(object);
					}
					pending_name = NULL;
					if (!*root) {
						*root = object;
						IInspectable_AddRef(object);
					}
				} else if (depth && stack[depth - 1].kind == 1) {
					/* The template scope above is waiting for its root: this object is it, whatever property name
					 * the node stream carried — the engine-internal attach owns the tree from here. */
					status = raven_xaml_control_template_put_root(stack[depth - 1].object, object);
					if (FAILED(status)) {
						IInspectable_Release(object);
						goto done;
					}
					stack[depth - 1].kind = 2;
					pending_name = NULL;
					if (!*root) {
						*root = object;
						IInspectable_AddRef(object);
					}
					if (depth < LOADER_DEPTH) {
						stack[depth].object = object;
						stack[depth].kind = 0;
						stack[depth].deferred_target = NULL;
						stack[depth].deferred_name = NULL;
						stack[depth].deferred_length = 0;
						++depth;
					} else {
						IInspectable_Release(object);
					}
				} else {
					BOOL application_resources = depth && stack[depth - 1].object &&
						(!pending_name || (pending_length == 9 && !memcmp(pending_name, L"Resources", 9 * sizeof(WCHAR)))) &&
						is_application_dictionary(stack[depth - 1].object, object);
				if (pending_name && depth && !application_resources) {
					/* An unsupported outer object leaves an object-less scope; its nested members cannot be attached. */
					const HRESULT applied = stack[depth - 1].object ?
						raven_xaml_element_set_object(stack[depth - 1].object, pending_name, pending_length, object) : S_FALSE;
					/* S_FALSE is the setter contract's "the element has no such property": the compiled documents
					 * set application-defined members the engine does not model, and the Windows loader stores
					 * nothing for them — only a wrong-kind rejection (a FAILED status) is a document error. */
					if (FAILED(applied) || (target && applied != S_OK && applied != S_FALSE && !context->tolerant)) {
						IInspectable_Release(object);
						status = FAILED(applied) ? applied : E_NOTIMPL;
						goto done;
					}
				}
					pending_name = NULL;
					if (!*root) {
						*root = object;
						IInspectable_AddRef(object);
					}
					if (depth < LOADER_DEPTH) {
						stack[depth].object = object;
						stack[depth].kind = application_resources ? 4 : 0;
						stack[depth].deferred_target = application_resources ? stack[depth - 1].object : NULL;
						stack[depth].deferred_name = NULL;
						stack[depth].deferred_length = 0;
						++depth;
					} else {
						IInspectable_Release(object);
					}
				}
			} else if (depth < LOADER_DEPTH) {
				stack[depth].object = NULL;
				stack[depth].kind = 0;
				stack[depth].deferred_target = NULL;
				stack[depth].deferred_name = NULL;
				stack[depth].deferred_length = 0;
				++depth;
			}
			break;
		}
		case 23: case 24: case 25: {
			const uint16_t reference = next_u16(&r);
			IInspectable *object = NULL;
			struct value value = {value_none, NULL, 0, 0, 0};
			if (r.invalid) {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			if (kind != 23) {
				status = read_constant(&r, m, &value);
				if (FAILED(status))
					goto done;
			}
			if (target && !*target_used) {
				status = use_target(m, reference, target, &object);
				if (FAILED(status)) goto done;
				*target_used = TRUE;
				if (depth && !stack[depth - 1].object) {
					stack[depth - 1].object = object;
					IInspectable_AddRef(object);
				}
			} else status = create_reference(m, reference, &object);
			if (target && (FAILED(status) || !object) && !context->tolerant) { if (SUCCEEDED(status)) status = E_UNEXPECTED; goto done; }
			/* The skip convention: a type the runtime cannot build is an unapplied value when no target demands it, and
			 * a failed create must not poison the rest of the load. A malformed reference (E_INVALIDARG: the metadata
			 * does not name a type at all) is not a skip — it refuses the document. */
			if (FAILED(status) && status != E_INVALIDARG) status = S_OK;
			if (object) {
				if (depth && !stack[depth - 1].object) {
					stack[depth - 1].object = object;
					IInspectable_AddRef(object);
				}
				if (depth && stack[depth - 1].kind == 1) {
					/* A non-scoped object under a template scope is the root the same way a scoped one is. */
					if (raven_xaml_control_template_put_root(stack[depth - 1].object, object) == S_OK)
						stack[depth - 1].kind = 2;
					pending_name = NULL;
				} else {
					if (pending_name && depth) {
						HRESULT applied = raven_xaml_element_set_object(stack[depth - 1].object, pending_name, pending_length, object);
						if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) {
							IInspectable_Release(object);
							status = FAILED(applied) ? applied : E_NOTIMPL;
							goto done;
						}
					}
					pending_name = NULL;
				}
				if (!*root) {
					*root = object;
					IInspectable_AddRef(object);
				}
				/* A root object (the Application a compiled App.xaml creates before any scope exists) opens the scope the
				 * rest of the document builds inside: the dictionary that follows must see it as the parent whose
				 * Resources it becomes. The scope owns its own reference; the stream's matching pop closes it. */
				if (!depth && depth < LOADER_DEPTH) {
					stack[depth].object = object;
					IInspectable_AddRef(object);
					stack[depth].kind = 0;
					stack[depth].deferred_target = NULL;
					stack[depth].deferred_name = NULL;
					stack[depth].deferred_length = 0;
					++depth;
				}
				IInspectable_Release(object);
			}
			break;
		}
		case 3:
			/* AddNamespace declares and moves on. */
			next_u16(&r);
			status = skip_string(&r);
			if (FAILED(status)) goto done;
			break;
		case 18:
			/* PushScopeAddNamespace carries the same payload as AddNamespace, but it is a scope: the real App.xbf
			 * balances its stream only if the EndInitPopScope after the object created inside the namespace closes
			 * the namespace, leaving the MergedDictionaries collection scope beneath it for the AddToCollection.
			 * The scope carries no object of its own; a type the create inside it built lands there (the create
			 * node's empty-scope slot) and rides over it when it closes — the pop handler collapses an empty
			 * namespace scope into the collection or map scope beneath it. The namespace itself stays bookkeeping
			 * the loader's resolution never consults: a document's types resolve through the document's own table. */
			next_u16(&r);
			status = skip_string(&r);
			if (FAILED(status)) goto done;
			if (depth < LOADER_DEPTH) {
				stack[depth].object = NULL;
				stack[depth].kind = 6;
				stack[depth].deferred_target = NULL;
				stack[depth].deferred_name = NULL;
				stack[depth].deferred_length = 0;
				++depth;
			} else {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			break;
		case 13: {
			struct value value = {value_none, NULL, 0, 0, 0};
			status = read_constant(&r, m, &value);
			if (FAILED(status))
				goto done;
			if (depth && value.kind == value_string) {
				HRESULT applied = raven_xaml_element_set_name(stack[depth - 1].object, value.text, value.length);
				/* A mapped resource can carry its key as x:Name even when it is not a FrameworkElement. */
				if (applied == S_FALSE && resource_map->capacity && scope_tokens[depth - 1]) {
					const uint32_t token = scope_tokens[depth - 1];
					uint32_t slot = (token * 2654435761u) & (resource_map->capacity - 1);
					while (resource_map->entries[slot].token) {
						const WCHAR *key; UINT32 key_length;
						if (resource_map->entries[slot].token == token &&
							SUCCEEDED(metadata_string(m, resource_map->entries[slot].key, &key, &key_length)) &&
							key_length == value.length && !memcmp(key, value.text, key_length * sizeof(WCHAR))) {
							applied = S_OK;
							break;
						}
						slot = (slot + 1) & (resource_map->capacity - 1);
					}
				}
				if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) { status = FAILED(applied) ? applied : E_NOTIMPL; goto done; }
			} else if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
			break;
		}
		case 7: case 19: case 32: {
			const uint16_t reference = next_u16(&r);
			const WCHAR *name = NULL;
			UINT32 length = 0;
			pending_name = NULL;
			status = property_reference(m, reference, &name, &length);
			if (FAILED(status)) {
				if (status != CLASS_E_CLASSNOTAVAILABLE || (target && !context->tolerant)) goto done;
				if (status != CLASS_E_CLASSNOTAVAILABLE || (target && !context->tolerant)) goto done;
				status = S_OK;
				if (kind != 19) break;
			}
			if (kind == 19 && target && GetEnvironmentVariableA("RAVEN_TRACE_XAML_COLLECTIONS", (char[2]){0}, 2)) {
				char property_note[160], property_ascii[96] = {0};
				WideCharToMultiByte(CP_UTF8, 0, name, (int)length, property_ascii, sizeof property_ascii - 1, NULL, NULL);
				wsprintfA(property_note, "raven-xaml: collection property '%s' depth=%u\n", property_ascii, (unsigned)depth);
				raven_trace_note(property_note);
			}
			if (kind != 19 && pending_resource_property_value && length == 9 &&
				!memcmp(name, L"Resources", 9 * sizeof(WCHAR))) {
				IInspectable *owner = depth ? stack[depth - 1].object : target;
				const HRESULT applied = owner ?
					raven_xaml_element_apply_value(owner, name, length, pending_resource_property_value) : S_FALSE;
				IInspectable_Release(pending_resource_property_value);
				pending_resource_property_value = NULL;
				if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) {
					status = FAILED(applied) ? applied : E_NOTIMPL;
					goto done;
				}
				pending_name = NULL;
				break;
			}
			if (kind == 19) {
				IInspectable *collection = NULL;
				const BOOL resources = length == 9 && !memcmp(name, L"Resources", 9 * sizeof(WCHAR));
				if (depth == LOADER_DEPTH || (!depth && !resources)) {
					status = E_NOTIMPL; goto done;
				}
				if (length == 18 && !memcmp(name, L"MergedDictionaries", 18 * sizeof(WCHAR))) {
					if (!stack[depth - 1].object) {
						/* a create the skip convention left unbuilt: the scope still pushes, object-less */
						if (depth == LOADER_DEPTH) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
						memset(&stack[depth], 0, sizeof stack[depth]);
						stack[depth].kind = 3; ++depth;
						break;
					}
					status = get_merged_dictionaries(stack[depth - 1].object, &collection);
					if (FAILED(status)) goto done;
					memset(&stack[depth], 0, sizeof stack[depth]);
					stack[depth].object = collection; stack[depth].kind = 3; ++depth;
				} else if (length == 17 && !memcmp(name, L"ThemeDictionaries", 17 * sizeof(WCHAR))) {
					if (!stack[depth - 1].object) {
						if (depth == LOADER_DEPTH) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
						memset(&stack[depth], 0, sizeof stack[depth]);
						stack[depth].kind = 5; ++depth;
						break;
					}
					status = get_theme_dictionaries(stack[depth - 1].object, &collection);
					if (FAILED(status)) goto done;
					memset(&stack[depth], 0, sizeof stack[depth]);
					stack[depth].object = collection; stack[depth].kind = 5; ++depth;
				} else if (length == 9 && !memcmp(name, L"Resources", 9 * sizeof(WCHAR))) {
					IInspectable *owner = depth ? stack[depth - 1].object : target;
					if (!owner) {
						memset(&stack[depth], 0, sizeof stack[depth]);
						stack[depth].kind = 5; ++depth;
						break;
					}
					if (!depth) {
						__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *dictionary = NULL;
						if (SUCCEEDED(IInspectable_QueryInterface(owner,
							&IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&dictionary)) && dictionary) {
							dictionary->lpVtbl->Release(dictionary);
							collection = owner;
							IInspectable_AddRef(collection);
						} else {
							status = raven_xaml_element_get_resources(owner, &collection);
						}
					} else {
						status = raven_xaml_element_get_resources(owner, &collection);
					}
					if (FAILED(status)) goto done;
					memset(&stack[depth], 0, sizeof stack[depth]);
					stack[depth].object = collection; stack[depth].kind = 5; ++depth;
			} else if ((length == 5 && !memcmp(name, L"Items", 5 * sizeof(WCHAR))) ||
				(length == 15 && !memcmp(name, L"PrimaryCommands", 15 * sizeof(WCHAR))) ||
				(length == 8 && !memcmp(name, L"Children", 8 * sizeof(WCHAR))) ||
				(length == 14 && !memcmp(name, L"RowDefinitions", 14 * sizeof(WCHAR))) ||
				(length == 17 && !memcmp(name, L"ColumnDefinitions", 17 * sizeof(WCHAR))) ||
				(length == 17 && !memcmp(name, L"VisualStateGroups", 17 * sizeof(WCHAR))) ||
				(length == 7 && !memcmp(name, L"Inlines", 7 * sizeof(WCHAR))) ||
				(length == 6 && !memcmp(name, L"States", 6 * sizeof(WCHAR))) ||
				(length == 7 && !memcmp(name, L"Setters", 7 * sizeof(WCHAR)))) {
					/* The element collections a compiled page pushes: the panel's children and the grid's layout
					 * tracks. The scope takes the live vector the element owns, and the AddToCollection after each
					 * child's scope pops appends through the parameterized IVector`1. */
					if (!stack[depth - 1].object) {
						if (depth == LOADER_DEPTH) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
						memset(&stack[depth], 0, sizeof stack[depth]);
						stack[depth].kind = 3; ++depth;
						break;
					}
					status = element_collection_property(stack[depth - 1].object, name, length, &collection);
					if (FAILED(status)) {
						if (GetEnvironmentVariableA("RAVEN_TRACE_XAML_COLLECTIONS", (char[2]){0}, 2)) {
							char property_note[224], property_ascii[96] = {0}, owner_ascii[96] = "?";
							WideCharToMultiByte(CP_UTF8, 0, name, (int)length, property_ascii, sizeof property_ascii - 1, NULL, NULL);
							HSTRING owner_name = NULL;
							if (SUCCEEDED(IInspectable_GetRuntimeClassName(stack[depth - 1].object, &owner_name)) && owner_name) {
								UINT32 owner_length = 0;
								const WCHAR *owner_text = WindowsGetStringRawBuffer(owner_name, &owner_length);
								WideCharToMultiByte(CP_UTF8, 0, owner_text, (int)owner_length, owner_ascii, sizeof owner_ascii - 1, NULL, NULL);
								WindowsDeleteString(owner_name);
							}
							wsprintfA(property_note, "raven-xaml: collection property '%s' owner=%s failed hr=0x%08lx\n",
								property_ascii, owner_ascii, (unsigned long)status);
							raven_trace_note(property_note);
						}
						goto done;
					}
					memset(&stack[depth], 0, sizeof stack[depth]);
					stack[depth].object = collection; stack[depth].kind = 3; ++depth;
				} else {
					if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
					/* An unsupported collection still owns a scope; its children must not pop the dictionary. */
					memset(&stack[depth], 0, sizeof stack[depth]);
					stack[depth].kind = 3; ++depth;
				}
			} else {
				pending_name = name; pending_length = length;
			}
			break;
		}
		case 4: case 12: case 14: case 34: case 35: {
			struct value value = {value_none, NULL, 0, 0, 0};
			status = read_constant(&r, m, &value);
			if (FAILED(status)) goto done;
			if (kind == 4) {
				/* PushConstant: the value a keyed insertion consumes. A document that pushes a constant for any other
				 * purpose keeps the old shortcut, which ignored it. */
				pending_value = value;
				pending_value_valid = TRUE;
				pending_token = (uint32_t)(node_at - stream_begin) + 1;
				break;
			}
			if (kind == 34 || kind == 35) {
				/* ProvideStaticResourceValue/ProvideThemeResourceValue: the operand is the key of the resource this
				 * entry stands for, and the following keyed insertion stores the reference. The value is resolved
				 * when the entry is read, the way a compiled App.xaml names a resource another dictionary defines. */
				IInspectable *reference = NULL;
				if (value.kind != value_string || !value.text) {
					if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
					break;
				}
				status = raven_xaml_resource_reference_create(value.text, value.length, kind == 35, &reference);
				if (FAILED(status)) goto done;
				if (pending_object) IInspectable_Release(pending_object);
				pending_object = reference;
				pending_token = (uint32_t)(node_at - stream_begin) + 1;
				break;
			}
			if (kind == 12 || kind == 14) {
				char note[160];
				wsprintfA(note, "raven-xaml: SetConnectionId id=%d target=%p depth=%u tolerant=%d\n",
					(INT32)value.integer, target, (unsigned)depth, context->tolerant);
				raven_trace_note(note);
			}
			if (target && !context->tolerant) {
				/* Kinds 12 and 14 are SetConnectionId: the compiled page's hook into the generated
				 * IComponentConnector. The node rides the element scope it sits in (the traced
				 * TitleBarControl.xbf stream: id 1 the control, 2 the SystemButtonsColumn ColumnDefinition,
				 * 3 the DraggableBorder, 5/6 the Image and TextBlock inside it, 4 a ContentPresenter), and
				 * the generated Connect(connectionId, target) binds the control's named fields and event
				 * handlers — skipping it is why the traced constructor read a null SystemButtonsColumn field
				 * (shapr3d.dll+282c07f, the c0000005 reading this->[0x60] when the field was never bound).
				 * The binding connector the projected IComponentConnector2 may return takes precedence, the
				 * way the runtime reads it. */
				static const GUID IID_WinUIComponentConnector = {0xad401812, 0xb091, 0x51d0,
					{0xb9, 0x15, 0x2d, 0x68, 0x2c, 0xd2, 0xaf, 0x10}};
				static const GUID IID_IComponentConnector = {0xf6790987, 0xe6e5, 0x47f2,
					{0x92, 0xc6, 0xec, 0xcc, 0xe4, 0xba, 0x15, 0x9a}};
				static const GUID IID_IComponentConnector2 = {0xdc8f368b, 0xeccc, 0x498e,
					{0xb1, 0x39, 0x91, 0x14, 0x22, 0x54, 0xd7, 0xae}};
				typedef HRESULT (WINAPI *connect_invoke)(void *, INT32, void *);
				typedef HRESULT (WINAPI *binding_invoke)(void *, INT32, void *, void **);
				IInspectable *connect_target = depth ? stack[depth - 1].object : target;
				BOOL skip_connector_dispatch = FALSE;
				if (value.kind != value_integer) { status = E_NOTIMPL; goto done; }
				/* Dashboard app-bar controls are represented by basic elements until their runtime interfaces exist.
				 * Their generated Connect cases cast to those absent interfaces, so leave the placeholders unbound. */
				if (depth && (scope_type_references[depth - 1] == (0x8000 | 557) ||
					scope_type_references[depth - 1] == (0x8000 | 945) ||
					scope_type_references[depth - 1] == (0x8000 | 427) ||
					scope_type_references[depth - 1] == (0x8000 | 489) ||
					scope_type_references[depth - 1] == (0x8000 | 749) ||
					scope_type_references[depth - 1] == (0x8000 | 429))) {
					skip_connector_dispatch = TRUE;
					raven_trace_note("raven-xaml: app-bar placeholder connector skipped\n");
				}
				if (depth && !skip_connector_dispatch && !(scope_type_references[depth - 1] & 0x8000)) {
					WCHAR connected_type[MAX_NAME];
					UINT32 connected_length = 0;
					if (SUCCEEDED(metadata_type_name(m, scope_type_references[depth - 1], connected_type,
						ARRAYSIZE(connected_type), &connected_length)) &&
						(CompareStringOrdinal(connected_type, (int)connected_length, L"Shapr3D.UILibrary.RotatingIcon",
							-1, FALSE) == CSTR_EQUAL ||
						CompareStringOrdinal(connected_type, (int)connected_length, L"Shapr3D.Dashboard.OpenDownCommandBar",
							-1, FALSE) == CSTR_EQUAL ||
						CompareStringOrdinal(connected_type, (int)connected_length,
							L"Microsoft.UI.Xaml.Controls.AnimatedIcon", -1, FALSE) == CSTR_EQUAL ||
						CompareStringOrdinal(connected_type, (int)connected_length,
							L"Shapr3D.Editor.NonModals.NonModalPanel", -1, FALSE) == CSTR_EQUAL ||
						CompareStringOrdinal(connected_type, (int)connected_length,
							L"Microsoft.UI.Xaml.Controls.TextCommandBarFlyout", -1, FALSE) == CSTR_EQUAL)) {
						skip_connector_dispatch = TRUE;
						raven_trace_note("raven-xaml: RotatingIcon placeholder connector skipped\n");
					}
				}
				if (connect_target) {
					{
						HSTRING runtime_name = NULL;
						if (SUCCEEDED(IInspectable_GetRuntimeClassName(connect_target, &runtime_name)) && runtime_name) {
							UINT32 n = 0; const WCHAR *w = WindowsGetStringRawBuffer(runtime_name, &n);
							char ascii[128] = {0}, detail[192];
							WideCharToMultiByte(CP_UTF8, 0, w, n, ascii, sizeof ascii - 1, NULL, NULL);
							wsprintfA(detail, "raven-xaml: connector element id=%d class=%s ptr=%08lx%08lx\n",
								(INT32)value.integer, ascii, (unsigned long)((uintptr_t)connect_target >> 32),
								(unsigned long)(uintptr_t)connect_target);
							raven_trace_note(detail);
							WindowsDeleteString(runtime_name);
						}
					}
				/* MenuFlyout is a non-visual element but still carries named page fields in its
				 * generated connector, so it must be connected like other XAML objects. */
					if (connect_target) {
						HSTRING connect_name = NULL;
						if (SUCCEEDED(IInspectable_GetRuntimeClassName(connect_target, &connect_name)) && connect_name) {
							static const WCHAR menu_flyout_item_name[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
							UINT32 name_length = 0;
							const WCHAR *name = WindowsGetStringRawBuffer(connect_name, &name_length);
							if (CompareStringOrdinal(name, (int)name_length, menu_flyout_item_name, -1, FALSE) == CSTR_EQUAL) {
								/* MenuFlyoutItem is a text-only placeholder. Generated connectors cast to the platform's
								 * concrete menu-item implementation and return E_NOINTERFACE for this placeholder. */
								skip_connector_dispatch = TRUE;
								raven_trace_note("raven-xaml: inert dashboard MenuFlyoutItem connector skipped\n");
							}
							WindowsDeleteString(connect_name);
						}
					}
					if ((INT32)value.integer == 32) {
						char flag[8] = "";
						if (GetEnvironmentVariableA("RAVEN_TRACE_PAGE_IIDS", flag, sizeof flag)) {
							ULONG iid_count = 0;
							IID *iids = NULL;
							HRESULT iid_hr = target->lpVtbl->GetIids(target, &iid_count, &iids);
							char iid_note[128];
							wsprintfA(iid_note, "raven-xaml: connector page GetIids hr=0x%08lx count=%u\n",
								(unsigned long)iid_hr, (unsigned)iid_count);
							raven_trace_note(iid_note);
							for (ULONG index = 0; SUCCEEDED(iid_hr) && index < iid_count && index < 64; ++index) {
								wsprintfA(iid_note, "raven-xaml: connector page IID %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
									(unsigned long)iids[index].Data1, iids[index].Data2, iids[index].Data3,
									iids[index].Data4[0], iids[index].Data4[1], iids[index].Data4[2], iids[index].Data4[3],
									iids[index].Data4[4], iids[index].Data4[5], iids[index].Data4[6], iids[index].Data4[7]);
								raven_trace_note(iid_note);
							}
							if (iids) CoTaskMemFree(iids);
						}
					}
					IInspectable *connector_object = NULL;
					{
						HSTRING owner_name = NULL;
						if (SUCCEEDED(IInspectable_GetRuntimeClassName(target, &owner_name)) && owner_name) {
							UINT32 n = 0;
							const WCHAR *w = WindowsGetStringRawBuffer(owner_name, &n);
							char ascii[128] = {0}, detail[192];
							WideCharToMultiByte(CP_UTF8, 0, w, n, ascii, sizeof ascii - 1, NULL, NULL);
							wsprintfA(detail, "raven-xaml: connector owner id=%d class=%s ptr=%08lx%08lx\n",
								(INT32)value.integer, ascii, (unsigned long)((uintptr_t)target >> 32),
								(unsigned long)(uintptr_t)target);
							raven_trace_note(detail);
							WindowsDeleteString(owner_name);
						}
					}
					HRESULT held = skip_connector_dispatch ? E_NOINTERFACE :
						IInspectable_QueryInterface(target, &IID_WinUIComponentConnector, (void **)&connector_object);
					BOOL winui_connector = SUCCEEDED(held) && connector_object;
					if (!winui_connector && !skip_connector_dispatch)
						held = IInspectable_QueryInterface(target, &IID_IComponentConnector, (void **)&connector_object);
					if (SUCCEEDED(held) && connector_object && (INT32)value.integer == 32) {
						IUnknown *target_identity = NULL, *connector_identity = NULL;
						HRESULT target_identity_hr = IInspectable_QueryInterface(target, &IID_IUnknown, (void **)&target_identity);
						HRESULT connector_identity_hr = IInspectable_QueryInterface(connector_object, &IID_IUnknown,
							(void **)&connector_identity);
						char identity_note[224];
						wsprintfA(identity_note,
							"raven-xaml: connector identity id=32 target_hr=0x%08lx target=%08lx%08lx connector_hr=0x%08lx connector=%08lx%08lx same=%u\n",
							(unsigned long)target_identity_hr,
							(unsigned long)((uintptr_t)target_identity >> 32), (unsigned long)(uintptr_t)target_identity,
							(unsigned long)connector_identity_hr,
							(unsigned long)((uintptr_t)connector_identity >> 32), (unsigned long)(uintptr_t)connector_identity,
							target_identity && target_identity == connector_identity);
						raven_trace_note(identity_note);
						if (target_identity) IUnknown_Release(target_identity);
						if (connector_identity) IUnknown_Release(connector_identity);
						IUnknown *element_identity = NULL;
						HRESULT element_identity_hr = IInspectable_QueryInterface(connect_target, &IID_IUnknown,
							(void **)&element_identity);
						wsprintfA(identity_note,
							"raven-xaml: connector element identity id=32 hr=0x%08lx element=%08lx%08lx\n",
							(unsigned long)element_identity_hr,
							(unsigned long)((uintptr_t)element_identity >> 32), (unsigned long)(uintptr_t)element_identity);
						raven_trace_note(identity_note);
						if (element_identity) IUnknown_Release(element_identity);
					}
					{
						char note[128];
						wsprintfA(note, "raven-xaml: connector QI id=%d flavor=%s hr=0x%08lx target=%p element=%p\n",
							(INT32)value.integer, winui_connector ? "winui" : "uwp", (unsigned long)held, target, connect_target);
						raven_trace_note(note);
					}
					if (SUCCEEDED(held)) {
						void *connector = connector_object;
						void *binding_connector = NULL;
						HRESULT answered = E_NOINTERFACE;
						if (winui_connector) {
							/* WinUI's IComponentConnector includes GetBindingConnector after Connect. */
							answered = ((binding_invoke)(*(void ***)connector)[7])(connector,
								(INT32)value.integer, connect_target, &binding_connector);
						} else {
							void *as_connector2 = NULL;
							const HRESULT connector2_hr = IInspectable_QueryInterface(target, &IID_IComponentConnector2,
								&as_connector2);
							if (SUCCEEDED(connector2_hr) && as_connector2) {
								answered = ((binding_invoke)(*(void ***)as_connector2)[6])(as_connector2,
									(INT32)value.integer, connect_target, &binding_connector);
								IUnknown_Release((IUnknown *)as_connector2);
							}
						}
							{
								char note[128];
							wsprintfA(note, "raven-xaml: binding connector id=%d hr=0x%08lx present=%u\n",
								(INT32)value.integer, (unsigned long)answered, binding_connector != NULL);
								raven_trace_note(note);
							}
							if (SUCCEEDED(answered) && binding_connector) {
								IUnknown_Release((IUnknown *)connector_object);
								connector_object = (IInspectable *)binding_connector;
								connector = binding_connector;
							}
						{
							void **vtable = *(void ***)connector;
							HMODULE module = NULL;
							WCHAR path[MAX_PATH] = {0};
							char module_name[128] = "?", note[256];
							GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
								(LPCWSTR)vtable[6], &module);
							if (module && GetModuleFileNameW(module, path, ARRAYSIZE(path))) {
								const WCHAR *base = path;
								for (const WCHAR *at = path; *at; ++at) if (*at == L'\\' || *at == L'/') base = at + 1;
								WideCharToMultiByte(CP_UTF8, 0, base, -1, module_name, sizeof module_name, NULL, NULL);
							}
							wsprintfA(note, "raven-xaml: connector dispatch id=%d owner=%08lx%08lx vtbl=%08lx%08lx method=%08lx%08lx module=%s\n",
								(INT32)value.integer,
								(unsigned long)((uintptr_t)connector >> 32), (unsigned long)(uintptr_t)connector,
								(unsigned long)((uintptr_t)vtable >> 32), (unsigned long)(uintptr_t)vtable,
								(unsigned long)((uintptr_t)vtable[6] >> 32), (unsigned long)(uintptr_t)vtable[6], module_name);
							raven_trace_note(note);
						}
						const HRESULT called = ((connect_invoke)(*(void ***)connector)[6])(connector,
							(INT32)value.integer, connect_target);
						{
							char note[96];
							wsprintfA(note, "raven-xaml: connector Connect id=%d hr=0x%08lx\n",
								(INT32)value.integer, (unsigned long)called);
							raven_trace_note(note);
						}
		if (SUCCEEDED(called) && ((INT32)value.integer == 8 || (INT32)value.integer == 13)) {
			const HRESULT fallback = raven_xaml_shapr_login_fallback((IInspectable *)connector,
				connect_target, (INT32)value.integer);
			if (FAILED(fallback)) {
				char note[128];
				wsprintfA(note, "raven-xaml: Shapr login fallback bind failed 0x%08lx\n", (unsigned long)fallback);
				raven_trace_note(note);
			}
		}
						IUnknown_Release((IUnknown *)connector_object);
						if (FAILED(called)) { status = called; goto done; }
					}
					/* A target with no connector face keeps the skip: a dictionary target carries connection
					 * ids it never binds. */
				}
				break;
			}
			break;
		}
		case 10: {
			struct value key = {value_none, NULL, 0, 0, 0};
			IInspectable *value_object;
			status = read_constant(&r, m, &key);
			if (FAILED(status)) goto done;
			/* The value the entry takes: the object the just-closed scope attached, else the reference a preceding
			 * Provide node installed (nodes 34/35 are always followed by the keyed insertion), else a pushed constant. */
			value_object = last_object ? last_object : pending_object;
			if (resource_map->capacity && pending_token && !last_object) {
				uint32_t slot = (pending_token * 2654435761u) & (resource_map->capacity - 1);
				while (resource_map->entries[slot].token) {
					if (resource_map->entries[slot].token == pending_token) {
						struct value mapped_key = {0};
						mapped_key.kind = value_string;
						status = metadata_string(m, resource_map->entries[slot].key, &mapped_key.text, &mapped_key.length);
						if (SUCCEEDED(status)) status = add_to_dictionary(depth ? stack[depth - 1].object : NULL, &mapped_key,
							value_object, pending_value_valid ? &pending_value : NULL);
						if (FAILED(status)) goto done;
						if (!resource_map->entries[slot].applied) {
							resource_map->entries[slot].applied = TRUE;
							--resource_map->remaining;
						}
					}
					slot = (slot + 1) & (resource_map->capacity - 1);
				}
			}
			if (pending_theme_dictionary && value_object == pending_theme_dictionary) {
				const WCHAR *child_theme = effective_theme;
				UINT32 child_theme_length = effective_theme_length;
				IInspectable *deferred = NULL;
				BOOL into_used = FALSE;
				HRESULT loaded;
				if (key.kind == value_string && key.text &&
					((key.length == 5 && !memcmp(key.text, L"Light", 5 * sizeof(WCHAR))) ||
					 (key.length == 4 && !memcmp(key.text, L"Dark", 4 * sizeof(WCHAR))) ||
					 (key.length == 12 && !memcmp(key.text, L"HighContrast", 12 * sizeof(WCHAR))))) {
					child_theme = key.text;
					child_theme_length = key.length;
				}
				loaded = load_dictionary_content(m, pending_theme_begin, pending_theme_end, &deferred, value_object,
					&into_used, context, deferral_depth + 1, child_theme, child_theme_length, pending_map_start, pending_map_limit);
				if (deferred) IInspectable_Release(deferred);
				IInspectable_Release(pending_theme_dictionary);
				pending_theme_dictionary = NULL;
				if (target && FAILED(loaded)) {
					/* the nested load recorded its own node; the outer record must not overwrite it */
					nested_failed = TRUE;
					status = loaded;
					goto done;
				}
			}
			status = add_to_dictionary(depth ? stack[depth - 1].object : NULL, &key, value_object,
				pending_value_valid ? &pending_value : NULL);
			if (last_object) IInspectable_Release(last_object);
			last_object = NULL;
			if (pending_object) IInspectable_Release(pending_object);
			pending_object = NULL;
			pending_value_valid = FALSE;
			pending_token = 0;
			/* An entry whose value never materialized (the object creation was skipped: a struct the runtime does not
			 * activate, an unresolvable type) leaves the dictionary without the key when no target demands the
			 * document complete; with a target the miss is refused. */
			if (FAILED(status)) {
				if (target && !context->tolerant) goto done;
				status = S_OK;
			}
			break;
		}
		case 11:
			status = skip_string(&r);
			if (FAILED(status))
				goto done;
			break;
		case 15: {
			/* SetCustomRuntimeData: the object's deferred content lives in a substream, and the payload names it together
			 * with the runtime-data form that describes what the substream holds. The counts before the type are the
			 * legacy resource tables a Threshold-era document carried; they are persisted nodes even when empty. */
			const uint32_t stream_index = (uint32_t)next_vint(&r);
			const uint32_t statics = (uint32_t)next_vint(&r);
			const uint32_t themes = (uint32_t)next_vint(&r);
			uint32_t runtime_type = 0;
			size_t runtime_data;
			if (r.invalid || statics > 0x10000 || themes > 0x10000) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
			for (uint32_t index = 0; index < statics + themes; ++index)
				next_u16(&r);
			runtime_data = r.at;
			status = read_custom_runtime_data(&r, m, &runtime_type);
			if (FAILED(status))
				goto done;
			if (runtime_type == 8) {
				/* Style_v2 carries the setter values in its companion stream, indexed by property and node offset. */
				if (depth && stack[depth - 1].object) {
					status = materialize_style_v2(m, runtime_data, r.end, stream_index,
						stack[depth - 1].object, stack, depth, context, deferral_depth,
						effective_theme, effective_theme_length);
					if (FAILED(status) && GetEnvironmentVariableA("RAVEN_TRACE_NAVIGATION_VIEW_STYLE", NULL, 0)) {
						char note[128];
						wsprintfA(note, "raven-xaml: Style_v2 materialization skipped hr=0x%08lx stream=%u\n",
							(unsigned long)status, stream_index);
						raven_trace_note(note);
					}
					status = S_OK;
				}
				break;
			}
			/* A dictionary's deferred content is the substream itself. When the current object is the dictionary the
			 * content belongs to — the compiled App.xaml keeps filling its application dictionary after the theme
			 * dictionaries — the substream loads with that dictionary as its target, so the entries join what the
			 * scope already holds. Otherwise the substream builds a fresh dictionary that takes the placeholder's
			 * place, the way a theme dictionary's deferred content replaces the empty one the scope pushed. A
			 * substream that cannot be loaded leaves the placeholder in place, which is the skip the loader gives
			 * any unapplied value. */
			if (depth && context && deferral_depth < 2) {
				size_t deferred_begin = 0, deferred_end = 0;
				if (substream_range(context, stream_index, &deferred_begin, &deferred_end) &&
					deferred_begin < deferred_end) {
					IInspectable *deferred = NULL;
					__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *current = NULL;
					HRESULT loaded = S_OK;
					const int dictionary_content = runtime_type == 371 || runtime_type == 7 ||
						runtime_type == 10 || runtime_type == 12;
					if (runtime_type == 9) {
						/* ElementContent: the DeferredElement the create node pushed the scope for takes the named
						 * substream's root as its object, so the pop and AddToCollection that follow append the
						 * built subtree exactly the way an inline element would ride. */
						if (stack[depth - 1].kind == 0 && !stack[depth - 1].object) {
							BOOL used = target ? TRUE : FALSE;
							loaded = load_nodes(m, deferred_begin, deferred_end, &deferred, target, &used, context,
								deferral_depth + 1, effective_theme, effective_theme_length, 0, r.end, NULL);
							if (SUCCEEDED(loaded) && deferred) {
								stack[depth - 1].object = deferred;
								deferred = NULL;
							}
						}
						if (target && FAILED(loaded) && !context->tolerant) {
							nested_failed = TRUE;
							status = loaded;
							goto done;
						}
						break;
					}
					/* Theme dictionary content is keyed immediately after its scope closes; defer it until that key is known. */
					if (dictionary_content && depth >= 2 && stack[depth - 2].kind == 5 && stack[depth - 1].object) {
						if (pending_theme_dictionary) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
						pending_theme_dictionary = stack[depth - 1].object;
						IInspectable_AddRef(pending_theme_dictionary);
						pending_theme_begin = deferred_begin;
						pending_theme_end = deferred_end;
						pending_map_start = runtime_type == 10 ? runtime_data : 0;
						pending_map_limit = r.end;
						break;
					}
					if (dictionary_content && stack[depth - 1].object &&
						SUCCEEDED(IInspectable_QueryInterface(stack[depth - 1].object,
							&IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary, (void **)&current))) {
						BOOL into_used = FALSE;
						current->lpVtbl->Release(current);
						loaded = load_dictionary_content(m, deferred_begin, deferred_end, &deferred, stack[depth - 1].object,
							&into_used, context, deferral_depth + 1, effective_theme, effective_theme_length,
							runtime_type == 10 ? runtime_data : 0, r.end);
					} else {
						/* Deferred resources and styles create their own contents; the page connector is not
						 * the connector for these nested resource streams. */
						BOOL nested_target_used = FALSE;
						loaded = load_nodes(m, deferred_begin, deferred_end, &deferred, NULL, &nested_target_used, context,
							deferral_depth + 1, effective_theme, effective_theme_length, runtime_type == 10 ? runtime_data : 0, r.end, NULL);
						if (SUCCEEDED(loaded) && deferred) {
							__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary *dictionary = NULL;
							if (SUCCEEDED(IInspectable_QueryInterface(deferred, &IID__x_ABI_CWindows_CUI_CXaml_CIResourceDictionary,
								(void **)&dictionary)) && dictionary) {
								dictionary->lpVtbl->Release(dictionary);
								if (stack[depth - 1].object)
									IInspectable_Release(stack[depth - 1].object);
								stack[depth - 1].object = deferred;
								deferred = NULL;
							}
						}
					}
					if (deferred)
						IInspectable_Release(deferred);
					if (target && FAILED(loaded) && !context->tolerant) {
						nested_failed = TRUE;
						status = loaded;
						goto done;
					}
				}
			}
			break;
		}
		case 17: {
			const int32_t substream = (next_u16(&r), next_vint(&r));
			const int32_t statics = next_vint(&r);
			const int32_t themes = next_vint(&r);
			if (r.invalid || (uint64_t)statics + (uint64_t)themes > (r.end - r.at) / 2) {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			for (uint64_t index = 0; index < (uint64_t)statics + (uint64_t)themes; ++index)
				next_u16(&r);
			/* The deferred property the compiled control templates carry (ThemedImage.xbf's
			 * FrameworkTemplate_Template): the named substream is the template's content tree. The scope's
			 * object is the engine's ControlTemplate, and the substream builds its root the same way a
			 * deferred ElementContent substream builds its element; the template owns it for the attach that
			 * instantiates it later. */
			size_t deferred_begin = 0, deferred_end = 0;
			IInspectable *root = NULL;
			BOOL used = FALSE;
			HRESULT loaded;
			if (!depth || !stack[depth - 1].object ||
				(!raven_xaml_object_is_control_template(stack[depth - 1].object) &&
				 !raven_xaml_object_is_data_template(stack[depth - 1].object))) {
				status = E_NOTIMPL;
				goto done;
			}
			if (!substream_range(context, substream, &deferred_begin, &deferred_end) || deferred_begin >= deferred_end) {
				RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
				goto done;
			}
			/* Template content is part of the template object even when it comes from a tolerant theme or resource
			 * dictionary. Keep the current tolerant policy while walking it so unsupported descendants remain skippable,
			 * but do not leave a valid ControlTemplate without its root: controls such as NavigationView need that tree to
			 * render their content. Control templates carry their own generated connector and are not page bindings. */
			loaded = load_nodes(m, deferred_begin, deferred_end, &root, NULL, &used, context,
				deferral_depth + 1, effective_theme, effective_theme_length, 0, r.end, NULL);
			if (FAILED(loaded)) {
				if (!context->tolerant) {
					/* the nested load recorded its own node; the outer record must not overwrite it */
					nested_failed = TRUE;
					status = loaded;
					goto done;
				}
				/* A tolerant resource dictionary may contain template descendants the runtime cannot build. Keep
				 * the usable root, if one was created, without failing the containing theme dictionary. */
				status = S_OK;
			}
			if (root) {
				if (raven_xaml_object_is_data_template(stack[depth - 1].object))
					raven_xaml_data_template_put_root(stack[depth - 1].object, root);
				else
					raven_xaml_control_template_put_root(stack[depth - 1].object, root);
				IInspectable_Release(root);
			}
			break;
		}
		case 26: case 27: case 30: case 36: {
			/* 26/27 carry the value as the constant that follows the property; 30 (StaticResource) and 36 (ThemeResource)
			 * carry a resource key instead and the value is the one the scope stack resolves it to. A StringReference
			 * constant is the key form a compiled document uses. */
			const uint16_t reference = next_u16(&r);
			const WCHAR *name = NULL;
			UINT32 length = 0;
			const int resource = kind == 30 || kind == 36;
			struct value value = {value_none, NULL, 0, 0, 0};
			status = read_constant(&r, m, &value);
			if (FAILED(status))
				goto done;
			if (depth && SUCCEEDED(property_reference(m, reference, &name, &length))) {
				HRESULT applied = S_FALSE;
				if (!resource) {
					if (length == 6 && !memcmp(name, L"Source", 6 * sizeof(WCHAR)) && value.kind == value_string) {
						struct ambient_frame frame = {stack, depth, TlsGetValue(ambient_tls)};
						if (!TlsSetValue(ambient_tls, &frame)) { status = E_OUTOFMEMORY; goto done; }
						applied = apply_value(stack[depth - 1].object, name, length, &value);
						if (!TlsSetValue(ambient_tls, frame.previous)) { status = E_UNEXPECTED; goto done; }
					} else applied = apply_value(stack[depth - 1].object, name, length, &value);
				} else if (value.kind == value_string && value.text) {
					IInspectable *resolved = NULL;
					HRESULT resolved_status = resolve_resource(stack, depth, kind == 36, value.text, value.length, &resolved, 0,
						effective_theme, effective_theme_length);
					if (FAILED(resolved_status) && resolved_status != E_BOUNDS) { status = resolved_status; goto done; }
					if (SUCCEEDED(resolved_status) && resolved) {
						/* A skipped scope has no object to receive the resource; the skip convention, not a miss. */
						applied = stack[depth - 1].object
							? raven_xaml_element_apply_value(stack[depth - 1].object, name, length, resolved)
							: S_FALSE;
						if (target && !context->tolerant && applied != S_OK) trace_resource_failure(value.text, value.length, resolved);
						IInspectable_Release(resolved);
					} else if (target && !context->tolerant) trace_resource_failure(value.text, value.length, NULL);
				}
				if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) { status = FAILED(applied) ? applied : E_NOTIMPL; goto done; }
			} else if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
			break;
		}
		case 29: {
			/* SetValueTypeConvertedResolvedType: a property and a compiled type, the form a Style's TargetType arrives
			 * in. The type resolves to the authored short name; a property whose value is not a type name is refused. */
			const uint16_t reference = next_u16(&r);
			const uint16_t type_reference = next_u16(&r);
			const WCHAR *name = NULL, *type_name = NULL;
			UINT32 length = 0, type_length = 0;
			if (r.invalid) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
			if (depth && SUCCEEDED(property_reference(m, reference, &name, &length)) &&
				SUCCEEDED(type_reference_name(m, type_reference, &type_name, &type_length))) {
				HRESULT applied = raven_xaml_element_set_type(stack[depth - 1].object, name, length, type_name, type_length);
				if (target && applied != S_OK && applied != S_FALSE && !context->tolerant) { status = FAILED(applied) ? applied : E_NOTIMPL; goto done; }
			} else if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
			break;
		}
		case 28: case 31: case 38:
			next_u16(&r);
			next_u16(&r);
			/* TemplateBinding and the resolved-property forms apply when a template resolves them; a dictionary
			 * document tolerates their presence the way it tolerates any value it cannot store. */
			if (target && r.invalid) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; goto done; }
			if (target && !context->tolerant) { status = E_NOTIMPL; goto done; }
			break;
		default: {
			char message[] = "raven-xaml: unsupported XBF node 000\n";
			const size_t digits = sizeof message - 5;
			message[digits] = (char)('0' + kind / 100);
			message[digits + 1] = (char)('0' + (kind / 10) % 10);
			message[digits + 2] = (char)('0' + kind % 10);
			OutputDebugStringA(message);
			status = E_NOTIMPL;
			goto done;
		}
		}
		if (r.invalid) {
			RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG;
			goto done;
		}
		if (entry_frame && depth == 1 && !last_object && !pending_object && !pending_value_valid) {
			const uint32_t token = (uint32_t)(begin - stream_begin) + 1;
			for (uint32_t i = 0; i < resource_map->capacity; ++i)
				if (resource_map->entries[i].token == token) resource_map->entries[i].end = r.at;
			break;
		}
	}
done:
	g_current_effective_theme = previous_theme;
	g_current_effective_theme_length = previous_theme_length;
	TlsSetValue(deferred_tls, frame.previous);
	/* The deepest failure is the evidence the caller wants: a nested load records its own node before the outer one
	 * would overwrite it with the outer node. */
	if (SUCCEEDED(status) && target && !entry_frame && resource_map->remaining && !context->tolerant) {
		status = E_NOTIMPL;
		{
			/* Env-gated loader diagnostic (RAVEN_TRACE_XBF_KEYS): name the deferred entries the load
			 * executed but never inserted into their dictionary, so the failing resource keys are
			 * visible. */
			static int key_trace = -1;
			char trace_flag[8] = "";
			if (key_trace < 0)
				key_trace = GetEnvironmentVariableA("RAVEN_TRACE_XBF_KEYS", trace_flag, sizeof trace_flag) ? 1 : 0;
			if (key_trace) {
				char message[160];
				for (uint32_t i = 0; i < resource_map->capacity && i < 8; ++i) {
					const struct resource_map_entry *entry = &resource_map->entries[i];
					const WCHAR *text = NULL;
					UINT32 text_length = 0;
					WCHAR truncated[41];
					if (!entry->token) continue;
					metadata_string(m, entry->key, &text, &text_length);
					if (text && text_length) {
						UINT32 copy = text_length > 40 ? 40 : text_length;
						memcpy(truncated, text, copy * sizeof(WCHAR));
						truncated[copy] = 0;
					} else truncated[0] = 0;
					wsprintfA(message, "raven-xaml: unconsumed resource '%ls' seen=%u applied=%u\n",
						truncated[0] ? truncated : L"?", entry->seen, entry->applied);
					OutputDebugStringA(message);
				}
			}
		}
		for (uint32_t i = 0; i < resource_map->capacity; ++i)
			if (resource_map->entries[i].token && !resource_map->entries[i].seen) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; break; }
	}
	if (SUCCEEDED(status) && target && (pending_name || last_object || pending_theme_dictionary)) { RAVEN_XAML_INVALIDARG(); status = E_INVALIDARG; }
	if (FAILED(status) && !nested_failed) {
		char detail[256];
		wsprintfA(detail, "raven-xaml: failed node kind=%u depth=%u scope=%u offset=%u bytes=%u stream_end=%u metadata=%u type_ref=0x%04x\n",
			(unsigned)failed_kind, (unsigned)depth, depth ? (unsigned)stack[depth - 1].kind : 0u, (unsigned)node_at,
			(unsigned)(context ? context->size : 0), (unsigned)r.end, (unsigned)m->size, (unsigned)failed_type_reference);
		raven_trace_note(detail);
		char message[] = "raven-xaml: XBF failure at 00000000, status 00000000\n";
		static const char hex[] = "0123456789abcdef";
		last_failure_offset = (UINT32)node_at;
		last_failure_status = status;
		for (unsigned i = 0; i < 8; ++i) {
			message[27 + i] = hex[((UINT32)node_at >> ((7 - i) * 4)) & 15];
			message[44 + i] = hex[((UINT32)status >> ((7 - i) * 4)) & 15];
		}
		OutputDebugStringA(message);
	}
	if (last_object) IInspectable_Release(last_object);
	if (completed_value) IInspectable_Release(completed_value);
	if (pending_resource_property_value) IInspectable_Release(pending_resource_property_value);
	if (pending_object) IInspectable_Release(pending_object);
	if (pending_theme_dictionary) IInspectable_Release(pending_theme_dictionary);
	if (!entry_frame && resource_map->entries) HeapFree(GetProcessHeap(), 0, resource_map->entries);
	/* The scopes unwind without their deferred applications: a failed document never half-applies the templates it
	 * declared, and the objects the unwind releases own the only references the deferred targets held through them. */
	while (depth) {
		IInspectable *object = stack[--depth].object;
		if (object)
			IInspectable_Release(object);
	}
	raven_render_defer_end();
	return status;
}

/* The tolerant load the framework dictionary's merge uses: a document whose properties and objects the engine cannot
 * all store still merges what it can. The loaders run on the calling thread only, so the flag rides in a static. The
 * shape of the document is still validated; what is skipped is the application of values and objects the engine
 * refuses, the skip convention the app-document walk already gives a load without a target. */
static int g_tolerant_load;

static HRESULT load_document(const void *data, uint32_t size, IInspectable **root, IInspectable *target)
{
	const uint8_t *bytes = (const uint8_t *)data;
	uint32_t metadata_size, node_size, count;
	size_t table, node_end, substreams;
	struct metadata metadata;
	struct load_context context;
	HRESULT status;
	BOOL target_used = FALSE;
	context.tolerant = g_tolerant_load;
	if (!root)
		return E_POINTER;
	*root = NULL;
	if (!bytes || size < 12 || bytes[0] != 'X' || bytes[1] != 'B' || bytes[2] != 'F' || bytes[3] != 0)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:2343\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	metadata_size = read_u32(bytes + 4);
	node_size = read_u32(bytes + 8);
	if (metadata_size > size - 12)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:2347\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	table = (size_t)12 + metadata_size;
	if (node_size < 4 || (size_t)node_size > size - table)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:2350\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	node_end = table + node_size;
	status = metadata_parse(&metadata, bytes, table);
	if (FAILED(status))
		return status;
	count = read_u32(bytes + table);
	if ((size_t)count > (node_end - table - 4) / 8)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:2357\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	substreams = table + 4 + (size_t)count * 8;
	context.m = &metadata;
	context.table = table;
	context.nodes = substreams;
	context.count = count;
	context.size = size;
	/* Validate every extent before creating any objects; a later invalid stream cannot leak the first root. */
	for (uint32_t index = 0; index < count; ++index) {
		const uint32_t node_offset = read_u32(bytes + table + 4 + (size_t)index * 8);
		const uint32_t line_offset = read_u32(bytes + table + 4 + (size_t)index * 8 + 4);
		if (node_offset > line_offset || line_offset > node_end - substreams)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_loader.c:2369\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (count) {
		const uint32_t node_offset = read_u32(bytes + table + 4);
		const uint32_t line_offset = read_u32(bytes + table + 4 + 4);
		const size_t begin = substreams + node_offset, end = substreams + line_offset;
		status = load_nodes(&metadata, begin, end, root, target, &target_used, &context, 0, g_pending_effective_theme, g_pending_effective_theme_length, 0, 0, NULL);
		if (FAILED(status)) {
			char trace_flag[2], note[192];
			if (GetEnvironmentVariableA("RAVEN_TRACE_XBF_LOAD", trace_flag, sizeof trace_flag)) {
				wsprintfA(note, "raven-xaml: XBF document failed hr=0x%08lx bytes=%u metadata=%u nodes=%u target=%p\n",
					(unsigned long)status, size, metadata_size, node_size, target);
				OutputDebugStringA(note);
			}
			if (*root) {
				IInspectable_Release(*root);
				*root = NULL;
			}
			return status;
		}
	}
	return target && !target_used ? E_INVALIDARG : S_OK;
}

__declspec(dllexport) HRESULT WINAPI RavenXamlLoad(const void *data, uint32_t size, IInspectable **root)
{
	return load_document(data, size, root, NULL);
}

/* The target form: a document applied INTO an object the caller already owns (Application.LoadComponent and a dictionary's
 * Source both use it). Exported so a fixture can populate Application.Resources the way a compiled App.xaml does. */
__declspec(dllexport) const WCHAR *raven_xaml_get_current_theme(UINT32 *length)
{
	if (length) *length = g_current_effective_theme_length;
	return g_current_effective_theme;
}

__declspec(dllexport) void raven_xaml_set_pending_theme(const WCHAR *theme, UINT32 length)
{
	g_pending_effective_theme = theme;
	g_pending_effective_theme_length = length;
}

/* The target form: a document applied INTO an object the caller already owns (Application.LoadComponent and a dictionary's
 * Source both use it). Exported so a fixture can populate Application.Resources the way a compiled App.xaml does. */
__declspec(dllexport) HRESULT raven_xaml_load_into(const void *data, uint32_t size, IInspectable *target)
{
	IInspectable *root = NULL;
	if (!target) return E_POINTER;
	HRESULT result = load_document(data, size, &root, target);
	if (root) IInspectable_Release(root);
	return result;
}

__declspec(dllexport) HRESULT raven_xaml_load_into_tolerant(const void *data, uint32_t size, IInspectable *target)
{
	IInspectable *root = NULL;
	if (!target) return E_POINTER;
	g_tolerant_load = 1;
	HRESULT result = load_document(data, size, &root, target);
	g_tolerant_load = 0;
	if (root) IInspectable_Release(root);
	return result;
}
