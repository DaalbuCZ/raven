/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Small Windows.Data.Json surface used by packaged apps. This keeps JSON values backed by their parsed source so
 * stringify and named-value access preserve the input, while the parser handles the ordinary JSON grammar. */
#define INITGUID
#define CONST_VTABLE
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include <windows.data.json.h>
#include <windows.foundation.h>
#include <windows.foundation.collections.h>
#include <winstring.h>
#include <stdlib.h>
#include <wchar.h>

#define JSON_ALLOC(n) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (n))
#define JSON_FREE(p) HeapFree(GetProcessHeap(), 0, (p))
#define JSON_E_BOUNDS ((HRESULT)0x8000000b)

typedef __x_ABI_CWindows_CData_CJson_CIJsonObject json_object_i;
typedef __x_ABI_CWindows_CData_CJson_CIJsonObjectVtbl json_object_vtbl;
typedef __x_ABI_CWindows_CData_CJson_CIJsonValue json_value_i;
typedef __x_ABI_CWindows_CData_CJson_CIJsonValueVtbl json_value_vtbl;
typedef __x_ABI_CWindows_CData_CJson_CIJsonArray json_array_i;
typedef __x_ABI_CWindows_CData_CJson_CIJsonArrayVtbl json_array_vtbl;
typedef __x_ABI_CWindows_CFoundation_CIStringable stringable_i;
typedef __FIMap_2_HSTRING_Windows__CData__CJson__CIJsonValue json_map_i;
typedef __FIMap_2_HSTRING_Windows__CData__CJson__CIJsonValueVtbl json_map_vtbl;
typedef __FIMapView_2_HSTRING_Windows__CData__CJson__CIJsonValue json_map_view_i;
typedef __FIMapView_2_HSTRING_Windows__CData__CJson__CIJsonValueVtbl json_map_view_vtbl;
typedef __FIVector_1_Windows__CData__CJson__CIJsonValue json_vector_i;
typedef __FIVector_1_Windows__CData__CJson__CIJsonValueVtbl json_vector_vtbl;
typedef __FIVectorView_1_Windows__CData__CJson__CIJsonValue json_vector_view_i;
typedef __FIVectorView_1_Windows__CData__CJson__CIJsonValueVtbl json_vector_view_vtbl;

static const WCHAR json_object_class_name[] = L"Windows.Data.Json.JsonObject";
static const WCHAR json_value_class_name[] = L"Windows.Data.Json.JsonValue";
static const IID IID_IJsonObjectStatics = {0x2289f159, 0x54de, 0x45d8, {0xab,0xcc,0x22,0x60,0x3f,0xa0,0x66,0xa0}};

enum json_type { json_null, json_boolean, json_number, json_string_value, json_array, json_object };

struct json_node {
	struct json_node *next, *children, *last_child;
	HSTRING key, text, raw;
	enum json_type type;
	DOUBLE number;
};

static DOUBLE json_number_value(const WCHAR *text, UINT32 length)
{
	UINT32 at = 0;
	DOUBLE value = 0.0, fraction = 0.1;
	int negative = 0, exponent = 0, exponent_negative = 0;
	if (at < length && text[at] == L'-') { negative = 1; ++at; }
	while (at < length && text[at] >= L'0' && text[at] <= L'9')
		value = value * 10.0 + (text[at++] - L'0');
	if (at < length && text[at] == L'.') {
		++at;
		while (at < length && text[at] >= L'0' && text[at] <= L'9') {
			value += (text[at++] - L'0') * fraction;
			fraction *= 0.1;
		}
	}
	if (at < length && (text[at] == L'e' || text[at] == L'E')) {
		++at;
		if (at < length && (text[at] == L'+' || text[at] == L'-')) exponent_negative = text[at++] == L'-';
		while (at < length && text[at] >= L'0' && text[at] <= L'9') {
			if (exponent < 400) exponent = exponent * 10 + (text[at] - L'0');
			++at;
		}
	}
	if (exponent > 308) exponent = 308;
	while (exponent-- > 0) value = exponent_negative ? value / 10.0 : value * 10.0;
	return negative ? -value : value;
}

struct json_document {
	LONG refs;
	HSTRING source;
	struct json_node *root;
};

struct json_instance {
	json_object_i object;
	json_value_i value;
	json_array_i array;
	json_map_i map;
	json_vector_i vector;
	stringable_i stringable;
	LONG refs;
	struct json_document *document;
	struct json_node *node;
};

/* A JsonObject's map view keeps the parsed document alive and exposes a stable range of its entries. */
struct json_map_view {
	const json_map_view_vtbl *lpVtbl;
	LONG refs;
	struct json_document *document;
	struct json_node *object;
	struct json_node *first;
	UINT32 count;
};

struct json_vector_view {
	const json_vector_view_vtbl *lpVtbl;
	LONG refs;
	struct json_document *document;
	struct json_node *first;
	UINT32 count;
};

struct json_parser {
	const WCHAR *text;
	UINT32 length, at;
	UINT32 depth;
};

static const json_object_vtbl json_object_table;
static const json_value_vtbl json_value_table;
static const json_array_vtbl json_array_table;
static const json_map_vtbl json_map_table;
static const json_map_view_vtbl json_map_view_table;
static const json_vector_vtbl json_vector_table;
static const json_vector_view_vtbl json_vector_view_table;
static const __x_ABI_CWindows_CFoundation_CIStringableVtbl json_stringable_table;

static BOOL json_trace_enabled(void)
{
	WCHAR enabled[2];
	return GetEnvironmentVariableW(L"RAVEN_TRACE_JSON", enabled, ARRAYSIZE(enabled)) && enabled[0] == L'1';
}

static void json_trace(const char *operation, enum json_type type, UINT32 index, HRESULT result)
{
	if (json_trace_enabled()) {
		char line[128];
		wsprintfA(line, "raven-json: %s type=%u index=%u hr=%08lx\n", operation,
			(unsigned)type, (unsigned)index, (unsigned long)result);
		OutputDebugStringA(line);
	}
}

static void json_node_free(struct json_node *node)
{
	while (node) {
		struct json_node *next = node->next;
		json_node_free(node->children);
		if (node->key) WindowsDeleteString(node->key);
		if (node->text) WindowsDeleteString(node->text);
		if (node->raw) WindowsDeleteString(node->raw);
		JSON_FREE(node);
		node = next;
	}
}

static void json_document_addref(struct json_document *document)
{ InterlockedIncrement(&document->refs); }

static void json_document_release(struct json_document *document)
{
	if (InterlockedDecrement(&document->refs)) return;
	json_node_free(document->root);
	if (document->source) WindowsDeleteString(document->source);
	JSON_FREE(document);
}

static void json_space(struct json_parser *parser)
{
	while (parser->at < parser->length && (parser->text[parser->at] == L' ' || parser->text[parser->at] == L'\t' ||
		parser->text[parser->at] == L'\r' || parser->text[parser->at] == L'\n')) ++parser->at;
}

static int json_hex(WCHAR ch)
{
	if (ch >= L'0' && ch <= L'9') return (int)(ch - L'0');
	if (ch >= L'a' && ch <= L'f') return (int)(ch - L'a') + 10;
	if (ch >= L'A' && ch <= L'F') return (int)(ch - L'A') + 10;
	return -1;
}

static HRESULT json_string(struct json_parser *parser, HSTRING *out)
{
	WCHAR *decoded;
	UINT32 count = 0;
	if (!out) return E_POINTER;
	*out = NULL;
	if (parser->at >= parser->length || parser->text[parser->at++] != L'"') return E_INVALIDARG;
	decoded = JSON_ALLOC(((SIZE_T)parser->length + 1) * sizeof(WCHAR));
	if (!decoded) return E_OUTOFMEMORY;
	while (parser->at < parser->length) {
		WCHAR ch = parser->text[parser->at++];
		if (ch == L'"') {
			HRESULT result = WindowsCreateString(decoded, count, out);
			JSON_FREE(decoded);
			return result;
		}
		if (ch < 0x20) { JSON_FREE(decoded); return E_INVALIDARG; }
		if (ch == L'\\') {
			if (parser->at >= parser->length) { JSON_FREE(decoded); return E_INVALIDARG; }
			ch = parser->text[parser->at++];
			switch (ch) {
			case L'"': case L'\\': case L'/': break;
			case L'b': ch = L'\b'; break;
			case L'f': ch = L'\f'; break;
			case L'n': ch = L'\n'; break;
			case L'r': ch = L'\r'; break;
			case L't': ch = L'\t'; break;
			case L'u': {
				UINT32 code = 0;
				if (parser->length - parser->at < 4) { JSON_FREE(decoded); return E_INVALIDARG; }
				for (UINT32 digit = 0; digit < 4; ++digit) {
					int value = json_hex(parser->text[parser->at++]);
					if (value < 0) { JSON_FREE(decoded); return E_INVALIDARG; }
					code = (code << 4) | (UINT32)value;
				}
				ch = (WCHAR)code;
				break;
			}
			default: JSON_FREE(decoded); return E_INVALIDARG;
			}
		}
		decoded[count++] = ch;
	}
	JSON_FREE(decoded);
	return E_INVALIDARG;
}

static struct json_node *json_parse_value(struct json_parser *parser, HRESULT *error);

static struct json_node *json_parse_container(struct json_parser *parser, enum json_type type, HRESULT *error)
{
	struct json_node *node = JSON_ALLOC(sizeof(*node));
	WCHAR end = type == json_object ? L'}' : L']';
	if (!node) { *error = E_OUTOFMEMORY; return NULL; }
	node->type = type;
	++parser->at;
	++parser->depth;
	if (parser->depth > 64) { *error = E_INVALIDARG; goto fail; }
	json_space(parser);
	if (parser->at < parser->length && parser->text[parser->at] == end) { ++parser->at; --parser->depth; return node; }
	for (;;) {
		struct json_node *child;
		if (type == json_object) {
			HSTRING key = NULL;
			if (parser->at >= parser->length || parser->text[parser->at] != L'"') { *error = E_INVALIDARG; goto fail; }
			*error = json_string(parser, &key);
			if (FAILED(*error)) goto fail;
			json_space(parser);
			if (parser->at >= parser->length || parser->text[parser->at++] != L':') {
				WindowsDeleteString(key); *error = E_INVALIDARG; goto fail;
			}
			json_space(parser);
			child = json_parse_value(parser, error);
			if (!child) { WindowsDeleteString(key); goto fail; }
			child->key = key;
		} else {
			child = json_parse_value(parser, error);
			if (!child) goto fail;
		}
		if (node->last_child) node->last_child->next = child;
		else node->children = child;
		node->last_child = child;
		json_space(parser);
		if (parser->at >= parser->length) { *error = E_INVALIDARG; goto fail; }
		if (parser->text[parser->at] == end) { ++parser->at; --parser->depth; return node; }
		if (parser->text[parser->at++] != L',') { *error = E_INVALIDARG; goto fail; }
		json_space(parser);
	}
fail:
	--parser->depth;
	json_node_free(node);
	return NULL;
}

static struct json_node *json_parse_value(struct json_parser *parser, HRESULT *error)
{
	UINT32 start;
	struct json_node *node;
	json_space(parser);
	start = parser->at;
	if (start >= parser->length) { *error = E_INVALIDARG; return NULL; }
	if (parser->text[start] == L'{' || parser->text[start] == L'[') {
		node = json_parse_container(parser, parser->text[start] == L'{' ? json_object : json_array, error);
		if (!node) return NULL;
	} else if (parser->text[start] == L'"') {
		node = JSON_ALLOC(sizeof(*node));
		if (!node) { *error = E_OUTOFMEMORY; return NULL; }
		node->type = json_string_value;
		*error = json_string(parser, &node->text);
		if (FAILED(*error)) { JSON_FREE(node); return NULL; }
	} else {
		node = JSON_ALLOC(sizeof(*node));
		if (!node) { *error = E_OUTOFMEMORY; return NULL; }
		if (parser->text[start] == L't' && parser->length - start >= 4 &&
			!memcmp(parser->text + start, L"true", 4 * sizeof(WCHAR))) {
			node->type = json_boolean; parser->at += 4;
		} else if (parser->text[start] == L'f' && parser->length - start >= 5 &&
			!memcmp(parser->text + start, L"false", 5 * sizeof(WCHAR))) {
			node->type = json_boolean; parser->at += 5;
		} else if (parser->text[start] == L'n' && parser->length - start >= 4 &&
			!memcmp(parser->text + start, L"null", 4 * sizeof(WCHAR))) {
			node->type = json_null; parser->at += 4;
		} else if (parser->text[start] == L'-' || (parser->text[start] >= L'0' && parser->text[start] <= L'9')) {
			UINT32 at = start;
			node->type = json_number;
			if (parser->text[at] == L'-') ++at;
			if (at >= parser->length) { *error = E_INVALIDARG; goto number_fail; }
			if (parser->text[at] == L'0') ++at;
			else {
				if (parser->text[at] < L'1' || parser->text[at] > L'9') { *error = E_INVALIDARG; goto number_fail; }
				while (at < parser->length && parser->text[at] >= L'0' && parser->text[at] <= L'9') ++at;
			}
			if (at < parser->length && parser->text[at] == L'.') {
				++at;
				if (at >= parser->length || parser->text[at] < L'0' || parser->text[at] > L'9') { *error = E_INVALIDARG; goto number_fail; }
				while (at < parser->length && parser->text[at] >= L'0' && parser->text[at] <= L'9') ++at;
			}
			if (at < parser->length && (parser->text[at] == L'e' || parser->text[at] == L'E')) {
				++at;
				if (at < parser->length && (parser->text[at] == L'+' || parser->text[at] == L'-')) ++at;
				if (at >= parser->length || parser->text[at] < L'0' || parser->text[at] > L'9') { *error = E_INVALIDARG; goto number_fail; }
				while (at < parser->length && parser->text[at] >= L'0' && parser->text[at] <= L'9') ++at;
			}
			node->number = json_number_value(parser->text + start, at - start);
			parser->at = at;
		} else {
			*error = E_INVALIDARG; goto number_fail;
		}
	}
	*error = WindowsCreateString(parser->text + start, parser->at - start, &node->raw);
	if (FAILED(*error)) { json_node_free(node); return NULL; }
	return node;
number_fail:
	JSON_FREE(node);
	return NULL;
}

static HRESULT json_document_parse(HSTRING input, struct json_document **out)
{
	struct json_parser parser = {0};
	struct json_document *document;
	HRESULT result = S_OK;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!input) return E_INVALIDARG;
	parser.text = WindowsGetStringRawBuffer(input, &parser.length);
	document = JSON_ALLOC(sizeof(*document));
	if (!document) return E_OUTOFMEMORY;
	document->refs = 1;
	document->root = json_parse_value(&parser, &result);
	if (!document->root) { json_document_release(document); return result; }
	json_space(&parser);
	if (parser.at != parser.length || document->root->type != json_object) {
		json_document_release(document);
		return E_INVALIDARG;
	}
	*out = document;
	return S_OK;
}

static struct json_instance *json_instance_create(struct json_document *document, struct json_node *node)
{
	struct json_instance *instance = JSON_ALLOC(sizeof(*instance));
	if (!instance) return NULL;
	instance->object.lpVtbl = &json_object_table;
	instance->value.lpVtbl = &json_value_table;
	instance->array.lpVtbl = &json_array_table;
	instance->map.lpVtbl = &json_map_table;
	instance->vector.lpVtbl = &json_vector_table;
	instance->stringable.lpVtbl = &json_stringable_table;
	instance->refs = 1;
	instance->document = document;
	instance->node = node;
	json_document_addref(document);
	return instance;
}

static struct json_instance *json_from_object(json_object_i *iface)
{ return CONTAINING_RECORD(iface, struct json_instance, object); }
static struct json_instance *json_from_value(json_value_i *iface)
{ return CONTAINING_RECORD(iface, struct json_instance, value); }
static struct json_instance *json_from_map(json_map_i *iface)
{ return CONTAINING_RECORD(iface, struct json_instance, map); }
static struct json_instance *json_from_stringable(stringable_i *iface)
{ return CONTAINING_RECORD(iface, struct json_instance, stringable); }

static HRESULT json_instance_query(struct json_instance *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject))
		*out = self->node->type == json_object ? (void *)&self->object : (void *)&self->value;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CData_CJson_CIJsonValue))
		*out = &self->value;
	else if (self->node->type == json_object && IsEqualIID(iid, &IID___x_ABI_CWindows_CData_CJson_CIJsonObject))
		*out = &self->object;
	else if (self->node->type == json_array && IsEqualIID(iid, &IID___x_ABI_CWindows_CData_CJson_CIJsonArray))
		*out = &self->array;
	else if (self->node->type == json_object && IsEqualIID(iid, &IID___FIMap_2_HSTRING_Windows__CData__CJson__CIJsonValue))
		*out = &self->map;
	else if (self->node->type == json_array && IsEqualIID(iid, &IID___FIVector_1_Windows__CData__CJson__CIJsonValue))
		*out = &self->vector;
	else if (IsEqualIID(iid, &IID___x_ABI_CWindows_CFoundation_CIStringable))
		*out = &self->stringable;
	else if (IsEqualIID(iid, &IID_IWeakReferenceSource))
		return E_NOINTERFACE;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}

static ULONG json_instance_addref(struct json_instance *self)
{ return (ULONG)InterlockedIncrement(&self->refs); }

static ULONG json_instance_release(struct json_instance *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		json_document_release(self->document);
		JSON_FREE(self);
	}
	return (ULONG)refs;
}

static HRESULT json_empty_iids(ULONG *count, IID **iids)
{
	if (!count || !iids) return E_POINTER;
	*count = 0;
	*iids = NULL;
	return S_OK;
}

static HRESULT json_inspectable_name(struct json_instance *self, HSTRING *name)
{
	if (!name) return E_POINTER;
	return WindowsCreateString(self->node->type == json_object ? json_object_class_name : json_value_class_name,
		self->node->type == json_object ? ARRAYSIZE(json_object_class_name) - 1 : ARRAYSIZE(json_value_class_name) - 1, name);
}

static HRESULT json_inspectable_trust(TrustLevel *level)
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }

static struct json_node *json_find(struct json_node *object, HSTRING name)
{
	UINT32 length = 0;
	const WCHAR *key = WindowsGetStringRawBuffer(name, &length);
	for (struct json_node *node = object->children; node; node = node->next) {
		UINT32 key_length = 0;
		const WCHAR *node_key = WindowsGetStringRawBuffer(node->key, &key_length);
		if (key && node_key && key_length == length && CompareStringOrdinal(key, (int)length, node_key, (int)key_length, FALSE) == CSTR_EQUAL)
			return node;
	}
	return NULL;
}

static HRESULT json_make_value(struct json_instance *self, struct json_node *node, json_value_i **out)
{
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!node) return JSON_E_BOUNDS;
	value = json_instance_create(self->document, node);
	if (!value) return E_OUTOFMEMORY;
	*out = &value->value;
	return S_OK;
}

static HRESULT WINAPI json_object_query(json_object_i *iface, REFIID iid, void **out)
{ return json_instance_query(json_from_object(iface), iid, out); }
static ULONG WINAPI json_object_addref(json_object_i *iface)
{ return json_instance_addref(json_from_object(iface)); }
static ULONG WINAPI json_object_release(json_object_i *iface)
{ return json_instance_release(json_from_object(iface)); }
static HRESULT WINAPI json_object_iids(json_object_i *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_object_name(json_object_i *iface, HSTRING *name)
{ return json_inspectable_name(json_from_object(iface), name); }
static HRESULT WINAPI json_object_trust(json_object_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_object_get_value(json_object_i *iface, HSTRING name, json_value_i **value)
{ struct json_instance *self = json_from_object(iface); return json_make_value(self, json_find(self->node, name), value); }
static HRESULT WINAPI json_object_set_value(json_object_i *iface, HSTRING name, json_value_i *value)
{ (void)iface; (void)name; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI json_object_get_object(json_object_i *iface, HSTRING name, json_object_i **out)
{
	struct json_instance *self = json_from_object(iface), *child;
	struct json_node *node = json_find(self->node, name);
	if (!out) return E_POINTER;
	*out = NULL;
	if (!node) { json_trace("GetNamedObject", json_object, 0, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_object) { json_trace("GetNamedObject", node->type, 0, E_INVALIDARG); return E_INVALIDARG; }
	child = json_instance_create(self->document, node);
	if (!child) { json_trace("GetNamedObject", node->type, 0, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &child->object;
	json_trace("GetNamedObject", node->type, 0, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_object_get_array(json_object_i *iface, HSTRING name, __x_ABI_CWindows_CData_CJson_CIJsonArray **out)
{
	struct json_instance *self = json_from_object(iface), *array;
	struct json_node *node = json_find(self->node, name);
	if (!out) return E_POINTER;
	*out = NULL;
	if (!node) { json_trace("GetNamedArray", json_array, 0, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_array) { json_trace("GetNamedArray", node->type, 0, E_INVALIDARG); return E_INVALIDARG; }
	array = json_instance_create(self->document, node);
	if (!array) { json_trace("GetNamedArray", node->type, 0, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &array->array;
	json_trace("GetNamedArray", node->type, 0, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_object_get_string(json_object_i *iface, HSTRING name, HSTRING *out)
{
	struct json_node *node = json_find(json_from_object(iface)->node, name);
	if (!out) return E_POINTER;
	*out = NULL;
	if (!node) { json_trace("GetNamedString", json_null, 0, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_string_value) { json_trace("GetNamedString", node->type, 0, E_INVALIDARG); return E_INVALIDARG; }
	HRESULT result = WindowsDuplicateString(node->text, out);
	json_trace("GetNamedString", node->type, 0, result);
	return result;
}
static HRESULT WINAPI json_object_get_number(json_object_i *iface, HSTRING name, DOUBLE *out)
{
	struct json_node *node = json_find(json_from_object(iface)->node, name);
	if (!out) return E_POINTER;
	if (!node) return JSON_E_BOUNDS;
	if (node->type != json_number) return E_INVALIDARG;
	*out = node->number;
	return S_OK;
}
static HRESULT WINAPI json_object_get_boolean(json_object_i *iface, HSTRING name, boolean *out)
{
	struct json_node *node = json_find(json_from_object(iface)->node, name);
	const WCHAR *text;
	if (!out) return E_POINTER;
	if (!node) return JSON_E_BOUNDS;
	if (node->type != json_boolean) return E_INVALIDARG;
	text = WindowsGetStringRawBuffer(node->raw, NULL);
	*out = text && text[0] == L't';
	return S_OK;
}

static HRESULT WINAPI json_value_query(json_value_i *iface, REFIID iid, void **out)
{ return json_instance_query(json_from_value(iface), iid, out); }
static ULONG WINAPI json_value_addref(json_value_i *iface)
{ return json_instance_addref(json_from_value(iface)); }
static ULONG WINAPI json_value_release(json_value_i *iface)
{ return json_instance_release(json_from_value(iface)); }
static HRESULT WINAPI json_value_iids(json_value_i *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_value_name(json_value_i *iface, HSTRING *name)
{ return json_inspectable_name(json_from_value(iface), name); }
static HRESULT WINAPI json_value_trust(json_value_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_value_type(json_value_i *iface, __x_ABI_CWindows_CData_CJson_CJsonValueType *out)
{
	if (!out) return E_POINTER;
	*out = (__x_ABI_CWindows_CData_CJson_CJsonValueType)json_from_value(iface)->node->type;
	return S_OK;
}
static HRESULT WINAPI json_value_stringify(json_value_i *iface, HSTRING *out)
{
	if (!out) return E_POINTER;
	return WindowsDuplicateString(json_from_value(iface)->node->raw, out);
}
static HRESULT WINAPI json_value_get_string(json_value_i *iface, HSTRING *out)
{
	struct json_node *node = json_from_value(iface)->node;
	if (!out) return E_POINTER;
	*out = NULL;
	if (node->type != json_string_value) return E_INVALIDARG;
	return WindowsDuplicateString(node->text, out);
}
static HRESULT WINAPI json_value_get_number(json_value_i *iface, DOUBLE *out)
{
	struct json_node *node = json_from_value(iface)->node;
	if (!out) return E_POINTER;
	if (node->type != json_number) return E_INVALIDARG;
	*out = node->number;
	return S_OK;
}
static HRESULT WINAPI json_value_get_boolean(json_value_i *iface, boolean *out)
{
	struct json_node *node = json_from_value(iface)->node;
	const WCHAR *text;
	if (!out) return E_POINTER;
	if (node->type != json_boolean) return E_INVALIDARG;
	text = WindowsGetStringRawBuffer(node->raw, NULL);
	*out = text && text[0] == L't';
	return S_OK;
}
static UINT32 json_array_size(struct json_node *array)
{
	UINT32 size = 0;
	for (struct json_node *node = array->children; node; node = node->next) ++size;
	return size;
}
static struct json_node *json_array_at(struct json_node *array, UINT32 index)
{
	struct json_node *node = array->children;
	while (node && index--) node = node->next;
	return node;
}
static struct json_vector_view *json_vector_view_create(struct json_document *document,
	struct json_node *first, UINT32 count)
{
	struct json_vector_view *view = JSON_ALLOC(sizeof(*view));
	if (!view) return NULL;
	view->lpVtbl = &json_vector_view_table;
	view->refs = 1;
	view->document = document;
	view->first = first;
	view->count = count;
	json_document_addref(document);
	InterlockedIncrement(&raven_xaml_objects);
	return view;
}
static HRESULT WINAPI json_array_query(json_array_i *iface, REFIID iid, void **out)
{ return json_instance_query(CONTAINING_RECORD(iface, struct json_instance, array), iid, out); }
static ULONG WINAPI json_array_addref(json_array_i *iface)
{ return json_instance_addref(CONTAINING_RECORD(iface, struct json_instance, array)); }
static ULONG WINAPI json_array_release(json_array_i *iface)
{ return json_instance_release(CONTAINING_RECORD(iface, struct json_instance, array)); }
static HRESULT WINAPI json_array_iids(json_array_i *iface, ULONG *count, IID **iids)
{
	static const IID list[] = {IID___x_ABI_CWindows_CData_CJson_CIJsonArray,
		IID___FIVector_1_Windows__CData__CJson__CIJsonValue};
	(void)iface;
	if (!count || !iids) return E_POINTER;
	IID *copy = CoTaskMemAlloc(sizeof(list));
	if (!copy) return E_OUTOFMEMORY;
	memcpy(copy, list, sizeof(list));
	*count = ARRAYSIZE(list);
	*iids = copy;
	return S_OK;
}
static HRESULT WINAPI json_array_name(json_array_i *iface, HSTRING *name)
{ return json_inspectable_name(CONTAINING_RECORD(iface, struct json_instance, array), name); }
static HRESULT WINAPI json_array_trust(json_array_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_array_get_object_at(json_array_i *iface, UINT32 index, json_object_i **out)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, array);
	struct json_node *node;
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	node = json_array_at(self->node, index);
	if (!node) { json_trace("GetObjectAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_object) { json_trace("GetObjectAt", node->type, index, E_INVALIDARG); return E_INVALIDARG; }
	value = json_instance_create(self->document, node);
	if (!value) { json_trace("GetObjectAt", node->type, index, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &value->object;
	json_trace("GetObjectAt", node->type, index, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_array_get_array_at(json_array_i *iface, UINT32 index, json_array_i **out)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, array);
	struct json_node *node;
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	node = json_array_at(self->node, index);
	if (!node) { json_trace("GetArrayAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_array) { json_trace("GetArrayAt", node->type, index, E_INVALIDARG); return E_INVALIDARG; }
	value = json_instance_create(self->document, node);
	if (!value) { json_trace("GetArrayAt", node->type, index, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &value->array;
	json_trace("GetArrayAt", node->type, index, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_array_get_string_at(json_array_i *iface, UINT32 index, HSTRING *out)
{
	struct json_node *node = json_array_at(CONTAINING_RECORD(iface, struct json_instance, array)->node, index);
	if (!out) return E_POINTER;
	*out = NULL;
	if (!node) { json_trace("GetStringAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_string_value) { json_trace("GetStringAt", node->type, index, E_INVALIDARG); return E_INVALIDARG; }
	HRESULT result = WindowsDuplicateString(node->text, out);
	json_trace("GetStringAt", node->type, index, result);
	return result;
}
static HRESULT WINAPI json_array_get_number_at(json_array_i *iface, UINT32 index, DOUBLE *out)
{
	struct json_node *node = json_array_at(CONTAINING_RECORD(iface, struct json_instance, array)->node, index);
	if (!out) return E_POINTER;
	if (!node) { json_trace("GetNumberAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_number) return E_INVALIDARG;
	*out = node->number;
	json_trace("GetNumberAt", node->type, index, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_array_get_boolean_at(json_array_i *iface, UINT32 index, boolean *out)
{
	struct json_node *node = json_array_at(CONTAINING_RECORD(iface, struct json_instance, array)->node, index);
	const WCHAR *text;
	if (!out) return E_POINTER;
	if (!node) { json_trace("GetBooleanAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	if (node->type != json_boolean) return E_INVALIDARG;
	text = WindowsGetStringRawBuffer(node->raw, NULL);
	*out = text && text[0] == L't';
	json_trace("GetBooleanAt", node->type, index, S_OK);
	return S_OK;
}
static const json_array_vtbl json_array_table = {
	json_array_query, json_array_addref, json_array_release, json_array_iids, json_array_name, json_array_trust,
	json_array_get_object_at, json_array_get_array_at, json_array_get_string_at,
	json_array_get_number_at, json_array_get_boolean_at
};
static HRESULT WINAPI json_vector_query(json_vector_i *iface, REFIID iid, void **out)
{ return json_instance_query(CONTAINING_RECORD(iface, struct json_instance, vector), iid, out); }
static ULONG WINAPI json_vector_addref(json_vector_i *iface)
{ return json_instance_addref(CONTAINING_RECORD(iface, struct json_instance, vector)); }
static ULONG WINAPI json_vector_release(json_vector_i *iface)
{ return json_instance_release(CONTAINING_RECORD(iface, struct json_instance, vector)); }
static HRESULT WINAPI json_vector_iids(json_vector_i *iface, ULONG *count, IID **iids)
{
	static const IID list[] = {IID___FIVector_1_Windows__CData__CJson__CIJsonValue};
	(void)iface;
	if (!count || !iids) return E_POINTER;
	IID *copy = CoTaskMemAlloc(sizeof(list));
	if (!copy) return E_OUTOFMEMORY;
	memcpy(copy, list, sizeof(list));
	*count = ARRAYSIZE(list);
	*iids = copy;
	return S_OK;
}
static HRESULT WINAPI json_vector_name(json_vector_i *iface, HSTRING *name)
{ return json_inspectable_name(CONTAINING_RECORD(iface, struct json_instance, vector), name); }
static HRESULT WINAPI json_vector_trust(json_vector_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_vector_get_at(json_vector_i *iface, UINT32 index, json_value_i **out)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, vector);
	struct json_node *node;
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	node = json_array_at(self->node, index);
	if (!node) { json_trace("IVector.GetAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	value = json_instance_create(self->document, node);
	if (!value) { json_trace("IVector.GetAt", node->type, index, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &value->value;
	json_trace("IVector.GetAt", node->type, index, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_vector_size(json_vector_i *iface, UINT32 *out)
{
	struct json_node *node = CONTAINING_RECORD(iface, struct json_instance, vector)->node;
	if (!out) return E_POINTER;
	*out = json_array_size(node);
	json_trace("IVector.get_Size", node->type, *out, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_vector_get_view(json_vector_i *iface, json_vector_view_i **out)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, vector);
	struct json_vector_view *view;
	if (!out) return E_POINTER;
	*out = NULL;
	view = json_vector_view_create(self->document, self->node->children, json_array_size(self->node));
	if (!view) { json_trace("IVector.GetView", self->node->type, 0, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = (json_vector_view_i *)view;
	json_trace("IVector.GetView", self->node->type, view->count, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_vector_index_of(json_vector_i *iface, json_value_i *element, UINT32 *index, boolean *found)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, vector);
	struct json_instance *needle;
	UINT32 at = 0;
	if (!index || !found) return E_POINTER;
	*index = 0; *found = FALSE;
	if (!element) return E_POINTER;
	needle = json_from_value(element);
	for (struct json_node *node = self->node->children; node; node = node->next, ++at) {
		if (needle->document == self->document && needle->node == node) { *index = at; *found = TRUE; break; }
	}
	return S_OK;
}
static HRESULT WINAPI json_vector_set_at(json_vector_i *iface, UINT32 index, json_value_i *value)
{ (void)iface; (void)index; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_insert_at(json_vector_i *iface, UINT32 index, json_value_i *value)
{ (void)iface; (void)index; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_remove_at(json_vector_i *iface, UINT32 index)
{ (void)iface; (void)index; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_append(json_vector_i *iface, json_value_i *value)
{ (void)iface; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_remove_at_end(json_vector_i *iface)
{ (void)iface; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_clear(json_vector_i *iface)
{ (void)iface; return E_NOTIMPL; }
static HRESULT WINAPI json_vector_get_many(json_vector_i *iface, UINT32 start, UINT32 capacity, json_value_i **items, UINT32 *actual)
{
	struct json_instance *self = CONTAINING_RECORD(iface, struct json_instance, vector);
	struct json_node *node = self->node->children;
	UINT32 size = json_array_size(self->node), count = 0;
	if (!actual || (capacity && !items)) return E_POINTER;
	*actual = 0;
	if (start > size) return JSON_E_BOUNDS;
	while (start-- && node) node = node->next;
	while (count < capacity && node) {
		struct json_instance *value = json_instance_create(self->document, node);
		if (!value) {
			while (count) {
				--count;
				IInspectable_Release((IInspectable *)items[count]);
			}
			return E_OUTOFMEMORY;
		}
		items[count++] = &value->value;
		node = node->next;
	}
	*actual = count;
	return S_OK;
}
static HRESULT WINAPI json_vector_replace_all(json_vector_i *iface, UINT32 count, json_value_i **items)
{ (void)iface; (void)count; (void)items; return E_NOTIMPL; }
static const json_vector_vtbl json_vector_table = {
	json_vector_query, json_vector_addref, json_vector_release, json_vector_iids, json_vector_name, json_vector_trust,
	json_vector_get_at, json_vector_size, json_vector_get_view, json_vector_index_of,
	json_vector_set_at, json_vector_insert_at, json_vector_remove_at, json_vector_append,
	json_vector_remove_at_end, json_vector_clear, json_vector_get_many, json_vector_replace_all
};
static HRESULT WINAPI json_vector_view_query(json_vector_view_i *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IInspectable) &&
		!IsEqualIID(iid, &IID___FIVectorView_1_Windows__CData__CJson__CIJsonValue)) return E_NOINTERFACE;
	*out = iface;
	InterlockedIncrement(&((struct json_vector_view *)iface)->refs);
	return S_OK;
}
static ULONG WINAPI json_vector_view_addref(json_vector_view_i *iface)
{ return (ULONG)InterlockedIncrement(&((struct json_vector_view *)iface)->refs); }
static ULONG WINAPI json_vector_view_release(json_vector_view_i *iface)
{
	struct json_vector_view *self = (struct json_vector_view *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		json_document_release(self->document);
		JSON_FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI json_vector_view_iids(json_vector_view_i *iface, ULONG *count, IID **iids)
{
	static const IID list[] = {IID___FIVectorView_1_Windows__CData__CJson__CIJsonValue};
	(void)iface;
	if (!count || !iids) return E_POINTER;
	IID *copy = CoTaskMemAlloc(sizeof(list));
	if (!copy) return E_OUTOFMEMORY;
	memcpy(copy, list, sizeof(list));
	*count = ARRAYSIZE(list);
	*iids = copy;
	return S_OK;
}
static HRESULT WINAPI json_vector_view_name(json_vector_view_i *iface, HSTRING *name)
{
	static const WCHAR text[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.Data.Json.IJsonValue>";
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(text, ARRAYSIZE(text) - 1, name);
}
static HRESULT WINAPI json_vector_view_trust(json_vector_view_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_vector_view_get_at(json_vector_view_i *iface, UINT32 index, json_value_i **out)
{
	struct json_vector_view *self = (struct json_vector_view *)iface;
	struct json_node *node = self->first;
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	if (index >= self->count) { json_trace("IVectorView.GetAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	while (index-- && node) node = node->next;
	if (!node) { json_trace("IVectorView.GetAt", json_null, index, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	value = json_instance_create(self->document, node);
	if (!value) { json_trace("IVectorView.GetAt", node->type, index, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &value->value;
	json_trace("IVectorView.GetAt", node->type, index, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_vector_view_size(json_vector_view_i *iface, UINT32 *out)
{
	struct json_vector_view *self = (struct json_vector_view *)iface;
	if (!out) return E_POINTER;
	*out = self->count;
	json_trace("IVectorView.get_Size", json_array, *out, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_vector_view_index_of(json_vector_view_i *iface, json_value_i *element, UINT32 *index, BOOLEAN *found)
{
	struct json_vector_view *self = (struct json_vector_view *)iface;
	struct json_instance *needle;
	struct json_node *node = self->first;
	if (!index || !found) return E_POINTER;
	*index = 0; *found = FALSE;
	if (!element) return E_POINTER;
	needle = json_from_value(element);
	for (UINT32 i = 0; i < self->count && node; ++i, node = node->next)
		if (needle->document == self->document && needle->node == node) { *index = i; *found = TRUE; break; }
	return S_OK;
}
static HRESULT WINAPI json_vector_view_get_many(json_vector_view_i *iface, UINT32 start, UINT32 capacity, json_value_i **items, UINT32 *actual)
{
	struct json_vector_view *self = (struct json_vector_view *)iface;
	struct json_node *node = self->first;
	UINT32 count = 0;
	if (!actual || (capacity && !items)) return E_POINTER;
	*actual = 0;
	if (start > self->count) return JSON_E_BOUNDS;
	while (start-- && node) node = node->next;
	while (count < capacity && node) {
		struct json_instance *value = json_instance_create(self->document, node);
		if (!value) {
			while (count) {
				--count;
				IInspectable_Release((IInspectable *)items[count]);
			}
			return E_OUTOFMEMORY;
		}
		items[count++] = &value->value;
		node = node->next;
	}
	*actual = count;
	return S_OK;
}
static const json_vector_view_vtbl json_vector_view_table = {
	json_vector_view_query, json_vector_view_addref, json_vector_view_release, json_vector_view_iids,
	json_vector_view_name, json_vector_view_trust, json_vector_view_get_at, json_vector_view_size,
	json_vector_view_index_of, json_vector_view_get_many
};
static HRESULT WINAPI json_value_get_array(json_value_i *iface, __x_ABI_CWindows_CData_CJson_CIJsonArray **out)
{
	struct json_instance *self = json_from_value(iface), *array;
	if (!out) return E_POINTER;
	*out = NULL;
	if (self->node->type != json_array) return E_INVALIDARG;
	array = json_instance_create(self->document, self->node);
	if (!array) return E_OUTOFMEMORY;
	*out = &array->array;
	return S_OK;
}
static HRESULT WINAPI json_value_get_object(json_value_i *iface, json_object_i **out)
{
	struct json_instance *self = json_from_value(iface), *object;
	if (!out) return E_POINTER;
	*out = NULL;
	if (self->node->type != json_object) return E_INVALIDARG;
	object = json_instance_create(self->document, self->node);
	if (!object) return E_OUTOFMEMORY;
	*out = &object->object;
	return S_OK;
}

static HRESULT WINAPI json_map_query(json_map_i *iface, REFIID iid, void **out)
{ return json_instance_query(json_from_map(iface), iid, out); }
static ULONG WINAPI json_map_addref(json_map_i *iface)
{ return json_instance_addref(json_from_map(iface)); }
static ULONG WINAPI json_map_release(json_map_i *iface)
{ return json_instance_release(json_from_map(iface)); }
static HRESULT WINAPI json_map_iids(json_map_i *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_map_name(json_map_i *iface, HSTRING *name)
{ return json_inspectable_name(json_from_map(iface), name); }
static HRESULT WINAPI json_map_trust(json_map_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_map_lookup(json_map_i *iface, HSTRING key, json_value_i **out)
{
	struct json_instance *self = json_from_map(iface);
	struct json_node *node = json_find(self->node, key);
	HRESULT result = json_make_value(self, node, out);
	json_trace("IMap.Lookup", node ? node->type : json_null, 0, result);
	return result;
}
static HRESULT WINAPI json_map_size(json_map_i *iface, UINT32 *out)
{
	UINT32 size = 0;
	if (!out) return E_POINTER;
	for (struct json_node *node = json_from_map(iface)->node->children; node; node = node->next) ++size;
	*out = size;
	return S_OK;
}
static HRESULT WINAPI json_map_has_key(json_map_i *iface, HSTRING key, boolean *out)
{ if (!out) return E_POINTER; *out = json_find(json_from_map(iface)->node, key) != NULL; return S_OK; }
static struct json_node *json_map_view_find(struct json_map_view *self, HSTRING key)
{
	UINT32 key_length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(key, &key_length);
	struct json_node *node = self->first;
	for (UINT32 i = 0; i < self->count && node; ++i, node = node->next) {
		UINT32 length = 0;
		const WCHAR *candidate = WindowsGetStringRawBuffer(node->key, &length);
		if (text && candidate && length == key_length &&
			CompareStringOrdinal(text, (int)length, candidate, (int)length, FALSE) == CSTR_EQUAL)
			return node;
	}
	return NULL;
}
static struct json_map_view *json_map_view_create(struct json_document *document, struct json_node *object,
	struct json_node *first, UINT32 count)
{
	struct json_map_view *view = JSON_ALLOC(sizeof(*view));
	if (!view) return NULL;
	view->lpVtbl = &json_map_view_table;
	view->refs = 1;
	view->document = document;
	view->object = object;
	view->first = first;
	view->count = count;
	json_document_addref(document);
	InterlockedIncrement(&raven_xaml_objects);
	return view;
}
static HRESULT WINAPI json_map_view_query(json_map_view_i *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IInspectable) &&
		!IsEqualIID(iid, &IID_IAgileObject) &&
		!IsEqualIID(iid, &IID___FIMapView_2_HSTRING_Windows__CData__CJson__CIJsonValue)) return E_NOINTERFACE;
	*out = iface;
	InterlockedIncrement(&((struct json_map_view *)iface)->refs);
	return S_OK;
}
static ULONG WINAPI json_map_view_addref(json_map_view_i *iface)
{ return (ULONG)InterlockedIncrement(&((struct json_map_view *)iface)->refs); }
static ULONG WINAPI json_map_view_release(json_map_view_i *iface)
{
	struct json_map_view *self = (struct json_map_view *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		json_document_release(self->document);
		JSON_FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI json_map_view_iids(json_map_view_i *iface, ULONG *count, IID **iids)
{
	static const IID list[] = {IID___FIMapView_2_HSTRING_Windows__CData__CJson__CIJsonValue};
	(void)iface;
	if (!count || !iids) return E_POINTER;
	IID *copy = CoTaskMemAlloc(sizeof(list));
	if (!copy) return E_OUTOFMEMORY;
	memcpy(copy, list, sizeof(list));
	*count = ARRAYSIZE(list);
	*iids = copy;
	return S_OK;
}
static HRESULT WINAPI json_map_view_name(json_map_view_i *iface, HSTRING *name)
{
	static const WCHAR text[] = L"Windows.Foundation.Collections.IMapView`2<String,Windows.Data.Json.IJsonValue>";
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(text, ARRAYSIZE(text) - 1, name);
}
static HRESULT WINAPI json_map_view_trust(json_map_view_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_map_view_lookup(json_map_view_i *iface, HSTRING key, json_value_i **out)
{
	struct json_map_view *self = (struct json_map_view *)iface;
	struct json_node *node;
	struct json_instance *value;
	if (!out) return E_POINTER;
	*out = NULL;
	node = json_map_view_find(self, key);
	if (!node) { json_trace("IMapView.Lookup", json_null, 0, JSON_E_BOUNDS); return JSON_E_BOUNDS; }
	value = json_instance_create(self->document, node);
	if (!value) { json_trace("IMapView.Lookup", node->type, 0, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = &value->value;
	json_trace("IMapView.Lookup", node->type, 0, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_map_view_size(json_map_view_i *iface, UINT32 *size)
{ if (!size) return E_POINTER; *size = ((struct json_map_view *)iface)->count; return S_OK; }
static HRESULT WINAPI json_map_view_has_key(json_map_view_i *iface, HSTRING key, boolean *found)
{ if (!found) return E_POINTER; *found = json_map_view_find((struct json_map_view *)iface, key) != NULL; return S_OK; }
static HRESULT WINAPI json_map_view_split(json_map_view_i *iface, json_map_view_i **first, json_map_view_i **second)
{
	struct json_map_view *self = (struct json_map_view *)iface;
	struct json_node *middle = self->first;
	UINT32 first_count;
	struct json_map_view *left, *right;
	if (!first || !second) return E_POINTER;
	*first = NULL;
	*second = NULL;
	if (self->count < 2) return S_OK;
	first_count = self->count / 2;
	for (UINT32 i = 0; i < first_count && middle; ++i) middle = middle->next;
	left = json_map_view_create(self->document, self->object, self->first, first_count);
	if (!left) return E_OUTOFMEMORY;
	right = json_map_view_create(self->document, self->object, middle, self->count - first_count);
	if (!right) { json_map_view_release((json_map_view_i *)left); return E_OUTOFMEMORY; }
	*first = (json_map_view_i *)left;
	*second = (json_map_view_i *)right;
	return S_OK;
}
static const json_map_view_vtbl json_map_view_table = {
	json_map_view_query, json_map_view_addref, json_map_view_release, json_map_view_iids,
	json_map_view_name, json_map_view_trust, json_map_view_lookup, json_map_view_size,
	json_map_view_has_key, json_map_view_split
};
static HRESULT WINAPI json_map_get_view(json_map_i *iface, __FIMapView_2_HSTRING_Windows__CData__CJson__CIJsonValue **out)
{
	struct json_instance *self = json_from_map(iface);
	struct json_node *node = self->node->children;
	UINT32 count = 0;
	struct json_map_view *view;
	if (!out) return E_POINTER;
	*out = NULL;
	for (struct json_node *entry = node; entry; entry = entry->next) ++count;
	view = json_map_view_create(self->document, self->node, node, count);
	if (!view) { json_trace("IMap.GetView", self->node->type, 0, E_OUTOFMEMORY); return E_OUTOFMEMORY; }
	*out = (json_map_view_i *)view;
	json_trace("IMap.GetView", self->node->type, count, S_OK);
	return S_OK;
}
static HRESULT WINAPI json_map_insert(json_map_i *iface, HSTRING key, json_value_i *value, boolean *replaced)
{ (void)iface; (void)key; (void)value; if (replaced) *replaced = FALSE; return E_NOTIMPL; }
static HRESULT WINAPI json_map_remove(json_map_i *iface, HSTRING key)
{ (void)iface; (void)key; return E_NOTIMPL; }
static HRESULT WINAPI json_map_clear(json_map_i *iface)
{ (void)iface; return E_NOTIMPL; }

static HRESULT WINAPI json_stringable_query(stringable_i *iface, REFIID iid, void **out)
{ return json_instance_query(json_from_stringable(iface), iid, out); }
static ULONG WINAPI json_stringable_addref(stringable_i *iface)
{ return json_instance_addref(json_from_stringable(iface)); }
static ULONG WINAPI json_stringable_release(stringable_i *iface)
{ return json_instance_release(json_from_stringable(iface)); }
static HRESULT WINAPI json_stringable_iids(stringable_i *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_stringable_name(stringable_i *iface, HSTRING *name)
{ return json_inspectable_name(json_from_stringable(iface), name); }
static HRESULT WINAPI json_stringable_trust(stringable_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_stringable_to_string(stringable_i *iface, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(json_from_stringable(iface)->node->raw, out); }

static const json_object_vtbl json_object_table = {
	json_object_query, json_object_addref, json_object_release, json_object_iids, json_object_name, json_object_trust,
	json_object_get_value, json_object_set_value, json_object_get_object, json_object_get_array,
	json_object_get_string, json_object_get_number, json_object_get_boolean
};
static const json_value_vtbl json_value_table = {
	json_value_query, json_value_addref, json_value_release, json_value_iids, json_value_name, json_value_trust,
	json_value_type, json_value_stringify, json_value_get_string, json_value_get_number, json_value_get_boolean,
	json_value_get_array, json_value_get_object
};
static const json_map_vtbl json_map_table = {
	json_map_query, json_map_addref, json_map_release, json_map_iids, json_map_name, json_map_trust,
	json_map_lookup, json_map_size, json_map_has_key, json_map_get_view, json_map_insert, json_map_remove, json_map_clear
};
static const __x_ABI_CWindows_CFoundation_CIStringableVtbl json_stringable_table = {
	json_stringable_query, json_stringable_addref, json_stringable_release, json_stringable_iids,
	json_stringable_name, json_stringable_trust, json_stringable_to_string
};

typedef struct json_object_statics_i json_object_statics_i;
typedef struct json_object_statics_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(json_object_statics_i *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(json_object_statics_i *);
	ULONG (STDMETHODCALLTYPE *Release)(json_object_statics_i *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(json_object_statics_i *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(json_object_statics_i *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(json_object_statics_i *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *Parse)(json_object_statics_i *, HSTRING, json_object_i **);
	HRESULT (STDMETHODCALLTYPE *TryParse)(json_object_statics_i *, HSTRING, json_object_i **, boolean *);
} json_object_statics_vtbl;
struct json_object_statics_i { const json_object_statics_vtbl *lpVtbl; };

struct json_factory {
	IActivationFactory activation;
	json_object_statics_i statics;
	LONG refs;
};

static HRESULT WINAPI json_factory_query(IActivationFactory *iface, REFIID iid, void **out);
static ULONG WINAPI json_factory_addref(IActivationFactory *iface);
static ULONG WINAPI json_factory_release(IActivationFactory *iface);
static HRESULT WINAPI json_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids);
static HRESULT WINAPI json_factory_name(IActivationFactory *iface, HSTRING *name);
static HRESULT WINAPI json_factory_trust(IActivationFactory *iface, TrustLevel *level);
static HRESULT WINAPI json_factory_activate(IActivationFactory *iface, IInspectable **instance);
static HRESULT WINAPI json_statics_query(json_object_statics_i *iface, REFIID iid, void **out);
static ULONG WINAPI json_statics_addref(json_object_statics_i *iface);
static ULONG WINAPI json_statics_release(json_object_statics_i *iface);
static HRESULT WINAPI json_statics_iids(json_object_statics_i *iface, ULONG *count, IID **iids);
static HRESULT WINAPI json_statics_name(json_object_statics_i *iface, HSTRING *name);
static HRESULT WINAPI json_statics_trust(json_object_statics_i *iface, TrustLevel *level);
static HRESULT WINAPI json_statics_parse(json_object_statics_i *iface, HSTRING input, json_object_i **out);
static HRESULT WINAPI json_statics_try_parse(json_object_statics_i *iface, HSTRING input, json_object_i **out, boolean *success);

static const IActivationFactoryVtbl json_factory_table = {
	json_factory_query, json_factory_addref, json_factory_release, json_factory_iids,
	json_factory_name, json_factory_trust, json_factory_activate
};
static const json_object_statics_vtbl json_statics_table = {
	json_statics_query, json_statics_addref, json_statics_release, json_statics_iids,
	json_statics_name, json_statics_trust, json_statics_parse, json_statics_try_parse
};
static struct json_factory json_factory = {
	{&json_factory_table}, {&json_statics_table}, 1
};

static HRESULT json_create_object(HSTRING input, json_object_i **out)
{
	struct json_document *document = NULL;
	struct json_instance *instance;
	HRESULT result;
	if (!out) return E_POINTER;
	*out = NULL;
	result = json_document_parse(input, &document);
	if (FAILED(result)) return result;
	instance = json_instance_create(document, document->root);
	json_document_release(document);
	if (!instance) return E_OUTOFMEMORY;
	*out = &instance->object;
	return S_OK;
}

static HRESULT WINAPI json_statics_parse(json_object_statics_i *iface, HSTRING input, json_object_i **out)
{ (void)iface; return json_create_object(input, out); }
static HRESULT WINAPI json_statics_try_parse(json_object_statics_i *iface, HSTRING input, json_object_i **out, boolean *success)
{
	HRESULT result;
	if (!out || !success) return E_POINTER;
	*out = NULL; *success = FALSE;
	result = json_create_object(input, out);
	if (result == E_INVALIDARG) return S_OK;
	if (SUCCEEDED(result)) *success = TRUE;
	return result;
}

static struct json_factory *json_factory_owner_from_activation(IActivationFactory *iface)
{ return CONTAINING_RECORD(iface, struct json_factory, activation); }
static struct json_factory *json_factory_owner_from_statics(json_object_statics_i *iface)
{ return CONTAINING_RECORD(iface, struct json_factory, statics); }
static HRESULT json_factory_query_owner(struct json_factory *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) ||
		IsEqualIID(iid, &IID_IActivationFactory)) *out = &self->activation;
	else if (IsEqualIID(iid, &IID_IJsonObjectStatics)) *out = &self->statics;
	else return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static HRESULT WINAPI json_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{ return json_factory_query_owner(json_factory_owner_from_activation(iface), iid, out); }
static HRESULT WINAPI json_statics_query(json_object_statics_i *iface, REFIID iid, void **out)
{ return json_factory_query_owner(json_factory_owner_from_statics(iface), iid, out); }
static ULONG WINAPI json_factory_addref(IActivationFactory *iface)
{ return (ULONG)InterlockedIncrement(&json_factory_owner_from_activation(iface)->refs); }
static ULONG WINAPI json_factory_release(IActivationFactory *iface)
{ LONG refs = InterlockedDecrement(&json_factory_owner_from_activation(iface)->refs); if (!refs) InterlockedIncrement(&json_factory_owner_from_activation(iface)->refs); return (ULONG)refs; }
static ULONG WINAPI json_statics_addref(json_object_statics_i *iface)
{ return (ULONG)InterlockedIncrement(&json_factory_owner_from_statics(iface)->refs); }
static ULONG WINAPI json_statics_release(json_object_statics_i *iface)
{ LONG refs = InterlockedDecrement(&json_factory_owner_from_statics(iface)->refs); if (!refs) InterlockedIncrement(&json_factory_owner_from_statics(iface)->refs); return (ULONG)refs; }
static HRESULT WINAPI json_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_statics_iids(json_object_statics_i *iface, ULONG *count, IID **iids)
{ (void)iface; return json_empty_iids(count, iids); }
static HRESULT WINAPI json_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(json_object_class_name, ARRAYSIZE(json_object_class_name) - 1, name); }
static HRESULT WINAPI json_statics_name(json_object_statics_i *iface, HSTRING *name)
{ (void)iface; return json_factory_name(&json_factory.activation, name); }
static HRESULT WINAPI json_factory_trust(IActivationFactory *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_statics_trust(json_object_statics_i *iface, TrustLevel *level)
{ (void)iface; return json_inspectable_trust(level); }
static HRESULT WINAPI json_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	HSTRING empty = NULL;
	json_object_i *object = NULL;
	HRESULT result;
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	result = WindowsCreateString(L"{}", 2, &empty);
	if (SUCCEEDED(result)) result = json_create_object(empty, &object);
	if (empty) WindowsDeleteString(empty);
	if (SUCCEEDED(result)) *out = (IInspectable *)object;
	return result;
}

HRESULT raven_json_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text = WindowsGetStringRawBuffer(name, &length);
	if (!out) return E_POINTER;
	*out = NULL;
	if (!text || length != ARRAYSIZE(json_object_class_name) - 1 ||
		CompareStringOrdinal(text, (int)length, json_object_class_name, (int)length, FALSE) != CSTR_EQUAL)
		return CLASS_E_CLASSNOTAVAILABLE;
	json_factory_addref(&json_factory.activation);
	*out = &json_factory.activation;
	return S_OK;
}


