/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
/* Raven XAML component: the first control classes of the element tree.
 *
 * Grid, TextBlock and Button are the controls the XAML engine builds its pages from. Grid owns its children through IPanel, whose
 * Children is an IVector<UIElement>, and its row and column definitions through IGrid, whose RowDefinitions and ColumnDefinitions
 * are the IVector`1 over RowDefinition and ColumnDefinition; TextBlock stores its text through ITextBlock; Button stores its
 * content through the IContentControl it inherits from ContentControl. The definition classes carry the fixed lengths the grid
 * lays its children into. The interface declarations come from Windows.UI.Xaml.winmd by scripts/generate-winrt-header.py; members
 * the engine does not implement yet answer E_NOTIMPL, and every stub keeps the exact signature of its slot so a call never depends
 * on an argument count the metadata did not give.
 *
 * The collections are the parameterized interface Windows.Foundation.Collections.IVector`1. A parameterized interface has no winmd
 * of its own: its GUID is the SHA-1 of its signature (pinterface({913337e9-11a1-4345-a3a2-4e7f956e222d};...), namespace
 * d57af411-737b-c042-abae-878b1e16adee), and its vtable carries the twelve IVector`1 methods of the generic definition, without
 * the inherited IIterable`1.First.
 *
 * Every element answers IUIElement (the default interface of UIElement, generated into windows_ui_xaml_uielement.h), so the
 * render pass's flat projection makes the three classes hit-testable peers: the routing (xaml_input.c) hit-tests the pointer
 * position against the geometry the pass recorded and delivers the pointer events here, where the handlers the application
 * stored on the element wait. Button additionally answers IButtonBase (generated into windows_ui_xaml_buttonbase.h) and runs
 * the ClickMode.Release behavior of ButtonBase on the events it receives. */
#define INITGUID
#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "xaml_internal.h"
#include <string.h>
#include <windows.ui.composition.h>
#include "events.h"
#include "windows_ui_xaml_elements.h"
#include "windows_ui_xaml_controls.h"
#include "windows_ui_xaml_layout.h"
#include "xaml_element_ui.h"
#include "windows_ui_xaml_buttonbase.h"
#include "xaml_input.h"
#include "xaml_automation.h"
#include "windows_ui_xaml_dictionary.h" /* the boxed string __FIReference_1_HSTRING; mingw precomputes no instantiation */
#include "windows_ui_xaml_style.h" /* the Style interface the BasedOn assignment stores through */
#include "xaml_styles.h"

extern __x_ABI_CWindows_CUI_CXaml_CIUIElement *raven_frame_routed_ui(
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *face);

#define ALLOC(size) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define FREE(block) HeapFree(GetProcessHeap(), 0, (block))

typedef __x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock textblock1;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIPanel panel1;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIGrid grid1;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIButton button1;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl content_control;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinition row_definition1;
typedef __x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinition column_definition1;

/* The default interface of UIElement; the vector stores element interface pointers, which are word-sized references. */
typedef struct __x_ABI_CWindows_CUI_CXaml_CIUIElement ui_element;

/* Parameterized collections over runtime classes use the runtime-class signature (rc(...)), not the default interface's
 * cinterface signature. */
DEFINE_GUID(IID___FIVector_1_UIElement, 0xb4c1e3ac, 0x8768, 0x5b9d, 0xa6, 0x61, 0xf6, 0x33, 0x30, 0xb8, 0x50, 0x7b);
static const IID iid_ui_element_iterable = {0x42e26ae1, 0xd357, 0x57e8, {0xbb,0x48,0xf7,0x5c,0x9f,0xf6,0x9d,0x91}};
static const IID iid_ui_element_iterator = {0x1d1f9d60, 0xd53b, 0x57f7, {0xb1,0x44,0x8f,0x7c,0x48,0x78,0x46,0xe8}};
static const IID iid_ui_element_weak_collection = {0x10341223, 0xe66d, 0x519e, {0xac,0xf8,0x55,0x6b,0xd2,0x44,0xea,0xc3}};
DEFINE_GUID(IID___FIVector_1_RowDefinition, 0x2a17524a, 0x48ef, 0x579b, 0x9e, 0x63, 0xe1, 0xce, 0x52, 0xad, 0xca, 0xe2);
DEFINE_GUID(IID___FIVector_1_ColumnDefinition, 0xcaf7c66c, 0x1ccb, 0x5ada, 0xaf, 0xce, 0xfc, 0x62, 0xd2, 0xdb, 0x2c, 0x66);
/* Windows.UI.Xaml.winmd's ISplitView default interface. */
DEFINE_GUID(IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, 0x97222f31, 0x3844, 0x429e,
	0x93, 0x9c, 0x16, 0x73, 0x15, 0x53, 0x22, 0xa1);
DEFINE_GUID(IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView2, 0x5ea7dc10, 0xcc83, 0x409a,
	0x82, 0xf9, 0x3e, 0x91, 0xd6, 0xd7, 0x08, 0x4f);
DEFINE_GUID(IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView3, 0x0ea12d8d, 0x1171, 0x407b,
	0x96, 0xd3, 0x5e, 0x1b, 0x47, 0x0c, 0x3e, 0xc5);

#include "windows_ui_xaml_control.h"

/* The ControlTemplate surface declarations (root read, kind probe, factory) ride xaml_internal.h. */

static const WCHAR grid_class[] = L"Windows.UI.Xaml.Controls.Grid";
static const WCHAR splitview_class[] = L"Windows.UI.Xaml.Controls.SplitView";
static const WCHAR navigation_view_class[] = L"Microsoft.UI.Xaml.Controls.NavigationView";
static const WCHAR navigation_view_item_separator_class[] = L"Microsoft.UI.Xaml.Controls.NavigationViewItemSeparator";
/* Microsoft.UI.Xaml.winmd: INavigationView, the default interface on NavigationView. */
DEFINE_GUID(iid_navigation_view, 0xb00eb54c, 0x9174, 0x5d84, 0x96, 0x78, 0x56, 0xc9, 0x80, 0x16, 0xe6, 0x89);
/* WinUI's NavigationViewItemSeparator and its item-base faces. */
DEFINE_GUID(iid_navigation_view_item_separator, 0xe3c35630, 0x1d5f, 0x5689, 0xa0, 0xcb, 0x87, 0x94, 0x48, 0x5c, 0xaa, 0xcf);
DEFINE_GUID(iid_navigation_view_item_base, 0x33586494, 0xaf48, 0x513f, 0xbe, 0x4d, 0xf6, 0x45, 0xe8, 0xc8, 0x90, 0x05);
DEFINE_GUID(iid_navigation_view_item_base2, 0xd94ee683, 0xd437, 0x5523, 0x9c, 0x5c, 0x11, 0xd4, 0x80, 0x4e, 0x47, 0x1e);
static const WCHAR textblock_class[] = L"Windows.UI.Xaml.Controls.TextBlock";
static const WCHAR fonticon_class[] = L"Windows.UI.Xaml.Controls.FontIcon";
static const WCHAR flyout_class[] = L"Windows.UI.Xaml.Controls.Flyout";
static const WCHAR menu_flyout_class[] = L"Windows.UI.Xaml.Controls.MenuFlyout";
static const WCHAR menu_flyout_separator_class[] = L"Windows.UI.Xaml.Controls.MenuFlyoutSeparator";
static const WCHAR menu_flyout_subitem_class[] = L"Windows.UI.Xaml.Controls.MenuFlyoutSubItem";
static const WCHAR items_repeater_class[] = L"Microsoft.UI.Xaml.Controls.ItemsRepeater";
static const WCHAR menu_flyout_item_class[] = L"Windows.UI.Xaml.Controls.MenuFlyoutItem";
static const WCHAR toggle_menu_flyout_item_class[] = L"Windows.UI.Xaml.Controls.ToggleMenuFlyoutItem";
/* Windows.Foundation.UniversalApiContract: IMenuFlyoutItem. */
static const IID iid_menu_flyout_item = {0x160775cf, 0xb598, 0x44af, {0xa4,0x88,0xc3,0xce,0x2a,0xf6,0xd3,0xf0}};
/* Windows.Foundation.UniversalApiContract: IMenuFlyoutItem2. */
static const IID iid_menu_flyout_item2 = {0x0ae266eb, 0x028c, 0x4423, {0xa8,0xe3,0x98,0x9f,0xd9,0xdd,0x71,0x26}};
/* Windows.Foundation.UniversalApiContract: IMenuFlyoutItemBase. */
static const IID iid_menu_flyout_item_base = {0xf9b56047, 0x8da6, 0x4730, {0x92,0x08,0x14,0x41,0x25,0xc6,0xb3,0x96}};
static const IID iid_menu_flyout_separator = {0x71fa2b7d, 0x0b51, 0x4950, {0xa1,0xa4,0xbb,0xc4,0x2e,0xac,0x4c,0x12}};
static const IID iid_menu_flyout_subitem = {0xe5386550, 0xfe2c, 0x43e2, {0xa7,0x3f,0x62,0x16,0x8f,0x61,0x99,0x73}};
static const IID iid_menu_flyout_subitem2 = {0xac935626, 0x190a, 0x4de2, {0x8d,0x71,0x7c,0xc4,0x74,0x7d,0xa5,0x80}};
DEFINE_GUID(IID___FIVector_1_MenuFlyoutItemBase, 0xf7f1c37b, 0xb4df, 0x5128, 0xa4,0x76,0xfc,0x83,0x99,0xbc,0x10,0xaf);
/* Windows.Foundation.UniversalApiContract: IMenuFlyoutItem3. */
static const IID iid_menu_flyout_item3 = {0x9727b2e3, 0xb2b6, 0x49dc, {0x8c,0x22,0xe0,0x13,0x8b,0x94,0x15,0x59}};
/* Windows.Foundation.UniversalApiContract: IToggleMenuFlyoutItem and its factory. */
static const IID iid_toggle_menu_flyout_item = {0x49841edd, 0x88e9, 0x4663, {0xa7,0x01,0xcd,0x4f,0xd2,0x5e,0x39,0x8f}};
static const IID iid_toggle_menu_flyout_item_factory = {0xa151966f, 0x3bf7, 0x46b6, {0xb6,0x1c,0x9b,0x2c,0x1b,0xa6,0x88,0x43}};
static const IID iid_menu_flyout = {0xad3210f1, 0x985b, 0x4171, {0xbb, 0xba, 0x67, 0xbc, 0xc7, 0x29, 0x64, 0x9b}};
static const IID iid_flyout = {0x6584ebdf, 0xcbc7, 0x4e19, {0x84, 0x3a, 0xa1, 0x4f, 0x24, 0xa7, 0x93, 0xea}};
static const IID iid_flyout_base = {0x723eea0b, 0xd12e, 0x430d, {0xa9, 0xf0, 0x9b, 0xb3, 0x2b, 0xbf, 0x99, 0x13}};
static const WCHAR autosuggestbox_class[] = L"Windows.UI.Xaml.Controls.AutoSuggestBox";
static const WCHAR listview_class[] = L"Windows.UI.Xaml.Controls.ListView";
static const WCHAR gridview_class[] = L"Windows.UI.Xaml.Controls.GridView";
static const IID iid_listview = {0xf6ce8c6d, 0xfe96, 0x41ad, {0xa6,0x4a,0xc2,0xb8,0x1c,0x4a,0xf7,0xf8}};
static const IID iid_items_control = {0xf4a91dd8, 0xd979, 0x4381, {0x86,0x52,0xbd,0xa0,0x34,0x2a,0x76,0x5e}};
static const IID iid_item_container_mapping = {0x53c9f23a, 0xf25d, 0x446a, {0x99,0xb8,0xc7,0xae,0xb8,0x39,0x05,0x0f}};
static const IID iid_item_container_generator = {0x40765f00, 0x83f0, 0x4d7f, {0xb1,0xb8,0xf1,0x9d,0xe4,0xf1,0xd5,0xda}};
static const IID iid_gridview = {0x026ae934, 0xb67e, 0x4d80, {0x8f,0x72,0x8a,0xa6,0x4b,0x4d,0x82,0x7b}};
static const IID iid_listview_base = {0x3d0813ba, 0x6890, 0x4537, {0xbf,0xe5,0x79,0x6d,0x94,0x58,0xed,0xd6}};
static const IID iid_listview_base2 = {0xd1c2a4f7, 0x78a3, 0x4491, {0x86,0xe0,0x2d,0xde,0xbc,0x00,0x7a,0xc5}};
static const IID iid_ui_element4 = {0x69145cd4, 0x199a, 0x4657, {0x9e,0x57,0xe9,0x9e,0x8f,0x13,0x67,0x12}};
static const IID iid_autosuggestbox = {0x103e9b13, 0x3400, 0x4a16, {0x90,0xb9,0x69,0x12,0xbf,0x06,0x97,0x4f}};
static const IID iid_ui_element7 = {0xcafc4968, 0x6369, 0x4249, {0x80,0xf9,0x3d,0x65,0x63,0x19,0xe8,0x11}};
static const WCHAR run_class[] = L"Windows.UI.Xaml.Documents.Run";
static const WCHAR hyperlink_class[] = L"Windows.UI.Xaml.Documents.Hyperlink";
static const WCHAR combobox_class[] = L"Windows.UI.Xaml.Controls.ComboBox";
static const WCHAR button_class[] = L"Windows.UI.Xaml.Controls.Button";
static const WCHAR content_control_class[] = L"Windows.UI.Xaml.Controls.ContentControl";
static const WCHAR media_player_element_class[] = L"Windows.UI.Xaml.Controls.MediaPlayerElement";
static const WCHAR media_source_class[] = L"Windows.Media.Core.MediaSource";
static const WCHAR row_definition_class[] = L"Windows.UI.Xaml.Controls.RowDefinition";
static const WCHAR column_definition_class[] = L"Windows.UI.Xaml.Controls.ColumnDefinition";
static const WCHAR vector_class_name[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.UIElement>";
static const WCHAR theme_shadow_receivers_class[] = L"Windows.UI.Xaml.UIElementWeakCollection";
static const WCHAR row_vector_class_name[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Controls.RowDefinition>";
static const WCHAR column_vector_class_name[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Controls.ColumnDefinition>";
static const WCHAR menu_flyout_subitem_vector_class_name[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Controls.MenuFlyoutItemBase>";

/* The real IButtonFactory ABI (Windows.Foundation.UniversalApiContract.winmd, uuid 80A13C19-843A-451C-8CF5-44C701B0E216,
 * resolved through the SDK metadata's CustomAttribute blob on the IButtonFactory TypeDef): the factory face the .NET
 * Native projection of `new Button()` drives, the same composable CreateInstance(outer, inner, instance) shape the
 * IControlFactory face above xaml_controls.c serves — composable classes have no default constructor in the ABI. */
typedef struct __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactory button_factory_create_i;
typedef struct __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactoryVtbl button_factory_create_vtbl;
struct __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactoryVtbl {
	BEGIN_INTERFACE
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(button_factory_create_i *This, REFIID riid, void **object);
	ULONG (STDMETHODCALLTYPE *AddRef)(button_factory_create_i *This);
	ULONG (STDMETHODCALLTYPE *Release)(button_factory_create_i *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(button_factory_create_i *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(button_factory_create_i *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(button_factory_create_i *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(button_factory_create_i *This, uint64_t outer, uint64_t inner, uint64_t instance);
	END_INTERFACE
};
interface __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactory { CONST_VTBL button_factory_create_vtbl *lpVtbl; };
DEFINE_GUID(IID___x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactory, 0x80a13c19, 0x843a, 0x451c, 0x8c, 0xf5, 0x44, 0xc7,
	0x01, 0xb0, 0xe2, 0x16);
/* Windows.UI.Xaml.Controls.IContentControlFactory, the composable constructor face used by `new ContentControl()`. */
typedef struct content_control_factory_create_i content_control_factory_create_i;
typedef struct content_control_factory_create_vtbl {
	BEGIN_INTERFACE
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(content_control_factory_create_i *This, REFIID riid, void **object);
	ULONG (STDMETHODCALLTYPE *AddRef)(content_control_factory_create_i *This);
	ULONG (STDMETHODCALLTYPE *Release)(content_control_factory_create_i *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(content_control_factory_create_i *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(content_control_factory_create_i *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(content_control_factory_create_i *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(content_control_factory_create_i *This, uint64_t outer, uint64_t inner, uint64_t instance);
	END_INTERFACE
} content_control_factory_create_vtbl;
struct content_control_factory_create_i { CONST_VTBL content_control_factory_create_vtbl *lpVtbl; };
DEFINE_GUID(IID_IContentControlFactory, 0xab017b19, 0x196e, 0x4ed5, 0xa2, 0x7f, 0x55, 0xc5, 0x8f, 0xb1, 0x67, 0x3f);

static HRESULT inspectable_iids(ULONG *count, IID **iids)
{
	if (!count || !iids)
		return E_POINTER;
	*count = 0;
	*iids = NULL;
	return S_OK;
}

/* The element-family GetIids the .NET Native projection's castclass consumes: SharedLibrary decides a managed
 * cast of a projected object from the object's IInspectable::GetIids list (the suppress_transition round pinned
 * the walk; docs/uwp-xaml.md), so an empty list turns every cast into InvalidCastException even when QueryInterface
 * would answer. The list stays honest — an object lists exactly the faces its own QueryInterface grants, probed
 * here against the element-family candidates — so the cast verdict and a later member call through the cast face
 * can never disagree. The candidates are the IIDs the engine's element classes actually serve (the offline decode
 * of Shapr3D.dll's Button EEType 0x66938 shows the app's cast targets inside this set: IFrameworkElement itself —
 * EETypeRva 0x1afa0, name hash 0xea8ccd28 verified against the recovered ComputeNameHashCode — plus FE2/3/4/6). */
extern const IID IID_frame_framework;   /* a391d09b-4a99-4b7c-9d8d-6fa5d01f6fbf, Windows.UI.Xaml.IFrameworkElement (xaml_controls.c) */
extern const IID IID_frame_theme;       /* 792a5d91-62a1-40bf-a0ce-f9c131fcb7a7, IFrameworkElement6 (xaml_controls.c) */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2;   /* f19104be-422a-4904-a52f-ee72010429e5 (xaml_controls.c) */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3;   /* c81c2720-5c52-4bbe-a199-2b1e34f00f70 (xaml_controls.c) */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4;   /* 6b765bb3-fba3-4404-bdee-1a45d1ca5f21 (xaml_controls.c) */
extern const IID IID_frame_framework; /* Windows.UI.Xaml.IFrameworkElement */
/* Windows.UI.Xaml.Controls.Primitives.ISelector, inherited by ComboBox. */
static const IID iid_selector = {0xe30eb3a5, 0xb36b, 0x42dc, {0x85,0x27,0xcd,0x25,0x13,0x6c,0x08,0x3c}};
static const IID *const element_family_iids[] = {
	&IID__x_ABI_CWindows_CUI_CXaml_CIUIElement,
	&IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker,
	&IID_frame_framework,
	&IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2,
	&IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3,
	&IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4,
	&IID_frame_theme,
	/* Routed-event delegates receive the UIElement face, but the managed app casts its sender back to
	 * Frame. Include the concrete Frame faces in that same face's IInspectable::GetIids list so the
	 * .NET Native projection can see the implemented casts before it calls QueryInterface. */
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIFrame,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIFrame2,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIFrame3,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIFrame4,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIFrame5,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid,
	/* List controls share the same element family, but their typed projection faces must also be
	 * advertised here: the .NET Native cast from RecentsTab.ProjectsGridView consults GetIids
	 * before it tries QueryInterface for GridView/ListView. */
	&iid_gridview,
	&iid_listview,
	&iid_items_control,
	&iid_item_container_mapping,
	&iid_item_container_generator,
	&iid_listview_base,
	&iid_listview_base2,
	&iid_ui_element4,
	&iid_ui_element7,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
	/* MenuFlyoutItem is projected from the same backing element family. Include every
	 * interface served by textblock_query so managed castclass checks see the actual
	 * item interfaces in IInspectable::GetIids before trying QueryInterface. */
	&iid_menu_flyout_item,
	&iid_menu_flyout_item2,
	&iid_menu_flyout_item_base,
	&iid_menu_flyout_separator,
	&iid_menu_flyout_subitem,
	&iid_menu_flyout_subitem2,
	&iid_menu_flyout_item3,
	&iid_menu_flyout,
	&iid_flyout,
	&iid_flyout_base,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
	&iid_selector,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase,
	&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl,
	&IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl,
	&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView,
	&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView2,
	&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView3,
};

static HRESULT element_honest_iids(HRESULT (*query)(void *, REFIID, void **), void *owner, ULONG *count, IID **iids)
{
	if (!count || !iids)
		return E_POINTER;
	*count = 0;
	*iids = NULL;
	const ULONG cap = sizeof element_family_iids / sizeof element_family_iids[0];
	/* IInspectable::GetIids returns a CoTaskMem-owned array. */
	IID *list = (IID *)CoTaskMemAlloc(cap * sizeof *list);
	if (!list)
		return E_OUTOFMEMORY;
	ULONG found = 0;
	for (ULONG index = 0; index < cap; ++index) {
		void *face = NULL;
		if (query(owner, element_family_iids[index], &face) == S_OK && face) {
			list[found++] = *element_family_iids[index];
			IUnknown_Release((IUnknown *)face);
		}
	}
	if (!found) {
		CoTaskMemFree(list);
		return S_OK;
	}
	*count = found;
	*iids = list;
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


#define STUB1(iface, name) static HRESULT WINAPI name(iface *This, uint64_t a1) \
	{ (void)This; if (a1) *(void **)(uintptr_t)a1 = NULL; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
#define STUB1_SET(iface, name) static HRESULT WINAPI name(iface *This, uint64_t a1) \
	{ (void)This; (void)a1; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
#define STUB2(iface, name) static HRESULT WINAPI name(iface *This, uint64_t a1, uint64_t a2) \
	{ (void)This; (void)a1; (void)a2; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }

/* The UIElement part every element class answers: the pointer events the routing delivers, the hit-test visibility, and the
 * owner plumbing, since the refcount and the identity live on the owning element and every part of it must answer as one COM
 * object. One stored handler list per pointer event; the tokens revoke exactly what add handed out, following the event
 * pattern of the CoreWindow's own events (events.c). The class name is the runtime class of the owner: a grid answers IUIElement
 * as Windows.UI.Xaml.Controls.Grid, the way a real projection reports the object rather than the interface. */

static HRESULT WINAPI ui_query(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, REFIID iid, void **out)
{
	struct element_ui *self = (struct element_ui *)This;
	HRESULT hr = self->owner_query(self->owner, iid, out);
	if (FAILED(hr)) {
		char note[192];
		wsprintfA(note, "raven-xaml: IUIElement QueryInterface class=%s iid=%08lx hr=0x%08lx out=%p\n",
			self->class_name ? "set" : "unset", (unsigned long)iid->Data1, (unsigned long)hr, out ? *out : NULL);
		raven_trace_note(note);
	}
	return hr;
}
static ULONG WINAPI ui_addref(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This)
{
	struct element_ui *self = (struct element_ui *)This;
	return self->owner_addref(self->owner);
}
static ULONG WINAPI ui_release(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This)
{
	struct element_ui *self = (struct element_ui *)This;
	return self->owner_release(self->owner);
}
static HRESULT WINAPI ui_iids(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, ULONG *count, IID **iids)
{
	struct element_ui *self = (struct element_ui *)This;
	return element_honest_iids(self->owner_query, self->owner, count, iids);
}
static HRESULT WINAPI ui_name(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, HSTRING *name)
{
	const WCHAR *text = ((struct element_ui *)This)->class_name;
	if (!name)
		return E_POINTER;
	raven_trace_note("raven-xaml: IUIElement GetRuntimeClassName\n");
	return WindowsCreateString(text, (UINT32)lstrlenW(text), name);
}
static HRESULT WINAPI ui_trust(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

/* The slots the engine does not implement answer E_NOTIMPL with the exact signature the generated header declares, so a call
 * never depends on an argument count the metadata did not give; getters clear their out parameter first. */
static HRESULT WINAPI ui_stub0(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This)
{
	(void)This;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
static HRESULT WINAPI ui_stub1(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t a1)
{
	(void)This;
	if (a1)
		*(void **)(uintptr_t)a1 = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
static HRESULT WINAPI ui_stub1_set(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t a1)
{
	(void)This;
	(void)a1;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
static HRESULT WINAPI ui_stub2(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t a1, uint64_t a2)
{
	(void)This;
	(void)a1;
	(void)a2;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
static HRESULT WINAPI __attribute__((unused)) ui_stub3(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t a1, uint64_t a2, uint64_t a3)
{
	(void)This;
	(void)a1;
	(void)a2;
	(void)a3;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

#define UI_POINTER_ADDREMOVE(NAME, KIND) \
	static HRESULT WINAPI ui_add_##NAME(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t handler, uint64_t token) \
	{ \
		return raven_event_add(&((struct element_ui *)This)->events[KIND], (IUnknown *)(uintptr_t)handler, \
			(EventRegistrationToken *)(uintptr_t)token); \
	} \
	static HRESULT WINAPI ui_remove_##NAME(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t token) \
	{ \
		EventRegistrationToken value; \
		value.value = (INT64)token; \
		return raven_event_remove(&((struct element_ui *)This)->events[KIND], value); \
	}

UI_POINTER_ADDREMOVE(pointer_pressed, RAVEN_ELEMENT_POINTER_PRESSED)
UI_POINTER_ADDREMOVE(pointer_moved, RAVEN_ELEMENT_POINTER_MOVED)
UI_POINTER_ADDREMOVE(pointer_released, RAVEN_ELEMENT_POINTER_RELEASED)
UI_POINTER_ADDREMOVE(pointer_entered, RAVEN_ELEMENT_POINTER_ENTERED)
UI_POINTER_ADDREMOVE(pointer_exited, RAVEN_ELEMENT_POINTER_EXITED)
UI_POINTER_ADDREMOVE(pointer_capture_lost, RAVEN_ELEMENT_POINTER_CAPTURE_LOST)
UI_POINTER_ADDREMOVE(pointer_wheel_changed, RAVEN_ELEMENT_POINTER_WHEEL)
UI_POINTER_ADDREMOVE(tapped, RAVEN_ELEMENT_TAPPED)

static HRESULT WINAPI ui_get_hit_test_visible(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(boolean *)(uintptr_t)out = ((struct element_ui *)This)->hit_test_visible;
	return S_OK;
}
static HRESULT WINAPI ui_put_hit_test_visible(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t value)
{
	((struct element_ui *)This)->hit_test_visible = !!value;
	return S_OK;
}
static HRESULT WINAPI ui_get_visibility(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t out)
{
	if (!out) return E_POINTER;
	*(INT32 *)(uintptr_t)out = ((struct element_ui *)This)->visibility;
	return S_OK;
}
static HRESULT WINAPI ui_put_visibility(__x_ABI_CWindows_CUI_CXaml_CIUIElement *This, uint64_t value)
{
	((struct element_ui *)This)->visibility = (INT32)value;
	return S_OK;
}

struct routed_registration { struct routed_registration *next; IUnknown *identity; EventRegistrationToken token; int kind; };
static int routed_pointer_kind(IInspectable *event);
/* shortcut: handledEventsToo and keyboard delivery need routed Handled state and keyboard focus. */
static HRESULT WINAPI ui_add_handler(ui_element *iface, IInspectable *event, IUnknown *handler, boolean handled_events_too)
{
 struct element_ui *self = (struct element_ui *)iface;
 if (!event || !handler) return E_POINTER;
 int kind = routed_pointer_kind(event);
 if (kind < 0) return E_NOTIMPL;
 struct routed_registration *entry = ALLOC(sizeof *entry);
 if (!entry) return E_OUTOFMEMORY;
  IUnknown *typed_handler = NULL;
  HRESULT hr = IUnknown_QueryInterface(handler, &IID_IUnknown, (void **)&entry->identity);
  char note[160];
  wsprintfA(note, "raven-xaml: AddHandler pointer kind=%d handler=%p identity-hr=0x%08lx\n", kind, handler, (unsigned long)hr);
  raven_trace_note(note);
  ULONG iid_count = 0;
  IID *iids = NULL;
  HRESULT iid_hr = ((IInspectable *)handler)->lpVtbl->GetIids((IInspectable *)handler, &iid_count, &iids);
  wsprintfA(note, "raven-xaml: AddHandler handler GetIids hr=0x%08lx count=%u", (unsigned long)iid_hr, (unsigned)iid_count);
  raven_trace_note(note);
  if (SUCCEEDED(iid_hr)) {
   for (ULONG i = 0; i < iid_count; ++i) {
    wsprintfA(note, "raven-xaml: AddHandler iid[%u]=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
     (unsigned)i, (unsigned long)iids[i].Data1, iids[i].Data2, iids[i].Data3,
     iids[i].Data4[0], iids[i].Data4[1], iids[i].Data4[2], iids[i].Data4[3],
     iids[i].Data4[4], iids[i].Data4[5], iids[i].Data4[6], iids[i].Data4[7]);
    raven_trace_note(note);
    /* .NET Native exposes these multicast delegates as ICustomPropertyProvider,
     * a signature-specific delegate interface, and IPropertyValue. The object
     * pointer passed as Object is not the callable delegate face; find the
     * signature-specific interface advertised by GetIids and store that face. */
    if (iids[i].Data1 == 0x7c925755 || iids[i].Data1 == 0x4bd682dd)
     continue;
    hr = IUnknown_QueryInterface(handler, &iids[i], (void **)&typed_handler);
    wsprintfA(note, "raven-xaml: AddHandler delegate face iid[%u] hr=0x%08lx", (unsigned)i, (unsigned long)hr);
    raven_trace_note(note);
    if (SUCCEEDED(hr)) break;
   }
  }
  if (iids) CoTaskMemFree(iids);
  if (!typed_handler) hr = raven_event_add(&self->events[kind], handler, &entry->token);
  else hr = raven_event_add(&self->events[kind], typed_handler, &entry->token);
  if (typed_handler) IUnknown_Release(typed_handler);
  if (FAILED(hr)) { if (entry->identity) IUnknown_Release(entry->identity); FREE(entry); return hr; }
 entry->kind = kind; entry->next = self->routed_handlers; self->routed_handlers = entry;
 (void)handled_events_too; return S_OK;
}
static HRESULT WINAPI ui_remove_handler(ui_element *iface, IInspectable *event, IUnknown *handler)
{
 struct element_ui *self = (struct element_ui *)iface;
 if (!event || !handler) return E_POINTER;
 int kind = routed_pointer_kind(event);
 if (kind < 0) return E_NOTIMPL;
 IUnknown *identity = NULL; HRESULT hr = IUnknown_QueryInterface(handler, &IID_IUnknown, (void **)&identity);
 if (FAILED(hr)) return hr;
 struct routed_registration **at = &self->routed_handlers;
 while (*at && ((*at)->kind != kind || (*at)->identity != identity)) at = &(*at)->next;
 if (*at) { struct routed_registration *entry = *at; *at = entry->next; raven_event_remove(&self->events[kind], entry->token); IUnknown_Release(entry->identity); FREE(entry); }
 IUnknown_Release(identity); return S_OK;
}

/* The vtable follows the generated windows_ui_xaml_uielement.h slot for slot: IUIElement declares 96 methods after the
 * IInspectable ones, and every unimplemented slot carries the E_NOTIMPL stub of its arity. */
static const __x_ABI_CWindows_CUI_CXaml_CIUIElementVtbl uielement_table = {
	.QueryInterface = ui_query,
	.AddRef = ui_addref,
	.Release = ui_release,
	.GetIids = ui_iids,
	.GetRuntimeClassName = ui_name,
	.GetTrustLevel = ui_trust,
	.get_DesiredSize = ui_stub1,
	.get_AllowDrop = ui_stub1,
	.put_AllowDrop = ui_stub1_set,
	.get_Opacity = ui_stub1,
	.put_Opacity = ui_stub1_set,
	.get_Clip = ui_stub1,
	.put_Clip = ui_stub1_set,
	.get_RenderTransform = ui_stub1,
	.put_RenderTransform = ui_stub1_set,
	.get_Projection = ui_stub1,
	.put_Projection = ui_stub1_set,
	.get_RenderTransformOrigin = ui_stub1,
	.put_RenderTransformOrigin = ui_stub1_set,
	.get_IsHitTestVisible = ui_get_hit_test_visible,
	.put_IsHitTestVisible = ui_put_hit_test_visible,
	.get_Visibility = ui_get_visibility,
	.put_Visibility = ui_put_visibility,
	.get_RenderSize = ui_stub1,
	.get_UseLayoutRounding = ui_stub1,
	.put_UseLayoutRounding = ui_stub1_set,
	.get_Transitions = ui_stub1,
	.put_Transitions = ui_stub1_set,
	.get_CacheMode = ui_stub1,
	.put_CacheMode = ui_stub1_set,
	.get_IsTapEnabled = ui_stub1,
	.put_IsTapEnabled = ui_stub1_set,
	.get_IsDoubleTapEnabled = ui_stub1,
	.put_IsDoubleTapEnabled = ui_stub1_set,
	.get_IsRightTapEnabled = ui_stub1,
	.put_IsRightTapEnabled = ui_stub1_set,
	.get_IsHoldingEnabled = ui_stub1,
	.put_IsHoldingEnabled = ui_stub1_set,
	.get_ManipulationMode = ui_stub1,
	.put_ManipulationMode = ui_stub1_set,
	.get_PointerCaptures = ui_stub1,
	.add_KeyUp = ui_stub2,
	.remove_KeyUp = ui_stub1_set,
	.add_KeyDown = ui_stub2,
	.remove_KeyDown = ui_stub1_set,
	.add_GotFocus = ui_stub2,
	.remove_GotFocus = ui_stub1_set,
	.add_LostFocus = ui_stub2,
	.remove_LostFocus = ui_stub1_set,
	.add_DragEnter = ui_stub2,
	.remove_DragEnter = ui_stub1_set,
	.add_DragLeave = ui_stub2,
	.remove_DragLeave = ui_stub1_set,
	.add_DragOver = ui_stub2,
	.remove_DragOver = ui_stub1_set,
	.add_Drop = ui_stub2,
	.remove_Drop = ui_stub1_set,
	.add_PointerPressed = ui_add_pointer_pressed,
	.remove_PointerPressed = ui_remove_pointer_pressed,
	.add_PointerMoved = ui_add_pointer_moved,
	.remove_PointerMoved = ui_remove_pointer_moved,
	.add_PointerReleased = ui_add_pointer_released,
	.remove_PointerReleased = ui_remove_pointer_released,
	.add_PointerEntered = ui_add_pointer_entered,
	.remove_PointerEntered = ui_remove_pointer_entered,
	.add_PointerExited = ui_add_pointer_exited,
	.remove_PointerExited = ui_remove_pointer_exited,
	.add_PointerCaptureLost = ui_add_pointer_capture_lost,
	.remove_PointerCaptureLost = ui_remove_pointer_capture_lost,
	.add_PointerCanceled = ui_stub2,
	.remove_PointerCanceled = ui_stub1_set,
	.add_PointerWheelChanged = ui_add_pointer_wheel_changed,
	.remove_PointerWheelChanged = ui_remove_pointer_wheel_changed,
	.add_Tapped = ui_add_tapped,
	.remove_Tapped = ui_remove_tapped,
	.add_DoubleTapped = ui_stub2,
	.remove_DoubleTapped = ui_stub1_set,
	.add_Holding = ui_stub2,
	.remove_Holding = ui_stub1_set,
	.add_RightTapped = ui_stub2,
	.remove_RightTapped = ui_stub1_set,
	.add_ManipulationStarting = ui_stub2,
	.remove_ManipulationStarting = ui_stub1_set,
	.add_ManipulationInertiaStarting = ui_stub2,
	.remove_ManipulationInertiaStarting = ui_stub1_set,
	.add_ManipulationStarted = ui_stub2,
	.remove_ManipulationStarted = ui_stub1_set,
	.add_ManipulationDelta = ui_stub2,
	.remove_ManipulationDelta = ui_stub1_set,
	.add_ManipulationCompleted = ui_stub2,
	.remove_ManipulationCompleted = ui_stub1_set,
	.Measure = ui_stub1,
	.Arrange = ui_stub1,
	.CapturePointer = ui_stub2,
	.ReleasePointerCapture = ui_stub1,
	.ReleasePointerCaptures = ui_stub0,
	.AddHandler = ui_add_handler,
	.RemoveHandler = ui_remove_handler,
	.TransformToVisual = ui_stub2,
	.InvalidateMeasure = ui_stub0,
	.InvalidateArrange = ui_stub0,
	.UpdateLayout = ui_stub0,
};

void element_ui_init(struct element_ui *self, void *owner, HRESULT (*owner_query)(void *, REFIID, void **),
	ULONG (*owner_addref)(void *), ULONG (*owner_release)(void *), const WCHAR *class_name)
{
	self->lpVtbl = &uielement_table;
	self->owner = owner;
	self->owner_query = owner_query;
	self->owner_addref = owner_addref;
	self->owner_release = owner_release;
	self->class_name = class_name;
	self->hit_test_visible = TRUE; /* an element is hit-testable unless the application says otherwise */
	for (int event = 0; event < RAVEN_ELEMENT_POINTER_COUNT; ++event)
		InitializeCriticalSection(&self->events[event].lock);
}

void element_ui_release(struct element_ui *self)
{
 while (self->routed_handlers) {
  struct routed_registration *entry = self->routed_handlers; self->routed_handlers = entry->next;
  IUnknown_Release(entry->identity); FREE(entry);
 }
	for (int event = 0; event < RAVEN_ELEMENT_POINTER_COUNT; ++event) {
		raven_event_close(&self->events[event]);
		DeleteCriticalSection(&self->events[event].lock);
	}
}

/* The instance handlers the application stored on the element's IUIElement, each with the element as sender and the
 * CoreWindow's snapshot as the routed arguments. A handler failure is the application's business and never reaches the
 * caller; the routing stays alive whatever it returns. Both the target delivery and the bubbling pass reach the handlers
 * through here. */
static void element_deliver_handlers(struct element_ui *self, __x_ABI_CWindows_CUI_CXaml_CIUIElement *ui,
	enum raven_element_pointer kind, IInspectable *original_source,
	__x_ABI_CWindows_CUI_CCore_CIPointerEventArgs *args)
{
	IUnknown **handlers = NULL;
	ULONG count = 0;
	if (raven_event_snapshot(&self->events[kind], &handlers, &count) == S_OK) {
		char note[192];
		char sender_class[80] = {0};
		if (self->class_name) {
			int length = lstrlenW(self->class_name);
			WideCharToMultiByte(CP_UTF8, 0, self->class_name, length, sender_class, sizeof sender_class - 1, NULL, NULL);
		}
		wsprintfA(note, "raven-xaml: routed handlers begin kind=%u count=%u sender-class=%s\n",
			(unsigned)kind, (unsigned)count, sender_class);
		raven_trace_note(note);
		__x_ABI_CWindows_CUI_CXaml_CInput_CIPointerRoutedEventArgs *routed_args =
			raven_pointer_routed_args_create(args,
				(__x_ABI_CWindows_CUI_CXaml_CIUIElement *)(original_source ? original_source : (IInspectable *)ui));
		__x_ABI_CWindows_CUI_CXaml_CInput_CITappedRoutedEventArgs *tapped_args = NULL;
		if (routed_args && kind == RAVEN_ELEMENT_TAPPED)
			((IInspectable *)routed_args)->lpVtbl->QueryInterface((IInspectable *)routed_args,
				&IID_raven_ITappedRoutedEventArgs, (void **)&tapped_args);
		char trace_contract[8];
		const BOOL trace_routed_contract = GetEnvironmentVariableA("RAVEN_TRACE_ROUTED_ARGS", trace_contract,
			sizeof trace_contract) != 0 && trace_contract[0] && trace_contract[0] != '0';
		for (ULONG index = 0; index < count; ++index) {
			if (routed_args) {
				if (trace_routed_contract) {
					IInspectable *objects[] = {(IInspectable *)ui, (IInspectable *)routed_args};
					const char *labels[] = {"sender", "args"};
					for (unsigned object_index = 0; object_index < ARRAYSIZE(objects); ++object_index) {
						HSTRING runtime_name = NULL;
						ULONG interface_count = 0;
						IID *interfaces = NULL;
						HRESULT name_hr = objects[object_index]->lpVtbl->GetRuntimeClassName(objects[object_index], &runtime_name);
						HRESULT iid_hr = objects[object_index]->lpVtbl->GetIids(objects[object_index], &interface_count, &interfaces);
						UINT32 name_length = 0;
						const WCHAR *name = SUCCEEDED(name_hr) ? WindowsGetStringRawBuffer(runtime_name, &name_length) : NULL;
						char class_name[128] = {0};
						if (name && name_length)
							WideCharToMultiByte(CP_UTF8, 0, name, (int)name_length, class_name, sizeof class_name - 1, NULL, NULL);
						char contract_note[256];
						wsprintfA(contract_note, "raven-xaml: routed contract %s name-hr=0x%08lx class=%s iid-hr=0x%08lx count=%u\n",
							labels[object_index], (unsigned long)name_hr, class_name, (unsigned long)iid_hr,
							(unsigned)interface_count);
						raven_trace_note(contract_note);
						if (interfaces) CoTaskMemFree(interfaces);
						if (runtime_name) WindowsDeleteString(runtime_name);
					}
				}
				wsprintfA(note, "raven-xaml: routed handler invoke index=%u sender-class=%s handler=%p invoke=%p\n",
					(unsigned)index, sender_class, handlers[index], (*((void ***)handlers[index]))[3]);
				raven_trace_note(note);
				/* The managed delegate path over-releases routed args while unwinding. Protect the
				 * router's creation lease until Invoke returns; this keeps the object alive without
				 * guessing from AddRef return values. The callback can also navigate away and release
				 * the sender, so pass it independently held references and never inspect it afterward. */
				/* A Frame's public element face delegates lifetime to its managed outer. Use the
				 * Frame-owned routed face for callbacks so navigation cannot invalidate the face
				 * the router is still unwinding. The routed face is embedded in the frame and is
				 * borrowed for this synchronous dispatch; its AddRef path forwards through the
				 * managed outer, which may already be tearing down during pointer routing. */
				__x_ABI_CWindows_CUI_CXaml_CIUIElement *sender = ui;
				BOOL sender_is_frame_face = FALSE;
				if (self->class_name && lstrcmpW(self->class_name, L"Windows.UI.Xaml.Controls.Frame") == 0) {
					sender = raven_frame_routed_ui(ui);
					sender_is_frame_face = sender != NULL;
					wsprintfA(note, "raven-xaml: frame routed sender public=%p stable=%p\n", ui, sender);
					raven_trace_note(note);
					if (!sender)
						continue;
				}
				raven_pointer_routed_args_begin_invoke(routed_args);
				if (!sender_is_frame_face)
					sender->lpVtbl->AddRef(sender);
				HRESULT hr;
				if (kind == RAVEN_ELEMENT_TAPPED) {
					raven_tapped_handler_vtbl *handler = (raven_tapped_handler_vtbl *)handlers[index];
					hr = tapped_args ? handler->Invoke(handlers[index], sender, tapped_args) : E_NOINTERFACE;
				} else {
					__FITypedEventHandler_2_Windows__CUI__CXaml__CUIElement_Windows__CUI__CXaml__CInput__CPointerRoutedEventArgs *handler =
						(void *)handlers[index];
					hr = handler->lpVtbl->Invoke(handler, sender, routed_args);
				}
				wsprintfA(note, "raven-xaml: routed handler returned hr=0x%08lx\n", (unsigned long)hr);
				raven_trace_note(note);
				/* The managed delegate can invalidate the sender while it navigates. Keep the
				 * held reference rather than dispatching a Release through a possibly stale face. */
			}
			IUnknown_Release(handlers[index]);
			raven_trace_note("raven-xaml: routed handler released\n");
		}
		if (routed_args) {
			if (tapped_args)
				((IInspectable *)tapped_args)->lpVtbl->Release((IInspectable *)tapped_args);
			raven_trace_note("raven-xaml: routed args release call begin\n");
			raven_pointer_routed_args_router_release(routed_args);
			raven_trace_note("raven-xaml: routed args released\n");
		}
		FREE(handlers);
		raven_trace_note("raven-xaml: routed handlers end\n");
	}
}

/* A query that answers success with a pointer no live interface can carry means the recorded element was freed and its
 * memory reused; delivering into it would fault. The note names both pointers so the trace shows which recorded hit died
 * (temporary diagnosis of the freed-element delivery the traced Shapr3D launch reached). */
static int element_face_plausible(const void *face)
{
	return (uintptr_t)face > 0x10000 && ((uintptr_t)face & 7) == 0;
}

static void element_face_note(const void *element, const void *face)
{
	char line[130];
	wsprintfA(line, "raven-xaml: element %p answered IUIElement with %p; freed or corrupt, delivery skipped\n",
		element, face);
	raven_trace_note(line);
}

static int element_deliverable(const void *element, void **ui, IInspectable *identity)
{
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *face = NULL;
	if (!element_face_plausible(element))
		goto freed;
	if (FAILED(identity->lpVtbl->QueryInterface(identity, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement, (void **)&face)) || !face)
		return FALSE; /* the page and frame wrappers do not answer IUIElement and receive nothing */
	if (!element_face_plausible(face))
		goto freed;
	*ui = face;
	return TRUE;
freed:
	element_face_note(element, face);
	return FALSE;
}

/* The target delivery: the element's own behavior first (a button tracks IsPressed and raises Click), then the handlers the
 * application stored. */
void raven_xaml_element_pointer(IInspectable *element, enum raven_element_pointer kind,
	__x_ABI_CWindows_CUI_CCore_CIPointerEventArgs *args)
{
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *ui = NULL;
	if (!element || !args || !element_deliverable(element, (void **)&ui, element))
		return;
	struct element_ui *self = (struct element_ui *)ui;
	char note[128];
	char class_text[96] = {0};
	if (self->class_name) {
		int length = lstrlenW(self->class_name);
		WideCharToMultiByte(CP_UTF8, 0, self->class_name, length, class_text, sizeof class_text - 1, NULL, NULL);
	}
	wsprintfA(note, "raven-xaml: pointer target=%p kind=%u behavior=%p class=%s\n", element, (unsigned)kind, self->behavior, class_text);
	raven_trace_note(note);
	if (self->behavior) {
		raven_trace_note("raven-xaml: element behavior begin\n");
		self->behavior(self->owner, element, kind, args);
		raven_trace_note("raven-xaml: element behavior end\n");
	}
	element_deliver_handlers(self, ui, kind, element, args);
	raven_trace_note("raven-xaml: pointer delivery handlers complete\n");
	ui->lpVtbl->Release(ui);
}

/* The bubbling pass the routing reaches for every element above the target: the instance handlers only, never the element's
 * own behavior — the behavior belongs to the event's target alone, so a button under another button's press must not click
 * twice. Elements that do not answer IUIElement (the page and frame wrappers) receive nothing. */
void raven_xaml_element_bubble(IInspectable *element, enum raven_element_pointer kind,
	IInspectable *original_source, __x_ABI_CWindows_CUI_CCore_CIPointerEventArgs *args)
{
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *ui = NULL;
	if (!element || !args || !element_deliverable(element, (void **)&ui, element))
		return;
	element_deliver_handlers((struct element_ui *)ui, ui, kind, original_source, args);
	ui->lpVtbl->Release(ui);
}

static int same_text(const WCHAR *text, UINT32 length, const WCHAR *name)
{
	return text && CompareStringOrdinal(text, (int)length, name, -1, FALSE) == CSTR_EQUAL;
}

static void store_name(HSTRING *slot, const WCHAR *text, UINT32 length)
{
	if (*slot) {
		WindowsDeleteString(*slot);
		*slot = NULL;
	}
	if (text && length)
		WindowsCreateString(text, length, slot);
}

/* The children collection */

struct children_vector;
struct textblock;
struct menu_flyout_part;
struct menu_flyout_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct menu_flyout_part *This, REFIID iid, void **out);
	ULONG (STDMETHODCALLTYPE *AddRef)(struct menu_flyout_part *This);
	ULONG (STDMETHODCALLTYPE *Release)(struct menu_flyout_part *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(struct menu_flyout_part *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(struct menu_flyout_part *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(struct menu_flyout_part *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *get_Items)(struct menu_flyout_part *This, void **items);
	HRESULT (STDMETHODCALLTYPE *get_MenuFlyoutPresenterStyle)(struct menu_flyout_part *This, IInspectable **style);
	HRESULT (STDMETHODCALLTYPE *put_MenuFlyoutPresenterStyle)(struct menu_flyout_part *This, IInspectable *style);
};
struct menu_flyout_part {
	const struct menu_flyout_vtbl *lpVtbl;
	struct textblock *owner;
};
static const struct menu_flyout_vtbl menu_flyout_table;

struct flyout_base_part;
struct flyout_base_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct flyout_base_part *This, REFIID iid, void **out);
	ULONG (STDMETHODCALLTYPE *AddRef)(struct flyout_base_part *This);
	ULONG (STDMETHODCALLTYPE *Release)(struct flyout_base_part *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(struct flyout_base_part *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(struct flyout_base_part *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(struct flyout_base_part *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *get_Placement)(struct flyout_base_part *This, UINT32 *value);
	HRESULT (STDMETHODCALLTYPE *put_Placement)(struct flyout_base_part *This, UINT32 value);
	HRESULT (STDMETHODCALLTYPE *add_Opened)(struct flyout_base_part *This, IUnknown *handler, EventRegistrationToken *token);
	HRESULT (STDMETHODCALLTYPE *remove_Opened)(struct flyout_base_part *This, EventRegistrationToken token);
	HRESULT (STDMETHODCALLTYPE *add_Closed)(struct flyout_base_part *This, IUnknown *handler, EventRegistrationToken *token);
	HRESULT (STDMETHODCALLTYPE *remove_Closed)(struct flyout_base_part *This, EventRegistrationToken token);
	HRESULT (STDMETHODCALLTYPE *add_Opening)(struct flyout_base_part *This, IUnknown *handler, EventRegistrationToken *token);
	HRESULT (STDMETHODCALLTYPE *remove_Opening)(struct flyout_base_part *This, EventRegistrationToken token);
	HRESULT (STDMETHODCALLTYPE *ShowAt)(struct flyout_base_part *This, IInspectable *placement_target);
	HRESULT (STDMETHODCALLTYPE *Hide)(struct flyout_base_part *This);
};
struct flyout_base_part { const struct flyout_base_vtbl *lpVtbl; struct textblock *owner; };
static const struct flyout_base_vtbl flyout_base_table;

/* Flyout's default interface is distinct from its FlyoutBase interface. The generated
 * DashboardPage connector casts SyncMenuFlyout through IFlyout before storing the
 * named field, so the lightweight placeholder must expose that face as well. */
struct flyout_part;
struct flyout_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct flyout_part *This, REFIID iid, void **out);
	ULONG (STDMETHODCALLTYPE *AddRef)(struct flyout_part *This);
	ULONG (STDMETHODCALLTYPE *Release)(struct flyout_part *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(struct flyout_part *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(struct flyout_part *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(struct flyout_part *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *get_Content)(struct flyout_part *This, IInspectable **content);
	HRESULT (STDMETHODCALLTYPE *put_Content)(struct flyout_part *This, IInspectable *content);
	HRESULT (STDMETHODCALLTYPE *get_FlyoutPresenterStyle)(struct flyout_part *This, IInspectable **style);
	HRESULT (STDMETHODCALLTYPE *put_FlyoutPresenterStyle)(struct flyout_part *This, IInspectable *style);
};
struct flyout_part { const struct flyout_vtbl *lpVtbl; struct textblock *owner; };
static const struct flyout_vtbl flyout_table;

struct children_vector_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct children_vector *This, REFIID riid, void **object);
	ULONG (STDMETHODCALLTYPE *AddRef)(struct children_vector *This);
	ULONG (STDMETHODCALLTYPE *Release)(struct children_vector *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(struct children_vector *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(struct children_vector *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(struct children_vector *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *GetAt)(struct children_vector *This, UINT32 index, ui_element **value);
	HRESULT (STDMETHODCALLTYPE *get_Size)(struct children_vector *This, UINT32 *value);
	HRESULT (STDMETHODCALLTYPE *GetView)(struct children_vector *This, void **value);
	HRESULT (STDMETHODCALLTYPE *IndexOf)(struct children_vector *This, ui_element *element, UINT32 *index, boolean *value);
	HRESULT (STDMETHODCALLTYPE *SetAt)(struct children_vector *This, UINT32 index, ui_element *value);
	HRESULT (STDMETHODCALLTYPE *InsertAt)(struct children_vector *This, UINT32 index, ui_element *value);
	HRESULT (STDMETHODCALLTYPE *RemoveAt)(struct children_vector *This, UINT32 index);
	HRESULT (STDMETHODCALLTYPE *Append)(struct children_vector *This, ui_element *value);
	HRESULT (STDMETHODCALLTYPE *RemoveAtEnd)(struct children_vector *This);
	HRESULT (STDMETHODCALLTYPE *Clear)(struct children_vector *This);
	HRESULT (STDMETHODCALLTYPE *GetMany)(struct children_vector *This, UINT32 start_index, UINT32 items_size,
		ui_element **items, UINT32 *value);
	HRESULT (STDMETHODCALLTYPE *ReplaceAll)(struct children_vector *This, UINT32 count, ui_element **items);
};

struct children_vector {
	const struct children_vector_vtbl *lpVtbl;
	LONG refs;
	struct raven_weak_source weak;
	struct raven_tracker_part tracker;
	/* The parameterized identity: the QI answers the instantiation's IID and the runtime class name spells its signature. */
	const IID *iid;
	const WCHAR *class_name;
	/* A definitions vector drives the layout pass, so an append re-renders the hosted trees; the children vector renders when
	 * the loader has finished attaching the object, not on each append. */
	BOOL definitions;
	BOOL inline_text;
	struct textblock *inline_owner;
	ui_element **items;
	UINT32 count, capacity;
	/* UIElementWeakCollection is a runtime class with its own empty default interface plus
	 * IVector/IIterable faces. Keep the default interface separate from the vector vtable. */
	struct { const IInspectableVtbl *lpVtbl; struct children_vector *owner; } weak_collection;
	struct { const void *lpVtbl; struct children_vector *owner; } iterable;
};

struct children_iterator;
struct children_iterable_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *First)(IInspectable *, IInspectable **); };
struct children_iterator_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (WINAPI *get_Current)(struct children_iterator *, ui_element **);
	HRESULT (WINAPI *get_HasCurrent)(struct children_iterator *, boolean *);
	HRESULT (WINAPI *MoveNext)(struct children_iterator *, boolean *);
	HRESULT (WINAPI *GetMany)(struct children_iterator *, UINT32, ui_element **, UINT32 *);
};
struct children_iterator {
	const struct children_iterator_vtbl *lpVtbl;
	LONG refs;
	struct children_vector *owner;
	UINT32 index;
};
static const IInspectableVtbl weak_collection_table;
static const struct children_iterable_vtbl children_iterable_table;
static const struct children_iterator_vtbl children_iterator_table;
static struct children_vector *iterable_owner(IInspectable *iface);

static void inline_vector_changed(struct children_vector *vector, ui_element *value);
static HRESULT WINAPI vector_query(struct children_vector *self, REFIID iid, void **out);
static HRESULT WINAPI vector_query_owner(void *owner, REFIID iid, void **out)
{ return vector_query((struct children_vector *)owner, iid, out); }

static HRESULT WINAPI vector_query(struct children_vector *self, REFIID iid, void **out)
{
	char message[128];
	if (self->class_name == theme_shadow_receivers_class) {
		wsprintfA(message, "raven-xaml: ThemeShadow.Receivers.QueryInterface %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x ",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
			iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
	}
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IAgileObject))
		*out = self;
	else if (equal_iid(iid, &IID_IWeakReferenceSource))
		*out = &self->weak;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker))
		*out = &self->tracker;
	else if (self->class_name == theme_shadow_receivers_class && equal_iid(iid, &iid_ui_element_weak_collection))
		*out = &self->weak_collection;
	else if (self->class_name == theme_shadow_receivers_class && equal_iid(iid, &iid_ui_element_iterable))
		*out = &self->iterable;
	else if (!equal_iid(iid, self->iid)) {
		if (self->class_name == theme_shadow_receivers_class) {
			lstrcatA(message, "E_NOINTERFACE\n");
			raven_trace_note(message);
		}
		return E_NOINTERFACE;
	}
	InterlockedIncrement(&self->refs);
	if (!*out) *out = self;
	if (self->class_name == theme_shadow_receivers_class) {
		lstrcatA(message, "S_OK\n");
		raven_trace_note(message);
	}
	return S_OK;
}

static ULONG WINAPI vector_addref(struct children_vector *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG WINAPI vector_release(struct children_vector *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		raven_weak_source_disconnect(&self->weak);
		for (UINT32 index = 0; index < self->count; ++index)
			if (self->items[index])
				((IInspectable *)self->items[index])->lpVtbl->Release((IInspectable *)self->items[index]);
		if (self->items)
			FREE(self->items);
		FREE(self);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI vector_iids(struct children_vector *self, ULONG *count, IID **iids)
{
	const ULONG iid_count = self->class_name == theme_shadow_receivers_class ? 3 : 1;
	if (!count || !iids)
		return E_POINTER;
	*iids = CoTaskMemAlloc(iid_count * sizeof **iids);
	if (!*iids) {
		*count = 0;
		return E_OUTOFMEMORY;
	}
	if (iid_count == 3) {
		(*iids)[0] = iid_ui_element_weak_collection;
		(*iids)[1] = *self->iid;
		(*iids)[2] = iid_ui_element_iterable;
	} else {
		(*iids)[0] = *self->iid;
	}
	*count = iid_count;
	return S_OK;
}

static HRESULT WINAPI vector_name(struct children_vector *self, HSTRING *name)
{
	if (!name)
		return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}

static HRESULT WINAPI vector_trust(struct children_vector *self, TrustLevel *level)
{
	(void)self;
	return inspectable_trust(level);
}

static HRESULT WINAPI vector_get_at(struct children_vector *self, UINT32 index, ui_element **value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.GetAt\n");
	if (!value)
		return E_POINTER;
	*value = NULL;
	if (index >= self->count)
		return E_BOUNDS;
	*value = self->items[index];
	if (*value)
		((IInspectable *)*value)->lpVtbl->AddRef((IInspectable *)*value);
	return S_OK;
}

static HRESULT WINAPI vector_size(struct children_vector *self, UINT32 *value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.Size\n");
	if (!value)
		return E_POINTER;
	*value = self->count;
	return S_OK;
}

static HRESULT WINAPI vector_get_view(struct children_vector *self, void **value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.GetView\n");
	if (value)
		*value = NULL;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_index_of(struct children_vector *self, ui_element *element, UINT32 *index, boolean *value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.IndexOf\n");
	if (!index || !value)
		return E_POINTER;
	*value = FALSE;
	*index = 0;
	/* Collection identity is IUnknown identity: two references to one element can arrive through different interfaces. */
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

static HRESULT WINAPI vector_set_at(struct children_vector *self, UINT32 index, ui_element *value)
{
	(void)self;
	(void)index;
	(void)value;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_insert_at(struct children_vector *self, UINT32 index, ui_element *value)
{
	(void)self;
	(void)index;
	(void)value;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_remove_at(struct children_vector *self, UINT32 index)
{
	(void)self;
	(void)index;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_append(struct children_vector *self, ui_element *value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.Append\n");
	if (!value)
		return E_POINTER;
	if (self->count == self->capacity) {
		const UINT32 capacity = self->capacity ? self->capacity * 2 : 4;
		ui_element **items = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (size_t)capacity * sizeof *items);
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
	((IInspectable *)value)->lpVtbl->AddRef((IInspectable *)value);
	++self->count;
	if (self->inline_text)
		inline_vector_changed(self, value);
	if (self->definitions)
		raven_render_changed();
	return S_OK;
}

static HRESULT WINAPI vector_remove_at_end(struct children_vector *self)
{
	(void)self;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_clear(struct children_vector *self)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.Clear\n");
	for (UINT32 index = 0; index < self->count; ++index)
		if (self->items[index])
			((IInspectable *)self->items[index])->lpVtbl->Release((IInspectable *)self->items[index]);
	self->count = 0;
	if (self->inline_text)
		inline_vector_changed(self, NULL);
	return S_OK;
}

static HRESULT WINAPI vector_get_many(struct children_vector *self, UINT32 start_index, UINT32 items_size,
	ui_element **items, UINT32 *value)
{
	if (self->class_name == theme_shadow_receivers_class) raven_trace_note("raven-xaml: ThemeShadow.Receivers.GetMany\n");
	(void)self;
	(void)start_index;
	(void)items_size;
	(void)items;
	if (value)
		*value = 0;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static HRESULT WINAPI vector_replace_all(struct children_vector *self, UINT32 count, ui_element **items)
{
	(void)self;
	(void)count;
	(void)items;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}

static struct children_vector *weak_collection_owner(IInspectable *iface)
{ return ((typeof(((struct children_vector *)0)->weak_collection) *)iface)->owner; }
static HRESULT WINAPI weak_collection_query(IInspectable *iface, REFIID iid, void **out)
{ return vector_query(weak_collection_owner(iface), iid, out); }
static ULONG WINAPI weak_collection_addref(IInspectable *iface)
{ return vector_addref(weak_collection_owner(iface)); }
static ULONG WINAPI weak_collection_release(IInspectable *iface)
{ return vector_release(weak_collection_owner(iface)); }
static HRESULT WINAPI weak_collection_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return vector_iids(weak_collection_owner(iface), count, iids); }
static HRESULT WINAPI weak_collection_name(IInspectable *iface, HSTRING *name)
{ return vector_name(weak_collection_owner(iface), name); }
static HRESULT WINAPI weak_collection_trust(IInspectable *iface, TrustLevel *level)
{ return vector_trust(weak_collection_owner(iface), level); }
static HRESULT WINAPI children_iterable_first(IInspectable *iface, IInspectable **out)
{
	struct children_iterator *iterator;
	if (!out) return E_POINTER;
	*out = NULL;
	iterator = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *iterator);
	if (!iterator) return E_OUTOFMEMORY;
	iterator->lpVtbl = &children_iterator_table;
	iterator->refs = 1;
	iterator->owner = iterable_owner(iface);
	vector_addref(iterator->owner);
	*out = (IInspectable *)iterator;
	return S_OK;
}
static struct children_vector *iterable_owner(IInspectable *iface)
{ return ((typeof(((struct children_vector *)0)->iterable) *)iface)->owner; }
static HRESULT WINAPI children_iterable_query(IInspectable *iface, REFIID iid, void **out)
{ return vector_query(iterable_owner(iface), iid, out); }
static ULONG WINAPI children_iterable_addref(IInspectable *iface)
{ return vector_addref(iterable_owner(iface)); }
static ULONG WINAPI children_iterable_release(IInspectable *iface)
{ return vector_release(iterable_owner(iface)); }
static HRESULT WINAPI children_iterable_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return vector_iids(iterable_owner(iface), count, iids); }
static HRESULT WINAPI children_iterable_name(IInspectable *iface, HSTRING *name)
{ return vector_name(iterable_owner(iface), name); }
static HRESULT WINAPI children_iterable_trust(IInspectable *iface, TrustLevel *level)
{ return vector_trust(iterable_owner(iface), level); }

static HRESULT WINAPI children_iterator_query(struct children_iterator *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID_IAgileObject) || equal_iid(iid, &iid_ui_element_iterator))
		*out = self;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG WINAPI children_iterator_addref(struct children_iterator *self)
{ return (ULONG)InterlockedIncrement(&self->refs); }
static ULONG WINAPI children_iterator_release(struct children_iterator *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		vector_release(self->owner);
		HeapFree(GetProcessHeap(), 0, self);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI children_iterator_iids(struct children_iterator *self, ULONG *count, IID **iids)
{
	(void)self;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	**iids = iid_ui_element_iterator;
	*count = 1;
	return S_OK;
}
static HRESULT WINAPI children_iterator_name(struct children_iterator *self, HSTRING *name)
{
	static const WCHAR runtime_class[] = L"Windows.Foundation.Collections.IIterator`1<Windows.UI.Xaml.UIElement>";
	(void)self;
	return name ? WindowsCreateString(runtime_class, ARRAYSIZE(runtime_class) - 1, name) : E_POINTER;
}
static HRESULT WINAPI children_iterator_trust(struct children_iterator *self, TrustLevel *level)
{ (void)self; return inspectable_trust(level); }
static HRESULT WINAPI children_iterator_current(struct children_iterator *self, ui_element **value)
{ return vector_get_at(self->owner, self->index, value); }
static HRESULT WINAPI children_iterator_has_current(struct children_iterator *self, boolean *value)
{
	if (!value) return E_POINTER;
	*value = self->index < self->owner->count;
	return S_OK;
}
static HRESULT WINAPI children_iterator_move_next(struct children_iterator *self, boolean *value)
{
	if (!value) return E_POINTER;
	if (self->index < self->owner->count) ++self->index;
	*value = self->index < self->owner->count;
	return S_OK;
}
static HRESULT WINAPI children_iterator_get_many(struct children_iterator *self, UINT32 capacity,
	ui_element **items, UINT32 *actual)
{
	if (!actual || (capacity && !items)) return E_POINTER;
	*actual = 0;
	while (*actual < capacity && self->index < self->owner->count) {
		ui_element *item = self->owner->items[self->index++];
		if (item) ((IInspectable *)item)->lpVtbl->AddRef((IInspectable *)item);
		items[(*actual)++] = item;
	}
	return S_OK;
}
static const IInspectableVtbl weak_collection_table = {
	weak_collection_query, weak_collection_addref, weak_collection_release,
	weak_collection_iids, weak_collection_name, weak_collection_trust
};
static const struct children_iterable_vtbl children_iterable_table = {
	{ children_iterable_query, children_iterable_addref, children_iterable_release,
	  children_iterable_iids, children_iterable_name, children_iterable_trust },
	children_iterable_first
};
static const struct children_iterator_vtbl children_iterator_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))children_iterator_query,
	  (ULONG (WINAPI *)(IInspectable *))children_iterator_addref,
	  (ULONG (WINAPI *)(IInspectable *))children_iterator_release,
	  (HRESULT (WINAPI *)(IInspectable *, ULONG *, IID **))children_iterator_iids,
	  (HRESULT (WINAPI *)(IInspectable *, HSTRING *))children_iterator_name,
	  (HRESULT (WINAPI *)(IInspectable *, TrustLevel *))children_iterator_trust },
	children_iterator_current, children_iterator_has_current, children_iterator_move_next, children_iterator_get_many
};

static const struct children_vector_vtbl vector_table = {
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

static struct children_vector *create_children(const IID *iid, const WCHAR *class_name, BOOL definitions)
{
	struct children_vector *vector = ALLOC(sizeof *vector);
	if (!vector)
		return NULL;
	vector->lpVtbl = &vector_table;
	vector->refs = 1;
	vector->iid = iid;
	vector->class_name = class_name;
	vector->definitions = definitions;
	if (class_name == theme_shadow_receivers_class) {
		vector->weak_collection.lpVtbl = &weak_collection_table;
		vector->weak_collection.owner = vector;
		vector->iterable.lpVtbl = &children_iterable_table;
		vector->iterable.owner = vector;
	}
	raven_weak_source_init(&vector->weak, vector, &vector->refs, vector_query_owner);
	raven_tracker_part_init(&vector->tracker, vector, &vector->refs, vector_query_owner);
	return vector;
}

/* Grid */

struct grid;

struct grid1_part { const __x_ABI_CWindows_CUI_CXaml_CControls_CIGridVtbl *lpVtbl; struct grid *owner; };
struct panel_part { const __x_ABI_CWindows_CUI_CXaml_CControls_CIPanelVtbl *lpVtbl; struct grid *owner; };
struct grid_framework_part { const void *lpVtbl; struct grid *owner; };
struct splitview_part { const void *lpVtbl; struct grid *owner; };
struct splitview2_part { const void *lpVtbl; struct grid *owner; };
struct splitview3_part { const void *lpVtbl; struct grid *owner; };
struct splitview_control_part { const void *lpVtbl; struct grid *owner; };
struct listview_part { const void *lpVtbl; struct grid *owner; };
struct listview_vtbl { IInspectableVtbl inspectable; };
struct items_control_part { const void *lpVtbl; struct grid *owner; };
struct items_control_vtbl { IInspectableVtbl inspectable; void *slots[22]; };
static const struct items_control_vtbl items_control_table;
struct item_container_mapping_part { const void *lpVtbl; struct grid *owner; };
struct item_container_mapping_vtbl { IInspectableVtbl inspectable; void *slots[4]; };
static const struct item_container_mapping_vtbl item_container_mapping_table;
struct item_container_generator_part { const void *lpVtbl; struct grid *owner; };
struct item_container_generator_vtbl { IInspectableVtbl inspectable; void *slots[16]; };
static const struct item_container_generator_vtbl item_container_generator_table;
struct listview_base_part { const void *lpVtbl; struct grid *owner; };
struct listview_base_vtbl { IInspectableVtbl inspectable; void *slots[31]; };
static const struct listview_base_vtbl listview_base_table;
struct listview_base2_part { const void *lpVtbl; struct grid *owner; };
struct listview_base2_vtbl { IInspectableVtbl inspectable; void *slots[11]; };
static const struct listview_base2_vtbl listview_base2_table;
struct grid_selector_part { const void *lpVtbl; struct grid *owner; };
struct grid_selector_vtbl { IInspectableVtbl inspectable; void *slots[12]; };
static const struct grid_selector_vtbl grid_selector_table;
struct ui_element4_part { const void *lpVtbl; struct grid *owner; };
struct ui_element4_vtbl { IInspectableVtbl inspectable; void *slots[20]; };
static const struct ui_element4_vtbl ui_element4_table;
struct grid_ui_element7_part { const void *lpVtbl; struct grid *owner; };
struct grid_ui_element7_vtbl { IInspectableVtbl inspectable; void *slots[10]; };
static const struct grid_ui_element7_vtbl grid_ui_element7_table;

/* What the element presents itself as: the grid's own machinery (children, the scalar sizes, the attached
 * slots, the UIElement face) covers the shape elements the compiled control XBFs declare, so Border,
 * StackPanel and Image build over the same struct — the shapes answer the Panel/UIElement faces and name
 * themselves their own class; only the IGrid face stays the grid's. The Rectangle (the shape class a compiled
 * document declares directly, not a panel) rides the same struct too and answers the IGrid face beside the
 * Panel/UIElement ones, so the attached Grid.Row it is given stores and the layout pass reads it back — the
 * machinery bargain the other shapes already have, extended to the one face its layout needs. */
enum grid_shape { grid_shape_grid, grid_shape_splitview, grid_shape_border, grid_shape_panel, grid_shape_stackpanel, grid_shape_image, grid_shape_media_player, grid_shape_rectangle, grid_shape_ellipse, grid_shape_items_repeater, grid_shape_listview, grid_shape_gridview };

/* MediaPlayerElement is used on the welcome page as a video surface. Raven does not have a playback backend yet, so
 * this element keeps the WinRT control ABI while rendering as an empty image-like visual. */
static const IID iid_media_player_element = {0x3b4ca526, 0x2e25, 0x4598, {0xbc, 0x71, 0xd4, 0x91, 0xf8, 0xe8, 0xde, 0x39}};
static const IID iid_media_player_element_factory = {0x77e525c3, 0xeb17, 0x4b8d, {0x88, 0x9d, 0x1e, 0xa8, 0xab, 0xdb, 0xd4, 0xef}};
static const IID iid_media_player = {0x381a83cb, 0x6fff, 0x499b, {0x8d, 0x64, 0x28, 0x85, 0xdf, 0xc1, 0x24, 0x9e}};
static const IID iid_media_player_source2 = {0x82449b9f, 0x7322, 0x4c0b, {0xb0, 0x3b, 0x3e, 0x69, 0xa4, 0x82, 0x60, 0xc5}};
static const IID iid_media_source = {0xe7bfb599, 0xa09d, 0x4c21, {0xbc, 0xdf, 0x20, 0xaf, 0x4f, 0x86, 0xb3, 0xd9}};
static const IID iid_media_source2 = {0x2eb61048, 0x655f, 0x4c37, {0xb8, 0x13, 0xb4, 0xe4, 0x5d, 0xfa, 0x0a, 0xbe}};
static const IID iid_media_playback_source = {0xef9dc2bc, 0x9317, 0x4696, {0xb0, 0x51, 0x2b, 0xad, 0x64, 0x31, 0x77, 0xb5}};
static const IID iid_media_source_statics = {0xf77d6fa4, 0x4652, 0x410e, {0xb1, 0xd8, 0xe9, 0xa5, 0xe2, 0x45, 0xa4, 0x5c}};
struct media_player_element_part { const IInspectableVtbl *lpVtbl; struct grid *owner; };
struct media_player_element_vtbl { IInspectableVtbl inspectable; void *slots[16]; };
struct fake_media_player;
struct fake_media_player_source2_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *get_Source)(IInspectable *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_Source)(IInspectable *, IInspectable *);
};
struct fake_media_player_source2 { const struct fake_media_player_source2_vtbl *lpVtbl; struct fake_media_player *owner; };
struct fake_media_player { const void *lpVtbl; LONG refs; };
struct fake_media_player_vtbl { IInspectableVtbl inspectable; void *slots[42]; };
struct fake_media_source { const IInspectableVtbl *lpVtbl; LONG refs; };
struct media_source_activation_part { const IActivationFactoryVtbl *lpVtbl; };
struct media_source_statics_part { const IInspectableVtbl *lpVtbl; };
struct media_source_statics_vtbl { IInspectableVtbl inspectable; void *slots[8]; };
struct media_source_factory { struct media_source_activation_part activation; struct media_source_statics_part statics; LONG refs; };
static struct media_source_factory media_source_factory;
static struct fake_media_source fake_media_source_instance;
static struct fake_media_player fake_media_player_instance;
static struct fake_media_player_source2 fake_media_player_source2_instance;
struct media_player_element_factory_part { const IInspectableVtbl *lpVtbl; };
struct media_player_element_factory_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(IInspectable *, IInspectable *, IInspectable **, IInspectable **);
};
static const struct media_player_element_factory_part media_player_element_factory;
static struct grid *create_grid_shape(enum grid_shape shape);

struct element_thickness { double left, top, right, bottom; };

/* A Thickness resource is a value type in XBF, not an activatable XAML object. Keep its four fields in an
 * inspectable marker so the loader can store it in ResourceDictionary and apply it when a resource reference
 * reaches a property. */
struct boxed_xaml_thickness { IInspectable iface; LONG refs; struct element_thickness value; };
static HRESULT WINAPI xaml_thickness_query(IInspectable *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable)) return E_NOINTERFACE;
	*out = iface;
	InterlockedIncrement(&((struct boxed_xaml_thickness *)iface)->refs);
	return S_OK;
}
static ULONG WINAPI xaml_thickness_addref(IInspectable *iface)
{ return (ULONG)InterlockedIncrement(&((struct boxed_xaml_thickness *)iface)->refs); }
static ULONG WINAPI xaml_thickness_release(IInspectable *iface)
{
	struct boxed_xaml_thickness *self = (struct boxed_xaml_thickness *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) HeapFree(GetProcessHeap(), 0, self);
	return (ULONG)refs;
}
static HRESULT WINAPI xaml_thickness_iids(IInspectable *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI xaml_thickness_name(IInspectable *iface, HSTRING *name)
{
	static const WCHAR runtime_class[] = L"Windows.UI.Xaml.Thickness";
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(runtime_class, ARRAYSIZE(runtime_class) - 1, name);
}
static HRESULT WINAPI xaml_thickness_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static const IInspectableVtbl xaml_thickness_vtbl = {
	xaml_thickness_query, xaml_thickness_addref, xaml_thickness_release,
	xaml_thickness_iids, xaml_thickness_name, xaml_thickness_trust
};
HRESULT raven_xaml_thickness_value_create(double left, double top, double right, double bottom, IInspectable **out)
{
	struct boxed_xaml_thickness *value;
	if (!out) return E_POINTER;
	*out = NULL;
	value = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *value);
	if (!value) return E_OUTOFMEMORY;
	value->iface.lpVtbl = &xaml_thickness_vtbl;
	value->refs = 1;
	value->value = (struct element_thickness){left, top, right, bottom};
	*out = &value->iface;
	return S_OK;
}
BOOL raven_xaml_thickness_value_get(IInspectable *value, double *left, double *top, double *right, double *bottom)
{
	if (!value || value->lpVtbl != &xaml_thickness_vtbl) return FALSE;
	const struct element_thickness thickness = ((struct boxed_xaml_thickness *)value)->value;
	if (left) *left = thickness.left;
	if (top) *top = thickness.top;
	if (right) *right = thickness.right;
	if (bottom) *bottom = thickness.bottom;
	return TRUE;
}

struct grid {
	struct grid1_part first;
	struct panel_part panel;
	struct grid_framework_part framework;
	struct splitview_part splitview;
	struct splitview2_part splitview2;
	struct splitview3_part splitview3;
	struct splitview_control_part splitview_control;
	struct listview_part listview;
	struct items_control_part items_control;
	struct item_container_mapping_part item_container_mapping;
	struct item_container_generator_part item_container_generator;
	struct listview_base_part listview_base;
	struct listview_base2_part listview_base2;
	struct grid_selector_part selector;
	struct raven_event_list selector_selection_changed;
	INT32 selected_index;
	IInspectable *selected_item, *selected_value, *synchronized_with_current_item;
	HSTRING selected_value_path;
	struct ui_element4_part ui_element4;
	struct grid_ui_element7_part ui_element7;
	struct raven_event_list listview_container_content_changing;
	struct raven_event_list listview_events[2];
	struct raven_event_list ui_element4_events[5];
	struct raven_event_list ui_element7_events[4];
	BOOL listview_shows_scrolling_placeholders;
	IInspectable *listview_footer, *listview_footer_template, *listview_footer_transitions;
	struct element_ui ui;
	struct raven_tracker_part tracker;
	struct media_player_element_part media_player;
	struct raven_event_list framework_events[4];
	struct raven_event_list splitview_pane_closing;
	struct raven_event_list splitview_pane_closed;
	struct raven_event_list splitview_pane_opening;
	struct raven_event_list splitview_pane_opened;
	IInspectable *splitview_content;
	IInspectable *splitview_pane;
	/* NavigationView is represented by the SplitView surface in this renderer. Its WinUI default
	 * style supplies the ControlTemplate which builds the visible dashboard hierarchy. */
	IInspectable *template_value;
	IInspectable *border_child;
	BOOL splitview_is_pane_open;
	LONG refs;
	HSTRING name;
	HSTRING image_uri;
	IInspectable *image_source;
	BYTE *image_pixels;
	UINT32 image_pixel_width, image_pixel_height, image_pixel_stride;
	const WCHAR *class_name; /* the runtime class the parts name themselves: the grid's own or the shape's */
	unsigned shape; /* enum grid_shape */
	struct children_vector *children, *rows, *columns, *groups;
	BOOL is_loaded;
	COLORREF color;
	BYTE alpha;
	IInspectable *background;
	/* The Rectangle's Shape.Fill rides the brush slot above (the shape's single brush — a rectangle has no
	 * Background); the outline and corner radii the class also carries are stored without rendering yet, the
	 * way the Border stores what it cannot paint. */
	IInspectable *stroke;
	COLORREF stroke_color;
	BYTE stroke_alpha;
	float stroke_thickness;
	float radius_x, radius_y;
	/* The Style the element was given (an owned reference); put_Style applied its setters into the fields above at the
	 * put, so the reference records what was applied rather than overriding the own state at read time. */
	IInspectable *style;
	IInspectable *resources;
	IInspectable *data_context;
	float width, height;
	UINT32 horizontal_alignment, vertical_alignment, orientation;
	float spacing;
	struct element_thickness margin;
	/* The attached Grid.Row and Grid.Column this element was given; children without them lay out at cell (0, 0). The spans
	 * sit beside them in the same order the store selector uses; a child without a span reads back one track. */
	UINT32 row, column;
	UINT32 row_span, column_span;
};

static HRESULT grid_query_any(struct grid *self, REFIID iid, void **out);
static ULONG grid_addref(struct grid *self);
static ULONG grid_release(struct grid *self);

static struct grid *grid_ui_element7_owner(IInspectable *iface)
{ return ((struct grid_ui_element7_part *)iface)->owner; }
static HRESULT WINAPI grid_ui_element7_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(grid_ui_element7_owner(iface), iid, out); }
static ULONG WINAPI grid_ui_element7_addref(IInspectable *iface)
{ return grid_addref(grid_ui_element7_owner(iface)); }
static ULONG WINAPI grid_ui_element7_release(IInspectable *iface)
{ return grid_release(grid_ui_element7_owner(iface)); }
static HRESULT WINAPI grid_ui_element7_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, grid_ui_element7_owner(iface), count, iids); }
static HRESULT WINAPI grid_ui_element7_name(IInspectable *iface, HSTRING *name)
{
	struct grid *self = grid_ui_element7_owner(iface);
	if (!name) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}
static HRESULT WINAPI grid_ui_element7_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI grid_ui_element7_get_keyboard_accelerators(IInspectable *iface, IInspectable **value)
{ (void)iface; if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT WINAPI grid_ui_element7_add_event(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = grid_ui_element7_owner(iface);
	if (!token) return E_POINTER;
	return raven_event_add(&self->ui_element7_events[0], handler, token);
}
static HRESULT WINAPI grid_ui_element7_remove_event(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&grid_ui_element7_owner(iface)->ui_element7_events[0], token); }
static HRESULT WINAPI grid_ui_element7_add_process_accelerators(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = grid_ui_element7_owner(iface);
	if (!token) return E_POINTER;
	return raven_event_add(&self->ui_element7_events[1], handler, token);
}
static HRESULT WINAPI grid_ui_element7_remove_process_accelerators(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&grid_ui_element7_owner(iface)->ui_element7_events[1], token); }
static HRESULT WINAPI grid_ui_element7_add_preview_key_down(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = grid_ui_element7_owner(iface);
	if (!token) return E_POINTER;
	return raven_event_add(&self->ui_element7_events[2], handler, token);
}
static HRESULT WINAPI grid_ui_element7_remove_preview_key_down(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&grid_ui_element7_owner(iface)->ui_element7_events[2], token); }
static HRESULT WINAPI grid_ui_element7_add_preview_key_up(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = grid_ui_element7_owner(iface);
	if (!token) return E_POINTER;
	return raven_event_add(&self->ui_element7_events[3], handler, token);
}
static HRESULT WINAPI grid_ui_element7_remove_preview_key_up(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&grid_ui_element7_owner(iface)->ui_element7_events[3], token); }
static HRESULT WINAPI grid_ui_element7_try_invoke_accelerator(IInspectable *iface, IInspectable *args, boolean *handled)
{ (void)iface; (void)args; if (!handled) return E_POINTER; *handled = FALSE; return S_OK; }
static const struct grid_ui_element7_vtbl grid_ui_element7_table = {
	{ grid_ui_element7_query, grid_ui_element7_addref, grid_ui_element7_release, grid_ui_element7_iids,
	  grid_ui_element7_name, grid_ui_element7_trust },
	{ (void *)grid_ui_element7_get_keyboard_accelerators,
	  (void *)grid_ui_element7_add_event, (void *)grid_ui_element7_remove_event,
	  (void *)grid_ui_element7_add_process_accelerators, (void *)grid_ui_element7_remove_process_accelerators,
	  (void *)grid_ui_element7_add_preview_key_down, (void *)grid_ui_element7_remove_preview_key_down,
	  (void *)grid_ui_element7_add_preview_key_up, (void *)grid_ui_element7_remove_preview_key_up,
	  (void *)grid_ui_element7_try_invoke_accelerator }
};

/* IFrameworkElement is the projected base face used by the XAML connector even when the concrete class has a
 * different default interface. The properties outside Name remain stubs until the shared layout implementation
 * grows a complete FrameworkElement surface; preserving the real slot order lets the connector reach its
 * inherited member without pretending that IUIElement is the same ABI. */
struct grid_framework_vtbl { IInspectableVtbl inspectable; void *slots[47]; };
struct splitview_vtbl { IInspectableVtbl inspectable; void *slots[21]; };
struct splitview2_vtbl { IInspectableVtbl inspectable; void *slots[2]; };
struct splitview3_vtbl { IInspectableVtbl inspectable; void *slots[4]; };
struct splitview_control_vtbl { IInspectableVtbl inspectable; void *slots[41]; };
static HRESULT WINAPI grid_framework_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(((struct grid_framework_part *)iface)->owner, iid, out); }
static ULONG WINAPI grid_framework_addref(IInspectable *iface)
{ return grid_addref(((struct grid_framework_part *)iface)->owner); }
static ULONG WINAPI grid_framework_release(IInspectable *iface)
{ return grid_release(((struct grid_framework_part *)iface)->owner); }
static HRESULT WINAPI grid_framework_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, ((struct grid_framework_part *)iface)->owner, count, iids); }
static HRESULT WINAPI grid_framework_name(IInspectable *iface, HSTRING *out)
{
	struct grid *self = ((struct grid_framework_part *)iface)->owner;
	if (!out) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), out);
}
static HRESULT WINAPI grid_framework_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI grid_framework_get_name(IInspectable *iface, HSTRING *out)
{
	struct grid *self = ((struct grid_framework_part *)iface)->owner;
	if (!out) return E_POINTER;
	if (!self->name) { *out = NULL; return S_OK; }
	return WindowsDuplicateString(self->name, out);
}
static HRESULT WINAPI grid_framework_put_name(IInspectable *iface, HSTRING value)
{
	struct grid *self = ((struct grid_framework_part *)iface)->owner;
	HSTRING copy = NULL;
	HRESULT hr = WindowsDuplicateString(value, &copy);
	if (FAILED(hr)) return hr;
	if (self->name) WindowsDeleteString(self->name);
	self->name = copy;
	{
		UINT32 length = 0;
		const WCHAR *text = WindowsGetStringRawBuffer(value, &length);
		char name[96] = {0}, note[160];
		if (text && length)
			WideCharToMultiByte(CP_UTF8, 0, text, (int)length, name, sizeof(name) - 1, NULL, NULL);
		wsprintfA(note, "raven-xaml: Grid Name owner=%p name=%s\n", self, name);
		raven_trace_note(note);
	}
	return S_OK;
}
static HRESULT WINAPI grid_framework_get_data_context(IInspectable *iface, IInspectable **out)
{
	static volatile LONG trace_count;
	struct grid *self = ((struct grid_framework_part *)iface)->owner;
	if (!out) return E_POINTER;
	*out = self->data_context;
	if (*out) IInspectable_AddRef(*out);
	if (InterlockedIncrement(&trace_count) <= 32) {
		char note[128];
		wsprintfA(note, "raven-xaml: Grid DataContext read owner=%08lx%08lx present=%u\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self, self->data_context != NULL);
		raven_trace_note(note);
	}
	return S_OK;
}
static HRESULT WINAPI grid_framework_put_data_context(IInspectable *iface, IInspectable *value)
{
	struct grid *self = ((struct grid_framework_part *)iface)->owner;
	if (value) raven_trace_note("raven-xaml: Grid DataContext assigned\n");
	if (value) IInspectable_AddRef(value);
	if (self->data_context) IInspectable_Release(self->data_context);
	self->data_context = value;
	return S_OK;
}
static HRESULT WINAPI grid_framework_set_binding(IInspectable *iface, void *property, void *binding)
{ (void)iface; (void)property; (void)binding; raven_trace_note("raven-xaml: Grid SetBinding called\n"); return E_NOTIMPL; }
static HRESULT grid_framework_event_add(IInspectable *iface, IUnknown *handler, INT64 *token, unsigned event)
{
	if (!token) return E_POINTER;
	if (event == 0) raven_trace_note("raven-xaml: Grid Loaded handler registered\n");
	return raven_event_add(&((struct grid_framework_part *)iface)->owner->framework_events[event], handler,
		(EventRegistrationToken *)token);
}
static HRESULT grid_framework_event_remove(IInspectable *iface, INT64 token, unsigned event)
{
	EventRegistrationToken registration = { token };
	return raven_event_remove(&((struct grid_framework_part *)iface)->owner->framework_events[event], registration);
}
#define GRID_FRAMEWORK_EVENT(name, event) \
	static HRESULT WINAPI grid_framework_add_##name(IInspectable *iface, IUnknown *handler, INT64 *token) \
	{ return grid_framework_event_add(iface, handler, token, event); } \
	static HRESULT WINAPI grid_framework_remove_##name(IInspectable *iface, INT64 token) \
	{ return grid_framework_event_remove(iface, token, event); }
GRID_FRAMEWORK_EVENT(loaded, 0)
GRID_FRAMEWORK_EVENT(unloaded, 1)
GRID_FRAMEWORK_EVENT(size_changed, 2)
GRID_FRAMEWORK_EVENT(layout_updated, 3)
#undef GRID_FRAMEWORK_EVENT
static HRESULT WINAPI grid_framework_stub(IInspectable *iface)
{ (void)iface; return E_NOTIMPL; }
static const struct grid_framework_vtbl grid_framework_table = {
	{ grid_framework_query, grid_framework_addref, grid_framework_release, grid_framework_iids,
	  grid_framework_name, grid_framework_trust },
	{
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_get_name,
		(void *)grid_framework_put_name,
		(void *)grid_framework_stub,
		(void *)grid_framework_get_data_context,
		(void *)grid_framework_put_data_context,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_stub,
		(void *)grid_framework_add_loaded,
		(void *)grid_framework_remove_loaded,
		(void *)grid_framework_add_unloaded,
		(void *)grid_framework_remove_unloaded,
		(void *)grid_framework_add_size_changed,
		(void *)grid_framework_remove_size_changed,
		(void *)grid_framework_add_layout_updated,
		(void *)grid_framework_remove_layout_updated,
		(void *)grid_framework_stub,
		(void *)grid_framework_set_binding,
	}
};

#define GRID_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return grid_query_any(((struct part *)This)->owner, iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) { return grid_addref(((struct part *)This)->owner); } \
	static ULONG WINAPI prefix##_release(iface *This) { return grid_release(((struct part *)This)->owner); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ return element_honest_iids((element_query_function)grid_query_any, ((struct part *)This)->owner, count, iids); } \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ \
		struct grid *self = ((struct part *)This)->owner; \
		if (!name) return E_POINTER; \
		return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name); \
	} \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

GRID_PART(grid1_part, grid1, gridp)
GRID_PART(panel_part, panel1, panelp)
GRID_PART(splitview_part, IInspectable, splitviewp)
GRID_PART(splitview2_part, IInspectable, splitview2p)
GRID_PART(splitview3_part, IInspectable, splitview3p)
GRID_PART(splitview_control_part, IInspectable, splitview_controlp)
GRID_PART(listview_part, IInspectable, listviewp)
GRID_PART(listview_base_part, IInspectable, listviewbasep)
GRID_PART(listview_base2_part, IInspectable, listviewbase2p)
GRID_PART(ui_element4_part, IInspectable, uielement4p)

static HRESULT WINAPI splitview_stub_hit(IInspectable *iface, unsigned slot)
{
	static int trace_gate = -1;
	if (trace_gate < 0) {
		char flag[8] = "";
		trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0;
	}
	if (trace_gate) {
		char line[96];
		wsprintfA(line, "raven-element: SplitView ISplitView slot=%u\n", slot);
		raven_trace_note(line);
	}
	(void)iface;
	return E_NOTIMPL;
}
static HRESULT WINAPI splitview_add_pane_closed(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_add(&self->splitview_pane_closed, handler, token);
}
static HRESULT WINAPI splitview_remove_pane_closed(IInspectable *iface, EventRegistrationToken token)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_remove(&self->splitview_pane_closed, token);
}
static HRESULT WINAPI splitview_add_pane_closing(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_add(&self->splitview_pane_closing, handler, token);
}
static HRESULT WINAPI splitview_remove_pane_closing(IInspectable *iface, EventRegistrationToken token)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_remove(&self->splitview_pane_closing, token);
}
static HRESULT WINAPI splitview_add_pane_opening(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = ((struct splitview3_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_add(&self->splitview_pane_opening, handler, token);
}
static HRESULT WINAPI splitview_remove_pane_opening(IInspectable *iface, EventRegistrationToken token)
{
	struct grid *self = ((struct splitview3_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_remove(&self->splitview_pane_opening, token);
}
static HRESULT WINAPI splitview_add_pane_opened(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{
	struct grid *self = ((struct splitview3_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_add(&self->splitview_pane_opened, handler, token);
}
static HRESULT WINAPI splitview_remove_pane_opened(IInspectable *iface, EventRegistrationToken token)
{
	struct grid *self = ((struct splitview3_part *)iface)->owner;
	if (self->shape != grid_shape_splitview) return E_NOINTERFACE;
	return raven_event_remove(&self->splitview_pane_opened, token);
}
static HRESULT WINAPI splitview_get_content(IInspectable *iface, ui_element **value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (!value) return E_POINTER;
	*value = (ui_element *)self->splitview_content;
	if (*value) (*value)->lpVtbl->AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI splitview_put_content(IInspectable *iface, ui_element *value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (GetEnvironmentVariableA("RAVEN_TRACE_FRAME_CONTENT", NULL, 0)) {
		char note[160];
		wsprintfA(note, "raven-xaml: SplitView put_Content owner=%p value=%p\n", self, value);
		raven_trace_note(note);
	}
	if (value) value->lpVtbl->AddRef(value);
	if (self->splitview_content) IInspectable_Release(self->splitview_content);
	self->splitview_content = (IInspectable *)value;
	return S_OK;
}
static HRESULT WINAPI splitview_get_pane(IInspectable *iface, ui_element **value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (!value) return E_POINTER;
	*value = (ui_element *)self->splitview_pane;
	if (*value) (*value)->lpVtbl->AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI splitview_put_pane(IInspectable *iface, ui_element *value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (value) value->lpVtbl->AddRef(value);
	if (self->splitview_pane) IInspectable_Release(self->splitview_pane);
	self->splitview_pane = (IInspectable *)value;
	return S_OK;
}
static HRESULT WINAPI splitview_get_is_pane_open(IInspectable *iface, boolean *value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	if (!value) return E_POINTER;
	*value = self->splitview_is_pane_open ? TRUE : FALSE;
	return S_OK;
}
static HRESULT WINAPI splitview_put_is_pane_open(IInspectable *iface, boolean value)
{
	struct grid *self = ((struct splitview_part *)iface)->owner;
	self->splitview_is_pane_open = value != FALSE;
	return S_OK;
}
#define SPLITVIEW_STUB(n) static HRESULT WINAPI splitview_stub_##n(IInspectable *iface) \
	{ return splitview_stub_hit(iface, n); }
SPLITVIEW_STUB(0) SPLITVIEW_STUB(1) SPLITVIEW_STUB(2) SPLITVIEW_STUB(3)
SPLITVIEW_STUB(4) SPLITVIEW_STUB(5) SPLITVIEW_STUB(6) SPLITVIEW_STUB(7)
SPLITVIEW_STUB(8) SPLITVIEW_STUB(9) SPLITVIEW_STUB(10) SPLITVIEW_STUB(11)
SPLITVIEW_STUB(12) SPLITVIEW_STUB(13) SPLITVIEW_STUB(14) SPLITVIEW_STUB(15)
SPLITVIEW_STUB(16) SPLITVIEW_STUB(17) SPLITVIEW_STUB(18) SPLITVIEW_STUB(19)
SPLITVIEW_STUB(20)
#undef SPLITVIEW_STUB
static const struct splitview_vtbl splitview_table = {
	{ splitviewp_query, splitviewp_addref, splitviewp_release, splitviewp_iids, splitviewp_name, splitviewp_trust },
	{
		(void *)splitview_get_content, (void *)splitview_put_content, (void *)splitview_get_pane,
		(void *)splitview_put_pane, (void *)splitview_get_is_pane_open, (void *)splitview_put_is_pane_open,
		(void *)splitview_stub_6, (void *)splitview_stub_7, (void *)splitview_stub_8,
		(void *)splitview_stub_9, (void *)splitview_stub_10, (void *)splitview_stub_11,
		(void *)splitview_stub_12, (void *)splitview_stub_13, (void *)splitview_stub_14,
		(void *)splitview_stub_15, (void *)splitview_stub_16, (void *)splitview_add_pane_closing,
		(void *)splitview_remove_pane_closing, (void *)splitview_add_pane_closed, (void *)splitview_remove_pane_closed,
	}
};
static const struct splitview2_vtbl splitview2_table = {
	{ splitview2p_query, splitview2p_addref, splitview2p_release, splitview2p_iids, splitview2p_name, splitview2p_trust },
	{ (void *)splitview_stub_0, (void *)splitview_stub_1 }
};
static const struct splitview3_vtbl splitview3_table = {
	{ splitview3p_query, splitview3p_addref, splitview3p_release, splitview3p_iids, splitview3p_name, splitview3p_trust },
	{ (void *)splitview_add_pane_opening, (void *)splitview_remove_pane_opening,
	  (void *)splitview_add_pane_opened, (void *)splitview_remove_pane_opened }
};
static const struct splitview_control_vtbl splitview_control_table = {
	{ splitview_controlp_query, splitview_controlp_addref, splitview_controlp_release,
	  splitview_controlp_iids, splitview_controlp_name, splitview_controlp_trust },
	{
		(void *)splitview_stub_0, (void *)splitview_stub_1, (void *)splitview_stub_2,
		(void *)splitview_stub_3, (void *)splitview_stub_4, (void *)splitview_stub_5,
		(void *)splitview_stub_6, (void *)splitview_stub_7, (void *)splitview_stub_8,
		(void *)splitview_stub_9, (void *)splitview_stub_10, (void *)splitview_stub_11,
		(void *)splitview_stub_12, (void *)splitview_stub_13, (void *)splitview_stub_14,
		(void *)splitview_stub_15, (void *)splitview_stub_16, (void *)splitview_stub_17,
		(void *)splitview_stub_18, (void *)splitview_stub_19, (void *)splitview_stub_20,
		(void *)splitview_stub_0, (void *)splitview_stub_1, (void *)splitview_stub_2,
		(void *)splitview_stub_3, (void *)splitview_stub_4, (void *)splitview_stub_5,
		(void *)splitview_stub_6, (void *)splitview_stub_7, (void *)splitview_stub_8,
		(void *)splitview_stub_9, (void *)splitview_stub_10, (void *)splitview_stub_11,
		(void *)splitview_stub_12, (void *)splitview_stub_13, (void *)splitview_stub_14,
		(void *)splitview_stub_15, (void *)splitview_stub_16, (void *)splitview_stub_17,
		(void *)splitview_stub_18, (void *)splitview_stub_19, (void *)splitview_stub_20
	}
};
static const struct listview_vtbl listview_table = {
	{ listviewp_query, listviewp_addref, listviewp_release, listviewp_iids, listviewp_name, listviewp_trust }
};
static HRESULT WINAPI listviewbase_get_object(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI listviewbase_put_object(IInspectable *iface, IInspectable *value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI listviewbase_get_int(IInspectable *iface, INT32 *out)
{ (void)iface; if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI listviewbase_put_int(IInspectable *iface, INT32 value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI listviewbase_get_bool(IInspectable *iface, boolean *out)
{ (void)iface; if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI listviewbase_put_bool(IInspectable *iface, boolean value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI listviewbase_get_double(IInspectable *iface, double *out)
{ (void)iface; if (!out) return E_POINTER; *out = 0.0; return S_OK; }
static HRESULT WINAPI listviewbase_put_double(IInspectable *iface, double value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI listviewbase_add_item_click(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&((struct listview_base_part *)iface)->owner->listview_events[0], handler, token); }
static HRESULT WINAPI listviewbase_remove_item_click(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&((struct listview_base_part *)iface)->owner->listview_events[0], token); }
static HRESULT WINAPI listviewbase_add_drag_starting(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&((struct listview_base_part *)iface)->owner->listview_events[1], handler, token); }
static HRESULT WINAPI listviewbase_remove_drag_starting(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&((struct listview_base_part *)iface)->owner->listview_events[1], token); }
static HRESULT WINAPI listviewbase_scroll(IInspectable *iface, IInspectable *item)
{ (void)iface; (void)item; return S_OK; }
static HRESULT WINAPI listviewbase_select_all(IInspectable *iface)
{ (void)iface; return S_OK; }
static HRESULT WINAPI listviewbase_load_more(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI listviewbase_scroll_aligned(IInspectable *iface, IInspectable *item, INT32 alignment)
{ (void)iface; (void)item; (void)alignment; return S_OK; }
static const struct listview_base_vtbl listview_base_table = {
	{ listviewbasep_query, listviewbasep_addref, listviewbasep_release, listviewbasep_iids, listviewbasep_name, listviewbasep_trust },
	{ (void *)listviewbase_get_object,
	  (void *)listviewbase_get_int, (void *)listviewbase_put_int,
	  (void *)listviewbase_get_bool, (void *)listviewbase_put_bool,
	  (void *)listviewbase_get_bool, (void *)listviewbase_put_bool,
	  (void *)listviewbase_get_bool, (void *)listviewbase_put_bool,
	  (void *)listviewbase_get_bool, (void *)listviewbase_put_bool,
	  (void *)listviewbase_get_double, (void *)listviewbase_put_double,
	  (void *)listviewbase_get_double, (void *)listviewbase_put_double,
	  (void *)listviewbase_get_int, (void *)listviewbase_put_int,
	  (void *)listviewbase_add_item_click, (void *)listviewbase_remove_item_click,
	  (void *)listviewbase_add_drag_starting, (void *)listviewbase_remove_drag_starting,
	  (void *)listviewbase_scroll, (void *)listviewbase_select_all, (void *)listviewbase_load_more,
	  (void *)listviewbase_scroll_aligned,
	  (void *)listviewbase_get_object, (void *)listviewbase_put_object,
	  (void *)listviewbase_get_object, (void *)listviewbase_put_object,
	  (void *)listviewbase_get_object, (void *)listviewbase_put_object }
};
static HRESULT WINAPI listviewbase2_get_placeholders(IInspectable *iface, boolean *value)
{ struct grid *self = ((struct listview_base2_part *)iface)->owner; if (!value) return E_POINTER; *value = self->listview_shows_scrolling_placeholders; return S_OK; }
static HRESULT WINAPI listviewbase2_put_placeholders(IInspectable *iface, boolean value)
{ ((struct listview_base2_part *)iface)->owner->listview_shows_scrolling_placeholders = value != FALSE; return S_OK; }
static HRESULT WINAPI listviewbase2_add_changing(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&((struct listview_base2_part *)iface)->owner->listview_container_content_changing, handler, token); }
static HRESULT WINAPI listviewbase2_remove_changing(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&((struct listview_base2_part *)iface)->owner->listview_container_content_changing, token); }
static HRESULT WINAPI listviewbase2_set_duration(IInspectable *iface, int64_t duration)
{ (void)iface; (void)duration; return S_OK; }
static HRESULT listview_object_get(IInspectable *iface, IInspectable **out, unsigned which)
{
	struct grid *self = ((struct listview_base2_part *)iface)->owner;
	IInspectable *value = which == 0 ? self->listview_footer : which == 1 ? self->listview_footer_template : self->listview_footer_transitions;
	if (!out) return E_POINTER;
	*out = value;
	if (value) IInspectable_AddRef(value);
	return S_OK;
}
static HRESULT listview_object_put(IInspectable *iface, IInspectable *value, unsigned which)
{
	struct grid *self = ((struct listview_base2_part *)iface)->owner;
	IInspectable **slot = which == 0 ? &self->listview_footer : which == 1 ? &self->listview_footer_template : &self->listview_footer_transitions;
	if (value) IInspectable_AddRef(value);
	if (*slot) IInspectable_Release(*slot);
	*slot = value;
	return S_OK;
}
static HRESULT WINAPI listviewbase2_get_footer(IInspectable *iface, IInspectable **out) { return listview_object_get(iface, out, 0); }
static HRESULT WINAPI listviewbase2_put_footer(IInspectable *iface, IInspectable *value) { return listview_object_put(iface, value, 0); }
static HRESULT WINAPI listviewbase2_get_footer_template(IInspectable *iface, IInspectable **out) { return listview_object_get(iface, out, 1); }
static HRESULT WINAPI listviewbase2_put_footer_template(IInspectable *iface, IInspectable *value) { return listview_object_put(iface, value, 1); }
static HRESULT WINAPI listviewbase2_get_footer_transitions(IInspectable *iface, IInspectable **out) { return listview_object_get(iface, out, 2); }
static HRESULT WINAPI listviewbase2_put_footer_transitions(IInspectable *iface, IInspectable *value) { return listview_object_put(iface, value, 2); }
static const struct listview_base2_vtbl listview_base2_table = {
	{ listviewbase2p_query, listviewbase2p_addref, listviewbase2p_release,
	  listviewbase2p_iids, listviewbase2p_name, listviewbase2p_trust },
	{ (void *)listviewbase2_get_placeholders, (void *)listviewbase2_put_placeholders,
	  (void *)listviewbase2_add_changing, (void *)listviewbase2_remove_changing,
	  (void *)listviewbase2_set_duration,
	  (void *)listviewbase2_get_footer, (void *)listviewbase2_put_footer,
	  (void *)listviewbase2_get_footer_template, (void *)listviewbase2_put_footer_template,
	  (void *)listviewbase2_get_footer_transitions, (void *)listviewbase2_put_footer_transitions }
};

static HRESULT WINAPI uielement4_get_context_flyout(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI uielement4_put_context_flyout(IInspectable *iface, IInspectable *value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI uielement4_get_boolean(IInspectable *iface, boolean *out)
{ (void)iface; if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI uielement4_put_boolean(IInspectable *iface, boolean value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI uielement4_get_owner(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI uielement4_put_owner(IInspectable *iface, IInspectable *value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI uielement4_get_access_key(IInspectable *iface, HSTRING *out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI uielement4_put_access_key(IInspectable *iface, HSTRING value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI uielement4_add_event(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token, unsigned index)
{ return raven_event_add(&((struct ui_element4_part *)iface)->owner->ui_element4_events[index], handler, token); }
static HRESULT WINAPI uielement4_remove_event(IInspectable *iface, EventRegistrationToken token, unsigned index)
{ return raven_event_remove(&((struct ui_element4_part *)iface)->owner->ui_element4_events[index], token); }
#define UIELEMENT4_EVENT(name, index) \
	static HRESULT WINAPI uielement4_add_##name(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token) \
	{ return uielement4_add_event(iface, handler, token, index); } \
	static HRESULT WINAPI uielement4_remove_##name(IInspectable *iface, EventRegistrationToken token) \
	{ return uielement4_remove_event(iface, token, index); }
UIELEMENT4_EVENT(context_requested, 0)
UIELEMENT4_EVENT(context_canceled, 1)
UIELEMENT4_EVENT(accesskey_display_requested, 2)
UIELEMENT4_EVENT(accesskey_display_dismissed, 3)
UIELEMENT4_EVENT(accesskey_invoked, 4)
#undef UIELEMENT4_EVENT
static const struct ui_element4_vtbl ui_element4_table = {
	{ uielement4p_query, uielement4p_addref, uielement4p_release, uielement4p_iids, uielement4p_name, uielement4p_trust },
	{ (void *)uielement4_get_context_flyout, (void *)uielement4_put_context_flyout,
	  (void *)uielement4_get_boolean, (void *)uielement4_put_boolean,
	  (void *)uielement4_get_boolean, (void *)uielement4_put_boolean,
	  (void *)uielement4_get_owner, (void *)uielement4_put_owner,
	  (void *)uielement4_get_access_key, (void *)uielement4_put_access_key,
	  (void *)uielement4_add_context_requested, (void *)uielement4_remove_context_requested,
	  (void *)uielement4_add_context_canceled, (void *)uielement4_remove_context_canceled,
	  (void *)uielement4_add_accesskey_display_requested, (void *)uielement4_remove_accesskey_display_requested,
	  (void *)uielement4_add_accesskey_display_dismissed, (void *)uielement4_remove_accesskey_display_dismissed,
	  (void *)uielement4_add_accesskey_invoked, (void *)uielement4_remove_accesskey_invoked }
};

static struct grid *grid_selector_owner(IInspectable *iface)
{ return ((struct grid_selector_part *)iface)->owner; }
static HRESULT WINAPI grid_selector_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(grid_selector_owner(iface), iid, out); }
static ULONG WINAPI grid_selector_addref(IInspectable *iface)
{ return grid_addref(grid_selector_owner(iface)); }
static ULONG WINAPI grid_selector_release(IInspectable *iface)
{ return grid_release(grid_selector_owner(iface)); }
static HRESULT WINAPI grid_selector_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, grid_selector_owner(iface), count, iids); }
static HRESULT WINAPI grid_selector_name(IInspectable *iface, HSTRING *name)
{
	struct grid *self = grid_selector_owner(iface);
	if (!name) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}
static HRESULT WINAPI grid_selector_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI grid_selector_get_index(IInspectable *iface, uint64_t out)
{ if (!out) return E_POINTER; *(INT32 *)(uintptr_t)out = grid_selector_owner(iface)->selected_index; return S_OK; }
static HRESULT WINAPI grid_selector_put_index(IInspectable *iface, INT32 value)
{ grid_selector_owner(iface)->selected_index = value; return S_OK; }
static HRESULT WINAPI grid_selector_get_object(IInspectable *iface, uint64_t out, unsigned which)
{
	struct grid *self = grid_selector_owner(iface);
	IInspectable *value;
	if (!out) return E_POINTER;
	value = which == 0 ? self->selected_item : which == 1 ? self->selected_value : self->synchronized_with_current_item;
	*(IInspectable **)(uintptr_t)out = value;
	if (value) IInspectable_AddRef(value);
	return S_OK;
}
static HRESULT WINAPI grid_selector_put_object(IInspectable *iface, IInspectable *value, unsigned which)
{
	struct grid *self = grid_selector_owner(iface);
	IInspectable **slot = which == 0 ? &self->selected_item : which == 1 ? &self->selected_value : &self->synchronized_with_current_item;
	if (value) IInspectable_AddRef(value);
	if (*slot) IInspectable_Release(*slot);
	*slot = value;
	return S_OK;
}
static HRESULT WINAPI grid_selector_get_item(IInspectable *iface, uint64_t out)
{ return grid_selector_get_object(iface, out, 0); }
static HRESULT WINAPI grid_selector_put_item(IInspectable *iface, IInspectable *value)
{ return grid_selector_put_object(iface, value, 0); }
static HRESULT WINAPI grid_selector_get_value(IInspectable *iface, uint64_t out)
{ return grid_selector_get_object(iface, out, 1); }
static HRESULT WINAPI grid_selector_put_value(IInspectable *iface, IInspectable *value)
{ return grid_selector_put_object(iface, value, 1); }
static HRESULT WINAPI grid_selector_get_value_path(IInspectable *iface, uint64_t out)
{ return out ? WindowsDuplicateString(grid_selector_owner(iface)->selected_value_path, (HSTRING *)(uintptr_t)out) : E_POINTER; }
static HRESULT WINAPI grid_selector_put_value_path(IInspectable *iface, HSTRING value)
{
	struct grid *self = grid_selector_owner(iface);
	HSTRING copy = NULL;
	HRESULT hr = WindowsDuplicateString(value, &copy);
	if (FAILED(hr)) return hr;
	if (self->selected_value_path) WindowsDeleteString(self->selected_value_path);
	self->selected_value_path = copy;
	return S_OK;
}
static HRESULT WINAPI grid_selector_get_sync(IInspectable *iface, uint64_t out)
{ return grid_selector_get_object(iface, out, 2); }
static HRESULT WINAPI grid_selector_put_sync(IInspectable *iface, IInspectable *value)
{ return grid_selector_put_object(iface, value, 2); }
static HRESULT WINAPI grid_selector_add_changed(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&grid_selector_owner(iface)->selector_selection_changed, handler, token); }
static HRESULT WINAPI grid_selector_remove_changed(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&grid_selector_owner(iface)->selector_selection_changed, token); }
static const struct grid_selector_vtbl grid_selector_table = {
	{ grid_selector_query, grid_selector_addref, grid_selector_release, grid_selector_iids, grid_selector_name, grid_selector_trust },
	{ (void *)grid_selector_get_index, (void *)grid_selector_put_index,
	  (void *)grid_selector_get_item, (void *)grid_selector_put_item,
	  (void *)grid_selector_get_value, (void *)grid_selector_put_value,
	  (void *)grid_selector_get_value_path, (void *)grid_selector_put_value_path,
	  (void *)grid_selector_get_sync, (void *)grid_selector_put_sync,
	  (void *)grid_selector_add_changed, (void *)grid_selector_remove_changed }
};

static struct grid *items_control_owner(IInspectable *iface)
{ return ((struct items_control_part *)iface)->owner; }
static HRESULT WINAPI items_control_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(items_control_owner(iface), iid, out); }
static ULONG WINAPI items_control_addref(IInspectable *iface)
{ return grid_addref(items_control_owner(iface)); }
static ULONG WINAPI items_control_release(IInspectable *iface)
{ return grid_release(items_control_owner(iface)); }
static HRESULT WINAPI items_control_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, items_control_owner(iface), count, iids); }
static HRESULT WINAPI items_control_name(IInspectable *iface, HSTRING *name)
{
	struct grid *self = items_control_owner(iface);
	if (!name) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}
static HRESULT WINAPI items_control_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI items_control_get_null(IInspectable *iface, uint64_t out)
{ (void)iface; if (!out) return E_POINTER; *(void **)(uintptr_t)out = NULL; return S_OK; }
static HRESULT WINAPI items_control_put_nop(IInspectable *iface, void *value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI items_control_get_boolean(IInspectable *iface, uint64_t out)
{ (void)iface; if (!out) return E_POINTER; *(boolean *)(uintptr_t)out = FALSE; return S_OK; }
static HRESULT WINAPI items_control_get_items(IInspectable *iface, uint64_t out)
{
	struct grid *self = items_control_owner(iface);
	if (!out) return E_POINTER;
	if (!self->groups) { *(IInspectable **)(uintptr_t)out = NULL; return S_OK; }
	InterlockedIncrement(&self->groups->refs);
	*(IInspectable **)(uintptr_t)out = (IInspectable *)self->groups;
	return S_OK;
}
static HRESULT WINAPI items_control_get_generator(IInspectable *iface, uint64_t out)
{
	struct grid *self = items_control_owner(iface);
	if (!out) return E_POINTER;
	grid_addref(self);
	*(IInspectable **)(uintptr_t)out = (IInspectable *)&self->item_container_generator;
	return S_OK;
}
static const struct items_control_vtbl items_control_table = {
	{ items_control_query, items_control_addref, items_control_release, items_control_iids,
	  items_control_name, items_control_trust },
	{ (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_items,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_generator,
	  (void *)items_control_get_null, (void *)items_control_put_nop,
	  (void *)items_control_get_null, (void *)items_control_get_null,
	  (void *)items_control_put_nop, (void *)items_control_get_boolean }
};

static struct grid *item_container_mapping_owner(IInspectable *iface)
{ return ((struct item_container_mapping_part *)iface)->owner; }
static HRESULT WINAPI item_container_mapping_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(item_container_mapping_owner(iface), iid, out); }
static ULONG WINAPI item_container_mapping_addref(IInspectable *iface)
{ return grid_addref(item_container_mapping_owner(iface)); }
static ULONG WINAPI item_container_mapping_release(IInspectable *iface)
{ return grid_release(item_container_mapping_owner(iface)); }
static HRESULT WINAPI item_container_mapping_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, item_container_mapping_owner(iface), count, iids); }
static HRESULT WINAPI item_container_mapping_name(IInspectable *iface, HSTRING *name)
{
	struct grid *self = item_container_mapping_owner(iface);
	if (!name) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}
static HRESULT WINAPI item_container_mapping_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI item_container_mapping_get_object(IInspectable *iface, IInspectable *key, IInspectable **out)
{ (void)iface; (void)key; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI item_container_mapping_get_index(IInspectable *iface, IInspectable *container, INT32 *out)
{ (void)iface; (void)container; if (!out) return E_POINTER; *out = -1; return S_OK; }
static HRESULT WINAPI item_container_mapping_get_container(IInspectable *iface, INT32 index, IInspectable **out)
{ (void)iface; (void)index; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static const struct item_container_mapping_vtbl item_container_mapping_table = {
	{ item_container_mapping_query, item_container_mapping_addref, item_container_mapping_release,
	  item_container_mapping_iids, item_container_mapping_name, item_container_mapping_trust },
	{ (void *)item_container_mapping_get_object, (void *)item_container_mapping_get_object,
	  (void *)item_container_mapping_get_index, (void *)item_container_mapping_get_container }
};

static struct grid *item_container_generator_owner(IInspectable *iface)
{ return ((struct item_container_generator_part *)iface)->owner; }
static HRESULT WINAPI item_container_generator_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(item_container_generator_owner(iface), iid, out); }
static ULONG WINAPI item_container_generator_addref(IInspectable *iface)
{ return grid_addref(item_container_generator_owner(iface)); }
static ULONG WINAPI item_container_generator_release(IInspectable *iface)
{ return grid_release(item_container_generator_owner(iface)); }
static HRESULT WINAPI item_container_generator_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, item_container_generator_owner(iface), count, iids); }
static HRESULT WINAPI item_container_generator_name(IInspectable *iface, HSTRING *name)
{
	static const WCHAR text[] = L"Windows.UI.Xaml.Controls.ItemContainerGenerator";
	(void)iface;
	return name ? WindowsCreateString(text, ARRAYSIZE(text) - 1, name) : E_POINTER;
}
static HRESULT WINAPI item_container_generator_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI item_container_generator_add_changed(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ (void)iface; (void)handler; if (!token) return E_POINTER; token->value = 0; return S_OK; }
static HRESULT WINAPI item_container_generator_remove_changed(IInspectable *iface, EventRegistrationToken token)
{ (void)iface; (void)token; return S_OK; }
static HRESULT WINAPI item_container_generator_get_object(IInspectable *iface, IInspectable *key, IInspectable **out)
{ (void)iface; (void)key; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI item_container_generator_get_index(IInspectable *iface, IInspectable *container, INT32 *out)
{ (void)iface; (void)container; if (!out) return E_POINTER; *out = -1; return S_OK; }
static HRESULT WINAPI item_container_generator_get_container(IInspectable *iface, INT32 index, IInspectable **out)
{ (void)iface; (void)index; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI item_container_generator_start_at(IInspectable *iface, uint64_t position, INT32 direction, boolean allow)
{ (void)iface; (void)position; (void)direction; (void)allow; return S_OK; }
static HRESULT WINAPI item_container_generator_stop(IInspectable *iface)
{ (void)iface; return S_OK; }
static HRESULT WINAPI item_container_generator_generate_next(IInspectable *iface, boolean *is_new, IInspectable **out)
{ (void)iface; if (!is_new || !out) return E_POINTER; *is_new = FALSE; *out = NULL; return S_OK; }
static HRESULT WINAPI item_container_generator_prepare(IInspectable *iface, IInspectable *container)
{ (void)iface; (void)container; return S_OK; }
static HRESULT WINAPI item_container_generator_remove_all(IInspectable *iface)
{ (void)iface; return S_OK; }
static HRESULT WINAPI item_container_generator_remove(IInspectable *iface, uint64_t position, INT32 count)
{ (void)iface; (void)position; (void)count; return S_OK; }
static HRESULT WINAPI item_container_generator_position_from_index(IInspectable *iface, INT32 index, void *out)
{ (void)iface; if (!out) return E_POINTER; ((INT32 *)out)[0] = index; ((INT32 *)out)[1] = -1; return S_OK; }
static HRESULT WINAPI item_container_generator_index_from_position(IInspectable *iface, const void *position, INT32 *out)
{ (void)iface; if (!position || !out) return E_POINTER; *out = ((const INT32 *)position)[0]; return S_OK; }
static HRESULT WINAPI item_container_generator_recycle(IInspectable *iface, uint64_t position, INT32 count)
{ (void)iface; (void)position; (void)count; return S_OK; }
static const struct item_container_generator_vtbl item_container_generator_table = {
	{ item_container_generator_query, item_container_generator_addref, item_container_generator_release,
	  item_container_generator_iids, item_container_generator_name, item_container_generator_trust },
	{ (void *)item_container_generator_add_changed, (void *)item_container_generator_remove_changed,
	  (void *)item_container_generator_get_object, (void *)item_container_generator_get_object,
	  (void *)item_container_generator_get_index, (void *)item_container_generator_get_container,
	  (void *)item_container_generator_get_object, (void *)item_container_generator_start_at,
	  (void *)item_container_generator_stop, (void *)item_container_generator_generate_next,
	  (void *)item_container_generator_prepare, (void *)item_container_generator_remove_all,
	  (void *)item_container_generator_remove, (void *)item_container_generator_position_from_index,
	  (void *)item_container_generator_index_from_position, (void *)item_container_generator_recycle }
};

static HRESULT grid_query_any(struct grid *self, REFIID iid, void **out)
{
	if (self && self->shape == grid_shape_splitview && self->class_name == navigation_view_class && iid) {
		char note[192];
		wsprintfA(note, "raven-xaml: NavigationView QI %08lx-%04x-%04x-%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x\n",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2], iid->Data4[3],
			iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace_note(note);
	}
	if (self && (self->shape == grid_shape_listview || self->shape == grid_shape_gridview)) {
		static int query_trace_gate = -1;
		if (query_trace_gate < 0) {
			char flag[8] = "";
			query_trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0;
		}
		if (query_trace_gate) {
			char line[160];
			wsprintfA(line, "raven-element: ListView QI %08lx-%04x-%04x-%02x%02x-%02x%02x-%02x%02x%02x%02x\n",
				(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
				iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
			raven_trace_note(line);
		}
	}
	if (self && self->shape == grid_shape_splitview) {
		static int query_trace_gate = -1;
		if (query_trace_gate < 0) {
			char flag[8] = "";
			query_trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0;
		}
		if (query_trace_gate) {
			static void (WINAPI *host_trace)(const char *);
			if (!host_trace)
				host_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
			if (host_trace) {
				char line[192];
				wsprintfA(line, "raven-element: SplitView QI object=%08lx%08lx iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
					(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
					(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1],
					iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
				host_trace(line);
			}
		}
	}
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		((self->shape == grid_shape_grid || self->shape == grid_shape_rectangle) &&
			equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid)))
		*out = &self->first;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel))
		*out = &self->panel;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement))
		*out = &self->ui;
	else if (self->shape == grid_shape_splitview &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView))
		*out = &self->splitview;
	else if (self->shape == grid_shape_splitview &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView2))
		*out = &self->splitview2;
	else if (self->shape == grid_shape_splitview &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView3))
		*out = &self->splitview3;
	else if (self->shape == grid_shape_splitview && self->class_name == navigation_view_class &&
		equal_iid(iid, &iid_navigation_view))
		/* NavigationView's projection performs an interface check before using the pane/content surface.
		 * The shell surrogate shares the SplitView IInspectable face, whose common inspectable slots
		 * and runtime class name are compatible with that identity check. */
		*out = &self->first;
	else if (self->shape == grid_shape_splitview && self->class_name == navigation_view_class &&
		equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl))
		/* NavigationView derives from ContentControl. SplitView's first two property slots have the same
		 * Content getter/setter ABI; the XAML shell uses those inherited slots for its content presenter. */
		*out = &self->splitview;
	else if (self->class_name == navigation_view_item_separator_class &&
		(equal_iid(iid, &iid_navigation_view_item_separator) || equal_iid(iid, &iid_navigation_view_item_base) ||
		 equal_iid(iid, &iid_navigation_view_item_base2)))
		*out = &self->first;
	else if (self->class_name == navigation_view_item_separator_class &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl))
		*out = &self->splitview_control;
	else if (self->class_name == navigation_view_item_separator_class &&
		equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl))
		*out = &self->splitview;
	else if (self->shape == grid_shape_splitview &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl))
		*out = &self->splitview_control;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl))
		*out = &self->splitview_control;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) &&
		equal_iid(iid, &iid_selector))
		*out = &self->selector;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) &&
		equal_iid(iid, &iid_items_control))
		*out = &self->items_control;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) &&
		equal_iid(iid, &iid_item_container_mapping))
		*out = &self->item_container_mapping;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) &&
		equal_iid(iid, &iid_item_container_generator))
		*out = &self->item_container_generator;
	else if (self->shape == grid_shape_gridview && equal_iid(iid, &iid_gridview))
		*out = &self->listview;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) && equal_iid(iid, &iid_listview))
		*out = &self->listview;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) && equal_iid(iid, &iid_listview_base))
		*out = &self->listview_base;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) && equal_iid(iid, &iid_listview_base2))
		*out = &self->listview_base2;
	else if ((self->shape == grid_shape_listview || self->shape == grid_shape_gridview) && equal_iid(iid, &iid_ui_element4))
		*out = &self->ui_element4;
	else if (equal_iid(iid, &iid_ui_element7))
		*out = &self->ui_element7;
	else if (equal_iid(iid, &IID_frame_framework))
		*out = &self->framework;
	else if (self->shape == grid_shape_media_player && equal_iid(iid, &iid_media_player_element))
		*out = &self->media_player;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker)) {
		/* Diagnostic A/B for Shapr3D's generated native-to-managed Button conversion. */
		char disable_tracker[8] = "";
		if (GetEnvironmentVariableA("RAVEN_DISABLE_BUTTON_TRACKER", disable_tracker, sizeof disable_tracker))
			return E_NOINTERFACE;
		*out = &self->tracker;
	}
	else {
		if (self->shape == grid_shape_grid) {
			char note[128];
			wsprintfA(note, "raven-xaml: Grid QI miss %08lx-%04x-%04x-%02x%02x-%02x%02x-%02x%02x%02x%02x\n",
				(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
				iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
			raven_trace_note(note);
		}
		return E_NOINTERFACE;
	}
	grid_addref(self);
	return S_OK;
}

static HRESULT WINAPI media_player_element_query(IInspectable *iface, REFIID iid, void **out)
{ return grid_query_any(((struct media_player_element_part *)iface)->owner, iid, out); }
static ULONG WINAPI media_player_element_addref(IInspectable *iface)
{ return grid_addref(((struct media_player_element_part *)iface)->owner); }
static ULONG WINAPI media_player_element_release(IInspectable *iface)
{ return grid_release(((struct media_player_element_part *)iface)->owner); }
static HRESULT WINAPI media_player_element_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)grid_query_any, ((struct media_player_element_part *)iface)->owner, count, iids); }
static HRESULT WINAPI media_player_element_name(IInspectable *iface, HSTRING *name)
{
	struct grid *self = ((struct media_player_element_part *)iface)->owner;
	if (!name) return E_POINTER;
	return WindowsCreateString(self->class_name, (UINT32)lstrlenW(self->class_name), name);
}
static HRESULT WINAPI media_player_element_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI fake_media_player_query(IInspectable *iface, REFIID iid, void **out)
{
	static int query_trace_gate = -1;
	if (query_trace_gate < 0) {
		char flag[8] = "";
		query_trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_MEDIA_PLAYER_QI", flag, sizeof flag) ? 1 : 0;
	}
	if (query_trace_gate) {
		char line[176];
		wsprintfA(line, "raven-xaml: MediaPlayer QI iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1],
			iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace_note(line);
	}
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &iid_media_player)) {
		*out = iface;
		InterlockedIncrement(&((struct fake_media_player *)iface)->refs);
		return S_OK;
	}
	if (equal_iid(iid, &iid_media_player_source2)) {
		*out = &fake_media_player_source2_instance;
		InterlockedIncrement(&((struct fake_media_player *)iface)->refs);
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI fake_media_player_addref(IInspectable *iface)
{ return InterlockedIncrement(&((struct fake_media_player *)iface)->refs); }
static ULONG WINAPI fake_media_player_release(IInspectable *iface)
{ return InterlockedDecrement(&((struct fake_media_player *)iface)->refs); }
static HRESULT WINAPI fake_media_player_iids(IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(2 * sizeof(**iids));
	if (!*iids) return E_OUTOFMEMORY;
	(*iids)[0] = iid_media_player;
	(*iids)[1] = iid_media_player_source2;
	*count = 2;
	return S_OK;
}
static HRESULT WINAPI fake_media_player_name(IInspectable *iface, HSTRING *name)
{
	static const WCHAR class_name[] = L"Windows.Media.Playback.MediaPlayer";
	(void)iface;
	return name ? WindowsCreateString(class_name, ARRAYSIZE(class_name) - 1, name) : E_POINTER;
}
static HRESULT WINAPI fake_media_player_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI fake_media_player_source2_query(IInspectable *iface, REFIID iid, void **out)
{
	struct fake_media_player *owner = ((struct fake_media_player_source2 *)iface)->owner;
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &iid_media_player))
		*out = &fake_media_player_instance;
	else if (equal_iid(iid, &iid_media_player_source2))
		*out = iface;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&owner->refs);
	return S_OK;
}
static ULONG WINAPI fake_media_player_source2_addref(IInspectable *iface)
{ return InterlockedIncrement(&((struct fake_media_player_source2 *)iface)->owner->refs); }
static ULONG WINAPI fake_media_player_source2_release(IInspectable *iface)
{ return InterlockedDecrement(&((struct fake_media_player_source2 *)iface)->owner->refs); }
static HRESULT WINAPI fake_media_player_source2_get_source(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI fake_media_player_source2_put_source(IInspectable *iface, IInspectable *value)
{ (void)iface; (void)value; return S_OK; }
static const struct fake_media_player_source2_vtbl fake_media_player_source2_table = {
	{fake_media_player_source2_query, fake_media_player_source2_addref, fake_media_player_source2_release,
	 fake_media_player_iids, fake_media_player_name, fake_media_player_trust},
	fake_media_player_source2_get_source, fake_media_player_source2_put_source
};
static struct fake_media_player_source2 fake_media_player_source2_instance = {
	&fake_media_player_source2_table, &fake_media_player_instance
};
static HRESULT WINAPI fake_media_player_noop(IInspectable *iface, ULONG_PTR arg1, ULONG_PTR arg2, ULONG_PTR arg3)
{ (void)iface; (void)arg1; (void)arg2; (void)arg3; return S_OK; }
static HRESULT WINAPI fake_media_player_get_bool(IInspectable *iface, boolean *out)
{ (void)iface; if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI fake_media_player_put_looping(IInspectable *iface, boolean value)
{ (void)iface; (void)value; raven_trace_note("raven-xaml: stub IMediaPlayer IsLoopingEnabled set\n"); return S_OK; }
static HRESULT WINAPI fake_media_player_get_i64(IInspectable *iface, INT64 *out)
{ (void)iface; if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI fake_media_player_get_double(IInspectable *iface, DOUBLE *out)
{ (void)iface; if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI fake_media_player_get_object(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI fake_media_player_add_event(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ (void)iface; (void)handler; if (!token) return E_POINTER; token->value = 1; return S_OK; }
static HRESULT WINAPI fake_media_player_remove_event(IInspectable *iface, EventRegistrationToken token)
{ (void)iface; (void)token; return S_OK; }
static struct fake_media_player_vtbl fake_media_player_table = {
	{fake_media_player_query, fake_media_player_addref, fake_media_player_release,
	 fake_media_player_iids, fake_media_player_name, fake_media_player_trust},
	{
		/* IMediaPlayer: property slots follow IInspectable's six ABI entries. */
		(void *)fake_media_player_get_bool, (void *)fake_media_player_noop,
		(void *)fake_media_player_get_i64, (void *)fake_media_player_get_i64, (void *)fake_media_player_noop,
		(void *)fake_media_player_get_double, (void *)fake_media_player_get_i64,
		(void *)fake_media_player_get_bool, (void *)fake_media_player_get_bool,
		(void *)fake_media_player_get_bool, (void *)fake_media_player_put_looping,
		(void *)fake_media_player_get_bool, (void *)fake_media_player_get_bool, (void *)fake_media_player_noop,
		(void *)fake_media_player_get_double, (void *)fake_media_player_noop,
		(void *)fake_media_player_get_double, (void *)fake_media_player_noop,
		(void *)fake_media_player_get_object,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_add_event, (void *)fake_media_player_remove_event,
		(void *)fake_media_player_noop, (void *)fake_media_player_noop, (void *)fake_media_player_noop
	}
};
static struct fake_media_player fake_media_player_instance = {(const void *)&fake_media_player_table, 1};
static HRESULT WINAPI fake_media_source_query(IInspectable *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &iid_media_source) || equal_iid(iid, &iid_media_source2) ||
		equal_iid(iid, &iid_media_playback_source)) {
		*out = iface;
		InterlockedIncrement(&((struct fake_media_source *)iface)->refs);
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI fake_media_source_addref(IInspectable *iface)
{ return InterlockedIncrement(&((struct fake_media_source *)iface)->refs); }
static ULONG WINAPI fake_media_source_release(IInspectable *iface)
{ return InterlockedDecrement(&((struct fake_media_source *)iface)->refs); }
static HRESULT WINAPI fake_media_source_iids(IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(3 * sizeof(**iids));
	if (!*iids) return E_OUTOFMEMORY;
	(*iids)[0] = iid_media_source;
	(*iids)[1] = iid_media_source2;
	(*iids)[2] = iid_media_playback_source;
	*count = 3;
	return S_OK;
}
static HRESULT WINAPI fake_media_source_name(IInspectable *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(media_source_class, ARRAYSIZE(media_source_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI fake_media_source_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static const IInspectableVtbl fake_media_source_table = {
	fake_media_source_query, fake_media_source_addref, fake_media_source_release,
	fake_media_source_iids, fake_media_source_name, fake_media_source_trust
};
static struct fake_media_source fake_media_source_instance = {&fake_media_source_table, 1};

static HRESULT WINAPI media_source_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	struct media_source_factory *self = (struct media_source_factory *)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &IID_IActivationFactory))
		*out = &self->activation;
	else if (equal_iid(iid, &iid_media_source_statics))
		*out = &self->statics;
	else
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	return S_OK;
}
static ULONG WINAPI media_source_factory_addref(IActivationFactory *iface)
{ return (ULONG)InterlockedIncrement(&((struct media_source_factory *)iface)->refs); }
static ULONG WINAPI media_source_factory_release(IActivationFactory *iface)
{ return (ULONG)InterlockedDecrement(&((struct media_source_factory *)iface)->refs); }
static HRESULT WINAPI media_source_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{ (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI media_source_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(media_source_class, ARRAYSIZE(media_source_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI media_source_factory_trust(IActivationFactory *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI media_source_factory_activate(IActivationFactory *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl media_source_activation_table = {
	media_source_factory_query, media_source_factory_addref, media_source_factory_release,
	media_source_factory_iids, media_source_factory_name, media_source_factory_trust,
	media_source_factory_activate
};
static HRESULT WINAPI media_source_statics_query(IInspectable *iface, REFIID iid, void **out)
{ return media_source_factory_query((IActivationFactory *)&media_source_factory.activation, iid, out); }
static HRESULT WINAPI media_source_statics_addref(IInspectable *iface)
{ return media_source_factory_addref((IActivationFactory *)&media_source_factory.activation); }
static ULONG WINAPI media_source_statics_release(IInspectable *iface)
{ return media_source_factory_release((IActivationFactory *)&media_source_factory.activation); }
static HRESULT WINAPI media_source_statics_iids(IInspectable *iface, ULONG *count, IID **iids)
{ (void)iface; if (!count || !iids) return E_POINTER; *count = 1; *iids = CoTaskMemAlloc(sizeof(**iids)); if (!*iids) return E_OUTOFMEMORY; **iids = iid_media_source_statics; return S_OK; }
static HRESULT WINAPI media_source_statics_name(IInspectable *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(media_source_class, ARRAYSIZE(media_source_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI media_source_statics_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI media_source_statics_unimplemented(IInspectable *iface, void *arg1, void *arg2, void *arg3)
{ (void)iface; (void)arg1; (void)arg2; (void)arg3; return E_NOTIMPL; }
static HRESULT WINAPI media_source_create_from_uri(IInspectable *iface, IInspectable *uri, IInspectable **out)
{
	(void)iface;
	(void)uri;
	if (!out) return E_POINTER;
	*out = (IInspectable *)&fake_media_source_instance;
	IInspectable_AddRef(*out);
	raven_trace_note("raven-xaml: stub MediaSource.CreateFromUri\n");
	return S_OK;
}
static const struct media_source_statics_vtbl media_source_statics_table = {
	{media_source_statics_query, media_source_statics_addref, media_source_statics_release,
	 media_source_statics_iids, media_source_statics_name, media_source_statics_trust},
	{
		(void *)media_source_statics_unimplemented, (void *)media_source_statics_unimplemented,
		(void *)media_source_statics_unimplemented, (void *)media_source_statics_unimplemented,
		(void *)media_source_statics_unimplemented, (void *)media_source_statics_unimplemented,
		(void *)media_source_statics_unimplemented, (void *)media_source_create_from_uri
	}
};
static struct media_source_factory media_source_factory = {
	{&media_source_activation_table}, {(const IInspectableVtbl *)&media_source_statics_table}, 1
};
static HRESULT WINAPI media_player_get_source(IInspectable *iface, IInspectable **out)
{ (void)iface; raven_trace_note("raven-xaml: MediaPlayerElement Source getter\n"); if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI media_player_get_controls(IInspectable *iface, IInspectable **out)
{ (void)iface; raven_trace_note("raven-xaml: MediaPlayerElement TransportControls getter\n"); if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI media_player_get_poster(IInspectable *iface, IInspectable **out)
{ (void)iface; raven_trace_note("raven-xaml: MediaPlayerElement PosterSource getter\n"); if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI media_player_get_player(IInspectable *iface, IInspectable **out)
{ (void)iface; raven_trace_note("raven-xaml: MediaPlayerElement MediaPlayer getter\n"); if (!out) return E_POINTER; *out = (IInspectable *)&fake_media_player_instance; IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI media_player_put_object(IInspectable *iface, IInspectable *value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI media_player_get_bool(IInspectable *iface, boolean *out)
{ (void)iface; if (!out) return E_POINTER; *out = FALSE; return S_OK; }
static HRESULT WINAPI media_player_put_bool(IInspectable *iface, boolean value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT WINAPI media_player_get_stretch(IInspectable *iface, INT32 *out)
{ (void)iface; if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI media_player_put_stretch(IInspectable *iface, INT32 value)
{ (void)iface; (void)value; return S_OK; }
static const struct media_player_element_vtbl media_player_element_table = {
	{media_player_element_query, media_player_element_addref, media_player_element_release,
	 media_player_element_iids, media_player_element_name, media_player_element_trust},
	{(void *)media_player_get_source, (void *)media_player_put_object,
	 (void *)media_player_get_controls, (void *)media_player_put_object,
	 (void *)media_player_get_bool, (void *)media_player_put_bool,
	 (void *)media_player_get_poster, (void *)media_player_put_object,
	 (void *)media_player_get_stretch, (void *)media_player_put_stretch,
	 (void *)media_player_get_bool, (void *)media_player_put_bool,
	 (void *)media_player_get_bool, (void *)media_player_put_bool,
	 (void *)media_player_get_player, (void *)media_player_put_object}
};

static HRESULT WINAPI media_player_factory_query(IInspectable *iface, REFIID iid, void **out)
{
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) || equal_iid(iid, &iid_media_player_element_factory)) {
		*out = (void *)&media_player_element_factory;
		return S_OK;
	}
	return E_NOINTERFACE;
}
static ULONG WINAPI media_player_factory_addref(IInspectable *iface) { (void)iface; return 2; }
static ULONG WINAPI media_player_factory_release(IInspectable *iface) { (void)iface; return 1; }
static HRESULT WINAPI media_player_factory_iids(IInspectable *iface, ULONG *count, IID **iids)
{ (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI media_player_factory_name(IInspectable *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(media_player_element_class, ARRAYSIZE(media_player_element_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI media_player_factory_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI media_player_factory_create(IInspectable *iface, IInspectable *base, IInspectable **inner, IInspectable **out)
{
	struct grid *element;
	(void)iface;
	raven_trace_note("raven-xaml: MediaPlayerElement CreateInstance\n");
	if (!out) return E_POINTER;
	*out = NULL;
	if (inner) *inner = NULL;
	if (base) return E_NOINTERFACE;
	element = create_grid_shape(grid_shape_media_player);
	if (!element) return E_OUTOFMEMORY;
	*out = (IInspectable *)&element->media_player;
	return S_OK;
}
static const struct media_player_element_factory_vtbl media_player_factory_table = {
	{media_player_factory_query, media_player_factory_addref, media_player_factory_release,
	 media_player_factory_iids, media_player_factory_name, media_player_factory_trust},
	media_player_factory_create
};
static const struct media_player_element_factory_part media_player_element_factory = {(const IInspectableVtbl *)&media_player_factory_table};

static ULONG grid_addref(struct grid *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG grid_release(struct grid *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name)
			WindowsDeleteString(self->name);
		if (self->image_uri)
			WindowsDeleteString(self->image_uri);
		if (self->image_source)
			IInspectable_Release(self->image_source);
		if (self->image_pixels)
			HeapFree(GetProcessHeap(), 0, self->image_pixels);
		if (self->children)
			vector_release(self->children);
		if (self->rows)
			vector_release(self->rows);
		if (self->columns)
			vector_release(self->columns);
		if (self->groups)
			vector_release(self->groups);
		if (self->background)
			self->background->lpVtbl->Release(self->background);
		if (self->splitview_content)
			IInspectable_Release(self->splitview_content);
		if (self->splitview_pane)
			IInspectable_Release(self->splitview_pane);
		if (self->template_value)
			IInspectable_Release(self->template_value);
		if (self->border_child)
			IInspectable_Release(self->border_child);
		if (self->listview_footer)
			IInspectable_Release(self->listview_footer);
		if (self->listview_footer_template)
			IInspectable_Release(self->listview_footer_template);
		if (self->listview_footer_transitions)
			IInspectable_Release(self->listview_footer_transitions);
		if (self->selected_item)
			IInspectable_Release(self->selected_item);
		if (self->selected_value)
			IInspectable_Release(self->selected_value);
		if (self->synchronized_with_current_item)
			IInspectable_Release(self->synchronized_with_current_item);
		if (self->selected_value_path)
			WindowsDeleteString(self->selected_value_path);
		if (self->stroke)
			self->stroke->lpVtbl->Release(self->stroke);
		if (self->style)
			self->style->lpVtbl->Release(self->style);
		if (self->resources)
			self->resources->lpVtbl->Release(self->resources);
		if (self->data_context)
			IInspectable_Release(self->data_context);
		for (unsigned i = 0; i < 4; ++i) {
			raven_event_close(&self->framework_events[i]);
			DeleteCriticalSection(&self->framework_events[i].lock);
		}
		raven_event_close(&self->splitview_pane_closing);
		DeleteCriticalSection(&self->splitview_pane_closing.lock);
		raven_event_close(&self->splitview_pane_closed);
		DeleteCriticalSection(&self->splitview_pane_closed.lock);
		raven_event_close(&self->splitview_pane_opening);
		DeleteCriticalSection(&self->splitview_pane_opening.lock);
		raven_event_close(&self->splitview_pane_opened);
		DeleteCriticalSection(&self->splitview_pane_opened.lock);
		raven_event_close(&self->listview_container_content_changing);
		DeleteCriticalSection(&self->listview_container_content_changing.lock);
		raven_event_close(&self->selector_selection_changed);
		DeleteCriticalSection(&self->selector_selection_changed.lock);
		for (unsigned i = 0; i < 2; ++i) {
			raven_event_close(&self->listview_events[i]);
			DeleteCriticalSection(&self->listview_events[i].lock);
		}
		for (unsigned i = 0; i < 5; ++i) {
			raven_event_close(&self->ui_element4_events[i]);
			DeleteCriticalSection(&self->ui_element4_events[i].lock);
		}
		for (unsigned i = 0; i < 4; ++i) {
			raven_event_close(&self->ui_element7_events[i]);
			DeleteCriticalSection(&self->ui_element7_events[i].lock);
		}
		element_ui_release(&self->ui);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI grid_row_definitions(grid1 *iface, uint64_t out)
{
	struct grid *self = ((struct grid1_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	InterlockedIncrement(&self->rows->refs);
	*(void **)(uintptr_t)out = self->rows;
	return S_OK;
}

static HRESULT WINAPI grid_column_definitions(grid1 *iface, uint64_t out)
{
	struct grid *self = ((struct grid1_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	InterlockedIncrement(&self->columns->refs);
	*(void **)(uintptr_t)out = self->columns;
	return S_OK;
}

static HRESULT WINAPI panel_children(panel1 *iface, uint64_t out)
{
	struct grid *self = ((struct panel_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	InterlockedIncrement(&self->children->refs);
	*(void **)(uintptr_t)out = self->children;
	return S_OK;
}

static HRESULT WINAPI panel_background(panel1 *iface, uint64_t out)
{
	struct grid *self = ((struct panel_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->background;
	if (self->background)
		self->background->lpVtbl->AddRef(self->background);
	return S_OK;
}

/* Panel.Background takes a Brush; the composition colour brush is the brush the engine can read a colour from today, so a
 * brush of that kind fills the panel and any other brush is stored without effect until the media brushes arrive. The
 * engine SolidColorBrush the theme dictionaries build reads through the same colour reader, so a dictionary brush fills
 * the panel too. */
static HRESULT WINAPI panel_put_background(panel1 *iface, uint64_t value)
{
	struct grid *self = ((struct panel_part *)iface)->owner;
	IInspectable *brush = (IInspectable *)(uintptr_t)value;
	COLORREF color = 0;
	BYTE alpha = 0;
	if (brush) {
		__x_ABI_CWindows_CUI_CColor read;
		if (raven_solid_brush_get_color(brush, &read) != S_OK) {
			__x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush *color_brush = NULL;
			if (SUCCEEDED(brush->lpVtbl->QueryInterface(brush,
				&IID___x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush, (void **)&color_brush)) && color_brush) {
				if (color_brush->lpVtbl->get_Color(color_brush, &read) == S_OK) {
					color = RGB(read.R, read.G, read.B);
					alpha = read.A;
				}
				color_brush->lpVtbl->Release(color_brush);
			}
		} else {
			color = RGB(read.R, read.G, read.B);
			alpha = read.A;
		}
		brush->lpVtbl->AddRef(brush);
	}
	if (self->background)
		self->background->lpVtbl->Release(self->background);
	self->background = brush;
	self->color = color;
	self->alpha = alpha;
	raven_render_changed();
	return S_OK;
}

STUB1(panel1, panel_items_host)
STUB1(panel1, panel_transitions)
STUB1_SET(panel1, panel_put_transitions)

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIGridVtbl grid1_table = {
	.QueryInterface = gridp_query,
	.AddRef = gridp_addref,
	.Release = gridp_release,
	.GetIids = gridp_iids,
	.GetRuntimeClassName = gridp_name,
	.GetTrustLevel = gridp_trust,
	.get_RowDefinitions = grid_row_definitions,
	.get_ColumnDefinitions = grid_column_definitions,
};

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIPanelVtbl panel_table = {
	.QueryInterface = panelp_query,
	.AddRef = panelp_addref,
	.Release = panelp_release,
	.GetIids = panelp_iids,
	.GetRuntimeClassName = panelp_name,
	.GetTrustLevel = panelp_trust,
	.get_Children = panel_children,
	.get_Background = panel_background,
	.put_Background = panel_put_background,
	.get_IsItemsHost = panel_items_host,
	.get_ChildrenTransitions = panel_transitions,
	.put_ChildrenTransitions = panel_put_transitions,
};

static const WCHAR border_class[] = L"Windows.UI.Xaml.Controls.Border";
static const WCHAR stackpanel_class[] = L"Windows.UI.Xaml.Controls.StackPanel";
static const WCHAR panel_class[] = L"Windows.UI.Xaml.Controls.Panel";
static const WCHAR image_class[] = L"Windows.UI.Xaml.Controls.Image";
static const WCHAR rectangle_class[] = L"Windows.UI.Xaml.Shapes.Rectangle";
static const WCHAR ellipse_class[] = L"Windows.UI.Xaml.Shapes.Ellipse";

static struct grid *create_grid_shape(enum grid_shape shape)
{
	static const WCHAR *const names[] = {
		[grid_shape_grid] = NULL, /* the grid keeps its own class constant */
		[grid_shape_splitview] = splitview_class,
		[grid_shape_border] = border_class,
		[grid_shape_panel] = panel_class,
		[grid_shape_stackpanel] = stackpanel_class,
		[grid_shape_image] = image_class,
		[grid_shape_media_player] = media_player_element_class,
		[grid_shape_rectangle] = rectangle_class,
		[grid_shape_ellipse] = ellipse_class,
		[grid_shape_items_repeater] = items_repeater_class,
		[grid_shape_listview] = listview_class,
		[grid_shape_gridview] = gridview_class,
	};
	const WCHAR *class_name = shape == grid_shape_grid ? grid_class : names[shape];
	struct grid *grid = ALLOC(sizeof *grid);
	if (!grid)
		return NULL;
	grid->first.lpVtbl = &grid1_table;
	grid->first.owner = grid;
	grid->panel.lpVtbl = &panel_table;
	grid->panel.owner = grid;
	element_ui_init(&grid->ui, grid, (element_query_function)grid_query_any, (element_reference_function)grid_addref,
		(element_reference_function)grid_release, class_name);
	grid->class_name = class_name;
	grid->shape = shape;
	for (unsigned i = 0; i < 4; ++i)
		InitializeCriticalSection(&grid->framework_events[i].lock);
	InitializeCriticalSection(&grid->splitview_pane_closing.lock);
	InitializeCriticalSection(&grid->splitview_pane_closed.lock);
	InitializeCriticalSection(&grid->splitview_pane_opening.lock);
	InitializeCriticalSection(&grid->splitview_pane_opened.lock);
	InitializeCriticalSection(&grid->listview_container_content_changing.lock);
	InitializeCriticalSection(&grid->selector_selection_changed.lock);
	for (unsigned i = 0; i < 2; ++i)
		InitializeCriticalSection(&grid->listview_events[i].lock);
	for (unsigned i = 0; i < 5; ++i)
		InitializeCriticalSection(&grid->ui_element4_events[i].lock);
	for (unsigned i = 0; i < 4; ++i)
		InitializeCriticalSection(&grid->ui_element7_events[i].lock);
	grid->framework.lpVtbl = &grid_framework_table;
	grid->framework.owner = grid;
	grid->splitview.lpVtbl = &splitview_table;
	grid->splitview.owner = grid;
	grid->splitview2.lpVtbl = &splitview2_table;
	grid->splitview2.owner = grid;
	grid->splitview3.lpVtbl = &splitview3_table;
	grid->splitview3.owner = grid;
	grid->splitview_control.lpVtbl = &splitview_control_table;
	grid->splitview_control.owner = grid;
	grid->listview.lpVtbl = &listview_table;
	grid->listview.owner = grid;
	grid->items_control.lpVtbl = (const void *)&items_control_table;
	grid->items_control.owner = grid;
	grid->item_container_mapping.lpVtbl = (const void *)&item_container_mapping_table;
	grid->item_container_mapping.owner = grid;
	grid->item_container_generator.lpVtbl = (const void *)&item_container_generator_table;
	grid->item_container_generator.owner = grid;
	grid->listview_base.lpVtbl = &listview_base_table;
	grid->listview_base.owner = grid;
	grid->listview_base2.lpVtbl = &listview_base2_table;
	grid->listview_base2.owner = grid;
	grid->selector.lpVtbl = (const void *)&grid_selector_table;
	grid->selector.owner = grid;
	grid->ui_element4.lpVtbl = &ui_element4_table;
	grid->ui_element4.owner = grid;
	grid->ui_element7.lpVtbl = (const void *)&grid_ui_element7_table;
	grid->ui_element7.owner = grid;
	grid->media_player.lpVtbl = (const IInspectableVtbl *)&media_player_element_table;
	grid->media_player.owner = grid;
	raven_tracker_part_init(&grid->tracker, grid, &grid->refs,
		(raven_weak_query_fn)grid_query_any);
	grid->horizontal_alignment = grid->vertical_alignment = 3; /* Stretch */
	grid->orientation = 0; /* Vertical */
	grid->selected_index = -1;
	grid->refs = 1;
	grid->children = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	grid->rows = create_children(&IID___FIVector_1_RowDefinition, row_vector_class_name, TRUE);
	grid->columns = create_children(&IID___FIVector_1_ColumnDefinition, column_vector_class_name, TRUE);
	grid->groups = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	if (!grid->children || !grid->rows || !grid->columns || !grid->groups) {
		if (grid->children)
			vector_release(grid->children);
		if (grid->rows)
			vector_release(grid->rows);
		if (grid->columns)
			vector_release(grid->columns);
		if (grid->groups)
			vector_release(grid->groups);
		FREE(grid);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return grid;
}

static struct grid *create_grid(void)
{
	return create_grid_shape(grid_shape_grid);
}

/* TextBlock */

struct textblock;
typedef struct selector_face selector_face;
struct selector_vtbl {
	HRESULT (WINAPI *QueryInterface)(selector_face *, REFIID, void **);
	ULONG (WINAPI *AddRef)(selector_face *);
	ULONG (WINAPI *Release)(selector_face *);
	HRESULT (WINAPI *GetIids)(selector_face *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(selector_face *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(selector_face *, TrustLevel *);
	HRESULT (WINAPI *get_SelectedIndex)(selector_face *, uint64_t);
	HRESULT (WINAPI *put_SelectedIndex)(selector_face *, INT32);
	HRESULT (WINAPI *get_SelectedItem)(selector_face *, uint64_t);
	HRESULT (WINAPI *put_SelectedItem)(selector_face *, IInspectable *);
	HRESULT (WINAPI *get_SelectedValue)(selector_face *, uint64_t);
	HRESULT (WINAPI *put_SelectedValue)(selector_face *, IInspectable *);
	HRESULT (WINAPI *get_SelectedValuePath)(selector_face *, uint64_t);
	HRESULT (WINAPI *put_SelectedValuePath)(selector_face *, HSTRING);
	HRESULT (WINAPI *get_IsSynchronizedWithCurrentItem)(selector_face *, uint64_t);
	HRESULT (WINAPI *put_IsSynchronizedWithCurrentItem)(selector_face *, IInspectable *);
	HRESULT (WINAPI *add_SelectionChanged)(selector_face *, IUnknown *, uint64_t);
	HRESULT (WINAPI *remove_SelectionChanged)(selector_face *, uint64_t);
};
struct selector_face { const struct selector_vtbl *lpVtbl; struct textblock *owner; };

struct textblock_framework_part { const void *lpVtbl; struct textblock *owner; };
struct textblock_framework_vtbl { IInspectableVtbl inspectable; void *slots[47]; };
static const struct textblock_framework_vtbl textblock_framework_table;
struct textblock_control_part { const control1_vtbl *lpVtbl; struct textblock *owner; };
static const control1_vtbl textblock_control_table;
struct menu_flyout_item3_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
struct menu_flyout_item3_vtbl { IInspectableVtbl inspectable; HRESULT (STDMETHODCALLTYPE *get_KeyboardAcceleratorTextOverride)(struct menu_flyout_item3_part *, HSTRING *); HRESULT (STDMETHODCALLTYPE *put_KeyboardAcceleratorTextOverride)(struct menu_flyout_item3_part *, HSTRING); HRESULT (STDMETHODCALLTYPE *get_TemplateSettings)(struct menu_flyout_item3_part *, IInspectable **); };
static const struct menu_flyout_item3_vtbl menu_flyout_item3_table;
struct menu_flyout_item2_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
struct menu_flyout_item2_vtbl { IInspectableVtbl inspectable; HRESULT (STDMETHODCALLTYPE *get_Icon)(struct menu_flyout_item2_part *, IInspectable **); HRESULT (STDMETHODCALLTYPE *put_Icon)(struct menu_flyout_item2_part *, IInspectable *); };
static const struct menu_flyout_item2_vtbl menu_flyout_item2_table;
struct menu_flyout_item_base_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
static const IInspectableVtbl menu_flyout_item_base_table;
typedef struct menu_flyout_item_part menu_flyout_item_part;
struct menu_flyout_item_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *get_Text)(menu_flyout_item_part *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *put_Text)(menu_flyout_item_part *, HSTRING);
	HRESULT (STDMETHODCALLTYPE *get_Command)(menu_flyout_item_part *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_Command)(menu_flyout_item_part *, IInspectable *);
	HRESULT (STDMETHODCALLTYPE *get_CommandParameter)(menu_flyout_item_part *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_CommandParameter)(menu_flyout_item_part *, IInspectable *);
	HRESULT (STDMETHODCALLTYPE *add_Click)(menu_flyout_item_part *, IUnknown *, EventRegistrationToken *);
	HRESULT (STDMETHODCALLTYPE *remove_Click)(menu_flyout_item_part *, EventRegistrationToken);
};
struct menu_flyout_item_part { const struct menu_flyout_item_vtbl *lpVtbl; struct textblock *owner; };
static const struct menu_flyout_item_vtbl menu_flyout_item_table;
struct menu_flyout_subitem_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
struct menu_flyout_subitem_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *get_Items)(struct menu_flyout_subitem_part *, void **);
	HRESULT (STDMETHODCALLTYPE *get_Text)(struct menu_flyout_subitem_part *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *put_Text)(struct menu_flyout_subitem_part *, HSTRING);
};
static const struct menu_flyout_subitem_vtbl menu_flyout_subitem_table;
struct menu_flyout_subitem2_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
struct menu_flyout_subitem2_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *get_Icon)(struct menu_flyout_subitem2_part *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_Icon)(struct menu_flyout_subitem2_part *, IInspectable *);
};
static const struct menu_flyout_subitem2_vtbl menu_flyout_subitem2_table;
struct toggle_menu_flyout_item_part { const IInspectableVtbl *lpVtbl; struct textblock *owner; };
struct toggle_menu_flyout_item_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (STDMETHODCALLTYPE *get_IsChecked)(struct toggle_menu_flyout_item_part *, boolean *);
	HRESULT (STDMETHODCALLTYPE *put_IsChecked)(struct toggle_menu_flyout_item_part *, boolean);
};
static const struct toggle_menu_flyout_item_vtbl toggle_menu_flyout_item_table;
struct autosuggestbox_part { const void *lpVtbl; struct textblock *owner; };
struct autosuggestbox_vtbl { IInspectableVtbl inspectable; void *slots[22]; };
static const struct autosuggestbox_vtbl autosuggestbox_table;
struct autosuggest_control_part { const void *lpVtbl; struct textblock *owner; };
struct autosuggest_control_vtbl { IInspectableVtbl inspectable; void *slots[41]; };
static const struct autosuggest_control_vtbl autosuggest_control_table;
struct ui_element7_part { const void *lpVtbl; struct textblock *owner; };
struct ui_element7_vtbl { IInspectableVtbl inspectable; void *slots[10]; };
static const struct ui_element7_vtbl ui_element7_table;

struct textblock {
	const __x_ABI_CWindows_CUI_CXaml_CControls_CITextBlockVtbl *lpVtbl;
	struct textblock_framework_part framework;
	struct textblock_control_part control;
	struct menu_flyout_item2_part menu_flyout_item2;
	struct menu_flyout_item_base_part menu_flyout_item_base;
	struct menu_flyout_item3_part menu_flyout_item3;
	menu_flyout_item_part menu_flyout_item;
	struct menu_flyout_subitem_part menu_flyout_subitem;
	struct menu_flyout_subitem2_part menu_flyout_subitem2;
	struct toggle_menu_flyout_item_part toggle_menu_flyout_item;
	struct autosuggestbox_part autosuggestbox;
	struct autosuggest_control_part autosuggest_control;
	struct ui_element7_part ui_element7;
	struct menu_flyout_part menu_flyout;
	struct flyout_part flyout;
	struct flyout_base_part flyout_base;
	struct element_ui ui;
	LONG refs;
	HSTRING name, text;
	boolean toggle_menu_flyout_item_is_checked;
	const WCHAR *runtime_class_name;
	IInspectable *data_context;
	/* FrameworkElement event handlers stay attached for the lifetime of the element. */
	struct raven_event_list framework_events[4];
	/* FontSize in DIPs (the UWP default is 14) and the Foreground colour, which accepts a composition colour brush the
	 * way Panel.Background does plus the compiled colour-name path. The XAML default foreground is black — the light
	 * theme's SystemControlForegroundBaseHighBrush over a light background — and the CPU presentation clears the window
	 * to black, so a fixture checking pixels sets an explicit Foreground. */
	float font_size;
	INT32 character_spacing;
	uint64_t control_font_weight, control_font_style, control_font_stretch;
	uint64_t control_is_tab_stop, control_is_enabled, control_tab_index, control_tab_navigation;
	uint64_t control_horizontal_content_alignment, control_vertical_content_alignment;
	IInspectable *control_font_family, *control_template, *control_background, *control_border_brush;
	struct raven_event_list control_is_enabled_changed;
	UINT32 horizontal_alignment, vertical_alignment;
	struct element_thickness margin;
	COLORREF foreground;
	BYTE foreground_alpha;
	IInspectable *foreground_brush;
	/* The Style the element was given (an owned reference); put_Style applied its setters into the fields above at the
	 * put, so the reference records what was applied rather than overriding the own state at read time. */
	IInspectable *style;
	IInspectable *flyout_content;
	IInspectable *menu_flyout_item_command;
	IInspectable *menu_flyout_item_command_parameter;
	IInspectable *menu_flyout_item_icon;
	struct children_vector *menu_flyout_subitems;
	IInspectable *menu_flyout_item_template_settings;
	HSTRING menu_flyout_item_keyboard_accelerator_text;
	struct raven_event_list menu_flyout_item_click;
	IInspectable *resources;
	IInspectable *menu_items;
	/* TextBlock.Inlines is an IVector-shaped collection; the XBF loader appends through its generic vector ABI. */
	struct children_vector *inlines;
	HSTRING inline_text_cache;
	BOOL hyperlink;
	BOOL combobox;
	IInspectable *combobox_template;
	struct selector_face selector;
	INT32 selected_index;
	IInspectable *selected_item, *selected_value, *synchronized_with_current_item;
	HSTRING selected_value_path;
	struct raven_tracker_part tracker;
	struct raven_event_list autosuggest_suggestion_chosen;
	struct raven_event_list autosuggest_text_changed;
	struct raven_event_list ui_character_received, ui_process_keyboard_accelerators;
	struct raven_event_list ui_preview_key_down, ui_preview_key_up;
	double autosuggest_max_suggestion_height;
	BOOL autosuggest_is_list_open, autosuggest_update_text_on_select, autosuggest_auto_maximize;
	HSTRING autosuggest_text_member_path, autosuggest_placeholder_text;
	IInspectable *autosuggest_header, *autosuggest_textbox_style;
	/* The attached Grid.Row and Grid.Column this element was given; children without them lay out at cell (0, 0). The spans
	 * sit beside them in the same order the store selector uses; a child without a span reads back one track. */
	UINT32 row, column;
	UINT32 row_span, column_span;
};

/* The small Inline.Run face used by compiled pages. Run is a TextElement rather than a UIElement, but its default
 * interface is independent and its Text property is enough for TextBlock.Inlines and page connection fields. */
typedef struct run_iface run_iface;
struct run_iface { const struct run_vtbl *lpVtbl; };
struct run_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(run_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(run_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(run_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(run_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(run_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(run_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_Text)(run_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *put_Text)(run_iface *, HSTRING);
	HRESULT (STDMETHODCALLTYPE *get_FlowDirection)(run_iface *, int32_t *);
	HRESULT (STDMETHODCALLTYPE *put_FlowDirection)(run_iface *, int32_t);
};
struct inline_run { run_iface iface; LONG refs; HSTRING text; int32_t flow_direction; struct children_vector *owner; };
static const IID iid_inline_run = {0x59553c83, 0x0e14, 0x49bd, {0xb8,0x4b,0xc5,0x26,0xf3,0x03,0x43,0x49}};
static const IID iid_inline_hyperlink = {0x0fe2363b, 0x14e9, 0x4152, {0x9e,0x58,0x5a,0xea,0x5b,0x21,0xf0,0x8d}};
static const IID iid_combo_box = {0xb9a8d05c, 0xac97, 0x47f1, {0xa5,0xf4,0x3f,0x9f,0x4d,0x4b,0x11,0x6c}};
static const IID iid_control_template = {0xefd2418e, 0x41e0, 0x48bb, {0x8b,0x82,0x91,0xed,0xa1,0xba,0x3f,0xe2}};
static const IID iid_data_template = {0x9910aec7, 0x8ab5, 0x4118, {0x9b,0xc6,0x09,0xf4,0x5a,0x35,0x07,0x3d}};

/* Minimal IDataTemplate for compiled page resources. The welcome page's XBF creates an empty data template
 * before its deferred content; retaining a real IDataTemplate face lets the stream continue without fabricating
 * a UIElement for content the page does not instantiate at startup. */
typedef struct data_template_iface data_template_iface;
struct data_template_vtbl {
	HRESULT (WINAPI *QueryInterface)(data_template_iface *, REFIID, void **);
	ULONG (WINAPI *AddRef)(data_template_iface *);
	ULONG (WINAPI *Release)(data_template_iface *);
	HRESULT (WINAPI *GetIids)(data_template_iface *, ULONG *, IID **);
	HRESULT (WINAPI *GetRuntimeClassName)(data_template_iface *, HSTRING *);
	HRESULT (WINAPI *GetTrustLevel)(data_template_iface *, TrustLevel *);
	HRESULT (WINAPI *LoadContent)(data_template_iface *, IInspectable **);
};
struct data_template_iface { const struct data_template_vtbl *lpVtbl; LONG refs; IInspectable *root; };
static HRESULT WINAPI data_template_query(data_template_iface *self, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) && !equal_iid(iid, &iid_data_template)) return E_NOINTERFACE;
	InterlockedIncrement(&self->refs); *out = self; return S_OK;
}
static ULONG WINAPI data_template_addref(data_template_iface *self) { return (ULONG)InterlockedIncrement(&self->refs); }
static ULONG WINAPI data_template_release(data_template_iface *self)
{
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { if (self->root) IInspectable_Release(self->root); FREE(self); InterlockedDecrement(&raven_xaml_objects); }
	return (ULONG)refs;
}
static HRESULT WINAPI data_template_iids(data_template_iface *self, ULONG *count, IID **iids)
{
	(void)self;
	if (!count || !iids) return E_POINTER;
	IID *values = HeapAlloc(GetProcessHeap(), 0, sizeof *values);
	if (!values) return E_OUTOFMEMORY;
	*values = iid_data_template; *count = 1; *iids = values; return S_OK;
}
static HRESULT WINAPI data_template_name(data_template_iface *self, HSTRING *name)
{ (void)self; if (!name) return E_POINTER; return WindowsCreateString(L"Windows.UI.Xaml.DataTemplate", (UINT32)lstrlenW(L"Windows.UI.Xaml.DataTemplate"), name); }
static HRESULT WINAPI data_template_trust(data_template_iface *self, TrustLevel *level)
{ (void)self; return inspectable_trust(level); }
static HRESULT WINAPI data_template_load_content(data_template_iface *self, IInspectable **out)
{ if (!out) return E_POINTER; *out = self->root; if (self->root) IInspectable_AddRef(self->root); return S_OK; }
static const struct data_template_vtbl data_template_table = {
	data_template_query, data_template_addref, data_template_release, data_template_iids,
	data_template_name, data_template_trust, data_template_load_content,
};
HRESULT raven_xaml_data_template_create(IInspectable **out)
{
	if (!out) return E_POINTER;
	struct data_template_iface *self = ALLOC(sizeof *self);
	if (!self) return E_OUTOFMEMORY;
	self->lpVtbl = &data_template_table; self->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	*out = (IInspectable *)self;
	return S_OK;
}
int raven_xaml_object_is_data_template(IInspectable *object)
{
	void *face = NULL;
	if (!object || FAILED(IInspectable_QueryInterface(object, &iid_data_template, &face)) || !face) return 0;
	int result = ((data_template_iface *)face)->lpVtbl == &data_template_table;
	IUnknown_Release((IUnknown *)face);
	return result;
}
HRESULT raven_xaml_data_template_put_root(IInspectable *object, IInspectable *root)
{
	data_template_iface *self = NULL;
	if (!object || FAILED(IInspectable_QueryInterface(object, &iid_data_template, (void **)&self)) || !self) return E_INVALIDARG;
	if (self->lpVtbl != &data_template_table) { self->lpVtbl->Release(self); return E_INVALIDARG; }
	if (root) IInspectable_AddRef(root);
	if (self->root) IInspectable_Release(self->root);
	self->root = root;
	self->lpVtbl->Release(self);
	return S_OK;
}

static HRESULT WINAPI run_query(run_iface *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) && !equal_iid(iid, &iid_inline_run)) return E_NOINTERFACE;
	InterlockedIncrement(&((struct inline_run *)iface)->refs);
	*out = iface;
	return S_OK;
}
static ULONG WINAPI run_addref(run_iface *iface) { return (ULONG)InterlockedIncrement(&((struct inline_run *)iface)->refs); }
static ULONG WINAPI run_release(run_iface *iface)
{
	struct inline_run *self = (struct inline_run *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) { if (self->text) WindowsDeleteString(self->text); FREE(self); InterlockedDecrement(&raven_xaml_objects); }
	return (ULONG)refs;
}
static HRESULT WINAPI run_iids(run_iface *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI run_name(run_iface *iface, HSTRING *name)
{
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(run_class, (UINT32)lstrlenW(run_class), name);
}
static HRESULT WINAPI run_trust(run_iface *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI run_get_text(run_iface *iface, HSTRING *out)
{
	struct inline_run *self = (struct inline_run *)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	return self->text ? WindowsDuplicateString(self->text, out) : S_OK;
}
static HRESULT WINAPI run_put_text(run_iface *iface, HSTRING text)
{
	struct inline_run *self = (struct inline_run *)iface;
	HSTRING copy = NULL;
	static volatile LONG trace_count;
	if (InterlockedIncrement(&trace_count) <= 40) {
		UINT32 length = 0;
		const WCHAR *value = text ? WindowsGetStringRawBuffer(text, &length) : NULL;
		char note[512];
		wsprintfA(note, "raven-xaml: Run put_Text target=%p length=%lu value='%ls'\n", self, (unsigned long)length, value ? value : L"");
		raven_trace_note(note);
	}
	if (text && FAILED(WindowsDuplicateString(text, &copy))) return E_OUTOFMEMORY;
	if (self->text) WindowsDeleteString(self->text);
	self->text = copy;
	if (self->owner)
		inline_vector_changed(self->owner, NULL);
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI run_get_flow(run_iface *iface, int32_t *out)
{
	if (!out) return E_POINTER;
	*out = ((struct inline_run *)iface)->flow_direction;
	return S_OK;
}
static HRESULT WINAPI run_put_flow(run_iface *iface, int32_t value)
{
	((struct inline_run *)iface)->flow_direction = value;
	return S_OK;
}
static const struct run_vtbl run_table = {run_query, run_addref, run_release, run_iids, run_name, run_trust,
	run_get_text, run_put_text, run_get_flow, run_put_flow};
struct inline_text_buffer { WCHAR *data; UINT32 length, capacity; };
static HRESULT inline_text_append(struct inline_text_buffer *buffer, const WCHAR *text, UINT32 length)
{
	if (!length) return S_OK;
	if (length > UINT32_MAX - buffer->length - 1) return E_OUTOFMEMORY;
	const UINT32 needed = buffer->length + length + 1;
	if (needed > buffer->capacity) {
		UINT32 capacity = buffer->capacity ? buffer->capacity : 32;
		while (capacity < needed && capacity <= UINT32_MAX / 2) capacity *= 2;
		if (capacity < needed) capacity = needed;
		WCHAR *data = buffer->data ? HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, buffer->data,
			(size_t)capacity * sizeof *data) : ALLOC((size_t)capacity * sizeof *data);
		if (!data) return E_OUTOFMEMORY;
		buffer->data = data;
		buffer->capacity = capacity;
	}
	memcpy(buffer->data + buffer->length, text, (size_t)length * sizeof *text);
	buffer->length += length;
	buffer->data[buffer->length] = 0;
	return S_OK;
}
static HRESULT textblock_append_inlines(struct textblock *self, struct inline_text_buffer *buffer, unsigned depth)
{
	if (!self || !self->inlines || depth > 16) return S_OK;
	for (UINT32 i = 0; i < self->inlines->count; ++i) {
		IInspectable *item = (IInspectable *)self->inlines->items[i];
		void *face = NULL;
		if (SUCCEEDED(item->lpVtbl->QueryInterface(item, &iid_inline_run, &face)) && face) {
			struct inline_run *run = face;
			if (run->text) {
				UINT32 length = 0;
				const WCHAR *text = WindowsGetStringRawBuffer(run->text, &length);
				HRESULT hr = inline_text_append(buffer, text, length);
				run_release(&run->iface);
				if (FAILED(hr)) return hr;
			} else run_release(&run->iface);
			continue;
		}
		face = NULL;
		if (SUCCEEDED(item->lpVtbl->QueryInterface(item, &iid_inline_hyperlink, &face)) && face) {
			HRESULT hr = textblock_append_inlines((struct textblock *)face, buffer, depth + 1);
			((IInspectable *)face)->lpVtbl->Release((IInspectable *)face);
			if (FAILED(hr)) return hr;
		}
	}
	return S_OK;
}
static void textblock_refresh_inline_cache(struct textblock *self)
{
	struct inline_text_buffer buffer = {0};
	if (!self) return;
	if (FAILED(textblock_append_inlines(self, &buffer, 0))) {
		if (buffer.data) FREE(buffer.data);
		return;
	}
	HSTRING text = NULL;
	if (buffer.length) WindowsCreateString(buffer.data, buffer.length, &text);
	if (buffer.data) FREE(buffer.data);
	if (self->inline_text_cache) WindowsDeleteString(self->inline_text_cache);
	self->inline_text_cache = text;
	raven_render_changed();
}
static void inline_vector_changed(struct children_vector *vector, ui_element *value)
{
	if (!vector) return;
	if (value) {
		void *face = NULL;
		if (SUCCEEDED(((IInspectable *)value)->lpVtbl->QueryInterface((IInspectable *)value, &iid_inline_run, &face)) && face) {
			((struct inline_run *)face)->owner = vector;
			run_release((run_iface *)face);
		}
	}
	textblock_refresh_inline_cache(vector->inline_owner);
}
static struct inline_run *create_inline_run(void)
{
	struct inline_run *run = ALLOC(sizeof *run);
	if (!run) return NULL;
	run->iface.lpVtbl = &run_table;
	run->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	return run;
}

HRESULT raven_xaml_elements_inline_append_string(IInspectable *collection, const WCHAR *text, UINT32 length)
{
	struct children_vector *vector = NULL;
	struct inline_run *run = NULL;
	HSTRING value = NULL;
	HRESULT result;
	if (!collection || (!text && length)) return E_POINTER;
	result = IInspectable_QueryInterface(collection, &IID___FIVector_1_UIElement, (void **)&vector);
	if (FAILED(result)) return S_FALSE;
	if (!vector->inline_text) { vector->lpVtbl->Release(vector); return S_FALSE; }
	run = create_inline_run();
	if (!run) { vector->lpVtbl->Release(vector); return E_OUTOFMEMORY; }
	result = WindowsCreateString(text, length, &value);
	if (SUCCEEDED(result)) result = run_put_text(&run->iface, value);
	if (value) WindowsDeleteString(value);
	if (SUCCEEDED(result)) result = vector_append(vector, (ui_element *)run);
	run_release(&run->iface);
	vector->lpVtbl->Release(vector);
	return result;
}

/* The slot words the generated ABI uses carry a float as its IEEE-754 bit pattern in the low 32 bits; every caller of
 * put_FontSize packs it the same way. */
static float float_of_word(uint64_t word)
{
	float value = 0;
	memcpy(&value, &word, sizeof value);
	return value;
}

static ULONG WINAPI textblock_addref(textblock1 *iface);
static ULONG WINAPI textblock_release(textblock1 *iface);
static HRESULT WINAPI textblock_query(textblock1 *iface, REFIID iid, void **out);
static HRESULT WINAPI textblock_iids(textblock1 *iface, ULONG *count, IID **iids);
static HRESULT WINAPI textblock_name(textblock1 *iface, HSTRING *name);
static HRESULT WINAPI textblock_trust(textblock1 *iface, TrustLevel *level);

static HRESULT STDMETHODCALLTYPE menu_flyout_query(struct menu_flyout_part *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &iid_menu_flyout)) {
		InterlockedIncrement(&iface->owner->refs);
		*out = iface;
		return S_OK;
	}
	return textblock_query((textblock1 *)iface->owner, iid, out);
}

static ULONG STDMETHODCALLTYPE menu_flyout_addref(struct menu_flyout_part *iface)
{ return (ULONG)InterlockedIncrement(&iface->owner->refs); }

static ULONG STDMETHODCALLTYPE menu_flyout_release(struct menu_flyout_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }

static HRESULT STDMETHODCALLTYPE menu_flyout_iids(struct menu_flyout_part *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = (IID *)CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = iid_menu_flyout;
	*count = 1;
	return S_OK;
}

static HRESULT STDMETHODCALLTYPE menu_flyout_name(struct menu_flyout_part *iface, HSTRING *name)
{
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(menu_flyout_class, (UINT32)lstrlenW(menu_flyout_class), name);
}

static HRESULT STDMETHODCALLTYPE menu_flyout_trust(struct menu_flyout_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }

static HRESULT STDMETHODCALLTYPE menu_flyout_get_items(struct menu_flyout_part *iface, void **items)
{
	if (!items) return E_POINTER;
	*items = NULL;
	if (!iface->owner->menu_items) return E_UNEXPECTED;
	IInspectable_AddRef(iface->owner->menu_items);
	*items = iface->owner->menu_items;
	return S_OK;
}

static HRESULT STDMETHODCALLTYPE menu_flyout_get_presenter_style(struct menu_flyout_part *iface, IInspectable **style)
{
	if (!style) return E_POINTER;
	*style = iface->owner->style;
	if (*style) IInspectable_AddRef(*style);
	return S_OK;
}

static HRESULT STDMETHODCALLTYPE menu_flyout_put_presenter_style(struct menu_flyout_part *iface, IInspectable *style)
{
	if (style) IInspectable_AddRef(style);
	if (iface->owner->style) IInspectable_Release(iface->owner->style);
	iface->owner->style = style;
	return S_OK;
}

static const struct menu_flyout_vtbl menu_flyout_table = {
	menu_flyout_query, menu_flyout_addref, menu_flyout_release,
	menu_flyout_iids, menu_flyout_name, menu_flyout_trust,
	menu_flyout_get_items, menu_flyout_get_presenter_style, menu_flyout_put_presenter_style,
};

static HRESULT STDMETHODCALLTYPE flyout_base_query(struct flyout_base_part *iface, REFIID iid, void **out)
{
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &iid_flyout_base)) {
		InterlockedIncrement(&iface->owner->refs);
		*out = iface;
		return S_OK;
	}
	return textblock_query((textblock1 *)iface->owner, iid, out);
}
static ULONG STDMETHODCALLTYPE flyout_base_addref(struct flyout_base_part *iface)
{ return (ULONG)InterlockedIncrement(&iface->owner->refs); }
static ULONG STDMETHODCALLTYPE flyout_base_release(struct flyout_base_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT STDMETHODCALLTYPE flyout_base_iids(struct flyout_base_part *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = (IID *)CoTaskMemAlloc(sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = iid_flyout_base;
	*count = 1;
	return S_OK;
}
static HRESULT STDMETHODCALLTYPE flyout_base_name(struct flyout_base_part *iface, HSTRING *name)
{
	static const WCHAR runtime_name[] = L"Windows.UI.Xaml.Controls.Primitives.FlyoutBase";
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(runtime_name, (UINT32)(ARRAYSIZE(runtime_name) - 1), name);
}
static HRESULT STDMETHODCALLTYPE flyout_base_trust(struct flyout_base_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT STDMETHODCALLTYPE flyout_base_get_placement(struct flyout_base_part *iface, UINT32 *value)
{ (void)iface; if (!value) return E_POINTER; *value = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE flyout_base_put_placement(struct flyout_base_part *iface, UINT32 value)
{ (void)iface; (void)value; return S_OK; }
static HRESULT STDMETHODCALLTYPE flyout_base_add_event(struct flyout_base_part *iface, IUnknown *handler, EventRegistrationToken *token)
{ (void)iface; (void)handler; if (!token) return E_POINTER; token->value = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE flyout_base_remove_event(struct flyout_base_part *iface, EventRegistrationToken token)
{ (void)iface; (void)token; return S_OK; }
static HRESULT STDMETHODCALLTYPE flyout_base_show_at(struct flyout_base_part *iface, IInspectable *placement_target)
{ (void)iface; (void)placement_target; return S_OK; }
static HRESULT STDMETHODCALLTYPE flyout_base_hide(struct flyout_base_part *iface)
{ (void)iface; return S_OK; }
static const struct flyout_base_vtbl flyout_base_table = {
	flyout_base_query, flyout_base_addref, flyout_base_release,
	flyout_base_iids, flyout_base_name, flyout_base_trust,
	flyout_base_get_placement, flyout_base_put_placement,
	flyout_base_add_event, flyout_base_remove_event,
	flyout_base_add_event, flyout_base_remove_event,
	flyout_base_add_event, flyout_base_remove_event,
	flyout_base_show_at, flyout_base_hide,
};

static HRESULT STDMETHODCALLTYPE flyout_query(struct flyout_part *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG STDMETHODCALLTYPE flyout_addref(struct flyout_part *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG STDMETHODCALLTYPE flyout_release(struct flyout_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT STDMETHODCALLTYPE flyout_iids(struct flyout_part *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT STDMETHODCALLTYPE flyout_name(struct flyout_part *iface, HSTRING *name)
{
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(flyout_class, (UINT32)lstrlenW(flyout_class), name);
}
static HRESULT STDMETHODCALLTYPE flyout_trust(struct flyout_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT STDMETHODCALLTYPE flyout_get_content(struct flyout_part *iface, IInspectable **content)
{
	if (!content) return E_POINTER;
	*content = iface->owner->flyout_content;
	if (*content) IInspectable_AddRef(*content);
	return S_OK;
}
static HRESULT STDMETHODCALLTYPE flyout_put_content(struct flyout_part *iface, IInspectable *content)
{
	if (content) IInspectable_AddRef(content);
	if (iface->owner->flyout_content) IInspectable_Release(iface->owner->flyout_content);
	iface->owner->flyout_content = content;
	return S_OK;
}
static HRESULT STDMETHODCALLTYPE flyout_get_presenter_style(struct flyout_part *iface, IInspectable **style)
{
	if (!style) return E_POINTER;
	*style = iface->owner->style;
	if (*style) IInspectable_AddRef(*style);
	return S_OK;
}
static HRESULT STDMETHODCALLTYPE flyout_put_presenter_style(struct flyout_part *iface, IInspectable *style)
{
	if (style) IInspectable_AddRef(style);
	if (iface->owner->style) IInspectable_Release(iface->owner->style);
	iface->owner->style = style;
	return S_OK;
}
static const struct flyout_vtbl flyout_table = {
	flyout_query, flyout_addref, flyout_release,
	flyout_iids, flyout_name, flyout_trust,
	flyout_get_content, flyout_put_content,
	flyout_get_presenter_style, flyout_put_presenter_style,
};

static HRESULT WINAPI textblock_query(textblock1 *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock)) {
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		*out = iface;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == menu_flyout_subitem_class) &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl)) {
		struct textblock *self = (struct textblock *)iface;
		self->control.lpVtbl = &textblock_control_table;
		self->control.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->control;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class &&
		equal_iid(iid, &iid_toggle_menu_flyout_item)) {
		struct textblock *self = (struct textblock *)iface;
		self->toggle_menu_flyout_item.lpVtbl = (const IInspectableVtbl *)&toggle_menu_flyout_item_table;
		self->toggle_menu_flyout_item.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->toggle_menu_flyout_item;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class) &&
		equal_iid(iid, &iid_menu_flyout_item)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item.lpVtbl = &menu_flyout_item_table;
		self->menu_flyout_item.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class) &&
		equal_iid(iid, &iid_menu_flyout_item2)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item2.lpVtbl = (const IInspectableVtbl *)&menu_flyout_item2_table;
		self->menu_flyout_item2.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item2;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == menu_flyout_separator_class) &&
		equal_iid(iid, &iid_menu_flyout_item_base)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item_base.lpVtbl = &menu_flyout_item_base_table;
		self->menu_flyout_item_base.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item_base;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == menu_flyout_separator_class &&
		equal_iid(iid, &iid_menu_flyout_separator)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item_base.lpVtbl = &menu_flyout_item_base_table;
		self->menu_flyout_item_base.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item_base;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_item_class ||
		((struct textblock *)iface)->runtime_class_name == toggle_menu_flyout_item_class) &&
		equal_iid(iid, &iid_menu_flyout_item3)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item3.lpVtbl = (const IInspectableVtbl *)&menu_flyout_item3_table;
		self->menu_flyout_item3.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item3;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == menu_flyout_subitem_class &&
		equal_iid(iid, &iid_menu_flyout_subitem)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_subitem.lpVtbl = (const IInspectableVtbl *)&menu_flyout_subitem_table;
		self->menu_flyout_subitem.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_subitem;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == menu_flyout_subitem_class &&
		equal_iid(iid, &iid_menu_flyout_subitem2)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_subitem2.lpVtbl = (const IInspectableVtbl *)&menu_flyout_subitem2_table;
		self->menu_flyout_subitem2.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_subitem2;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == menu_flyout_subitem_class &&
		equal_iid(iid, &iid_menu_flyout_item_base)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout_item_base.lpVtbl = &menu_flyout_item_base_table;
		self->menu_flyout_item_base.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout_item_base;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == menu_flyout_class && equal_iid(iid, &iid_menu_flyout)) {
		struct textblock *self = (struct textblock *)iface;
		self->menu_flyout.lpVtbl = &menu_flyout_table;
		self->menu_flyout.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->menu_flyout;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == flyout_class && equal_iid(iid, &iid_flyout)) {
		struct textblock *self = (struct textblock *)iface;
		self->flyout.lpVtbl = &flyout_table;
		self->flyout.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->flyout;
		return S_OK;
	}
	if ((((struct textblock *)iface)->runtime_class_name == menu_flyout_class ||
		((struct textblock *)iface)->runtime_class_name == flyout_class) && equal_iid(iid, &iid_flyout_base)) {
		struct textblock *self = (struct textblock *)iface;
		self->flyout_base.lpVtbl = &flyout_base_table;
		self->flyout_base.owner = self;
		InterlockedIncrement(&self->refs);
		*out = &self->flyout_base;
		return S_OK;
	}
	if (((struct textblock *)iface)->hyperlink && equal_iid(iid, &iid_inline_hyperlink)) {
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		*out = iface;
		return S_OK;
	}
	if (((struct textblock *)iface)->combobox && equal_iid(iid, &iid_combo_box)) {
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		*out = iface;
		return S_OK;
	}
	if (((struct textblock *)iface)->combobox && equal_iid(iid, &iid_selector)) {
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		*out = &((struct textblock *)iface)->selector;
		return S_OK;
	}
	if (((struct textblock *)iface)->combobox && equal_iid(iid,
		&iid_control_template)) {
		struct textblock *self = (struct textblock *)iface;
		if (!self->combobox_template) {
			IActivationFactory *factory = NULL;
			IInspectable *created = NULL;
			HRESULT result = raven_xaml_control_template_factory(&factory);
			if (SUCCEEDED(result)) result = IActivationFactory_ActivateInstance(factory, &created);
			if (factory) IActivationFactory_Release(factory);
			if (FAILED(result) || !created) return E_NOINTERFACE;
			self->combobox_template = created;
		}
		return IInspectable_QueryInterface(self->combobox_template, iid, out);
	}
	if (((struct textblock *)iface)->runtime_class_name == autosuggestbox_class && equal_iid(iid, &iid_autosuggestbox)) {
		struct textblock *self = (struct textblock *)iface;
		self->autosuggestbox.lpVtbl = &autosuggestbox_table;
		InterlockedIncrement(&self->refs);
		*out = &self->autosuggestbox;
		return S_OK;
	}
	if (((struct textblock *)iface)->runtime_class_name == autosuggestbox_class &&
		equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl)) {
		struct textblock *self = (struct textblock *)iface;
		self->autosuggest_control.lpVtbl = &autosuggest_control_table;
		InterlockedIncrement(&self->refs);
		*out = &self->autosuggest_control;
		return S_OK;
	}
	if (equal_iid(iid, &IID_frame_framework)) {
		struct textblock *self = (struct textblock *)iface;
		self->framework.lpVtbl = &textblock_framework_table;
		InterlockedIncrement(&self->refs);
		*out = &self->framework;
		return S_OK;
	}
	if (equal_iid(iid, &iid_ui_element7)) {
		struct textblock *self = (struct textblock *)iface;
		self->ui_element7.lpVtbl = &ui_element7_table;
		InterlockedIncrement(&self->refs);
		*out = &self->ui_element7;
		return S_OK;
	}
	if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker)) {
		*out = &((struct textblock *)iface)->tracker;
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		return S_OK;
	}
	if (((struct textblock *)iface)->combobox) {
		char note[128];
		wsprintfA(note, "raven-xaml: ComboBox QI miss %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
			iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace_note(note);
	}
	if (((struct textblock *)iface)->runtime_class_name == autosuggestbox_class) {
		char note[160];
		wsprintfA(note, "raven-xaml: AutoSuggestBox QI miss %08lx-%04x-%04x-%02x%02x-%02x%02x-%02x%02x%02x%02x\n",
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
			iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace_note(note);
	}
	if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement)) {
		InterlockedIncrement(&((struct textblock *)iface)->refs);
		*out = &((struct textblock *)iface)->ui;
		return S_OK;
	}
	{
		char enabled[8] = "";
		if (GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI_MISS", enabled, sizeof enabled)) {
			char note[192], class_name[80] = "unknown";
			struct textblock *self = (struct textblock *)iface;
			WideCharToMultiByte(CP_UTF8, 0, self->runtime_class_name, -1, class_name, sizeof class_name,
				NULL, NULL);
			wsprintfA(note, "raven-xaml: element QI miss class=%s iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
				class_name, (unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1],
				iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
			raven_trace_note(note);
		}
	}
	return E_NOINTERFACE;
}

static HRESULT WINAPI menu_flyout_item3_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)((struct menu_flyout_item3_part *)iface)->owner, iid, out); }
static ULONG WINAPI menu_flyout_item3_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)((struct menu_flyout_item3_part *)iface)->owner); }
static ULONG WINAPI menu_flyout_item3_release(IInspectable *iface)
{ return textblock_release((textblock1 *)((struct menu_flyout_item3_part *)iface)->owner); }
static HRESULT WINAPI menu_flyout_item3_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)((struct menu_flyout_item3_part *)iface)->owner, count, iids); }
static HRESULT WINAPI menu_flyout_item3_name(IInspectable *iface, HSTRING *name)
{ return textblock_name((textblock1 *)((struct menu_flyout_item3_part *)iface)->owner, name); }
static HRESULT WINAPI menu_flyout_item3_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI menu_flyout_item3_get_accelerator_text(struct menu_flyout_item3_part *iface, HSTRING *value)
{
	if (!value) return E_POINTER;
	*value = NULL;
	return WindowsDuplicateString(iface->owner->menu_flyout_item_keyboard_accelerator_text, value);
}
static HRESULT WINAPI menu_flyout_item3_put_accelerator_text(struct menu_flyout_item3_part *iface, HSTRING value)
{
	HSTRING copy = NULL;
	HRESULT hr = WindowsDuplicateString(value, &copy);
	if (FAILED(hr)) return hr;
	if (iface->owner->menu_flyout_item_keyboard_accelerator_text)
		WindowsDeleteString(iface->owner->menu_flyout_item_keyboard_accelerator_text);
	iface->owner->menu_flyout_item_keyboard_accelerator_text = copy;
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item3_get_template_settings(struct menu_flyout_item3_part *iface, IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->menu_flyout_item_template_settings;
	if (*value) IInspectable_AddRef(*value);
	return S_OK;
}
static const struct menu_flyout_item3_vtbl menu_flyout_item3_table = {
	{menu_flyout_item3_query, menu_flyout_item3_addref, menu_flyout_item3_release,
	 menu_flyout_item3_iids, menu_flyout_item3_name, menu_flyout_item3_trust},
	menu_flyout_item3_get_accelerator_text,
	menu_flyout_item3_put_accelerator_text,
	menu_flyout_item3_get_template_settings,
};

static HRESULT WINAPI menu_flyout_item2_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)((struct menu_flyout_item2_part *)iface)->owner, iid, out); }
static ULONG WINAPI menu_flyout_item2_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)((struct menu_flyout_item2_part *)iface)->owner); }
static ULONG WINAPI menu_flyout_item2_release(IInspectable *iface)
{ return textblock_release((textblock1 *)((struct menu_flyout_item2_part *)iface)->owner); }
static HRESULT WINAPI menu_flyout_item2_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)((struct menu_flyout_item2_part *)iface)->owner, count, iids); }
static HRESULT WINAPI menu_flyout_item2_name(IInspectable *iface, HSTRING *name)
{ return textblock_name((textblock1 *)((struct menu_flyout_item2_part *)iface)->owner, name); }
static HRESULT WINAPI menu_flyout_item2_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI menu_flyout_item2_get_icon(struct menu_flyout_item2_part *iface, IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->menu_flyout_item_icon;
	if (*value) IInspectable_AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item2_put_icon(struct menu_flyout_item2_part *iface, IInspectable *value)
{
	if (value) IInspectable_AddRef(value);
	if (iface->owner->menu_flyout_item_icon) IInspectable_Release(iface->owner->menu_flyout_item_icon);
	iface->owner->menu_flyout_item_icon = value;
	return S_OK;
}
static const struct menu_flyout_item2_vtbl menu_flyout_item2_table = {
	{menu_flyout_item2_query, menu_flyout_item2_addref, menu_flyout_item2_release,
	 menu_flyout_item2_iids, menu_flyout_item2_name, menu_flyout_item2_trust},
	menu_flyout_item2_get_icon, menu_flyout_item2_put_icon,
};

static HRESULT WINAPI menu_flyout_item_base_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)((struct menu_flyout_item_base_part *)iface)->owner, iid, out); }
static ULONG WINAPI menu_flyout_item_base_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)((struct menu_flyout_item_base_part *)iface)->owner); }
static ULONG WINAPI menu_flyout_item_base_release(IInspectable *iface)
{ return textblock_release((textblock1 *)((struct menu_flyout_item_base_part *)iface)->owner); }
static HRESULT WINAPI menu_flyout_item_base_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)((struct menu_flyout_item_base_part *)iface)->owner, count, iids); }
static HRESULT WINAPI menu_flyout_item_base_name(IInspectable *iface, HSTRING *name)
{ return textblock_name((textblock1 *)((struct menu_flyout_item_base_part *)iface)->owner, name); }
static HRESULT WINAPI menu_flyout_item_base_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static const IInspectableVtbl menu_flyout_item_base_table = {
	menu_flyout_item_base_query, menu_flyout_item_base_addref, menu_flyout_item_base_release,
	menu_flyout_item_base_iids, menu_flyout_item_base_name, menu_flyout_item_base_trust,
};

static struct textblock *textblock_control_owner(control1 *iface)
{ return ((struct textblock_control_part *)iface)->owner; }
static HRESULT WINAPI textblock_control_query(control1 *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)textblock_control_owner(iface), iid, out); }
static ULONG WINAPI textblock_control_addref(control1 *iface)
{ return textblock_addref((textblock1 *)textblock_control_owner(iface)); }
static ULONG WINAPI textblock_control_release(control1 *iface)
{ return textblock_release((textblock1 *)textblock_control_owner(iface)); }
static HRESULT WINAPI textblock_control_iids(control1 *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)textblock_control_owner(iface), count, iids); }
static HRESULT WINAPI textblock_control_name(control1 *iface, HSTRING *name)
{ return textblock_name((textblock1 *)textblock_control_owner(iface), name); }
static HRESULT WINAPI textblock_control_trust(control1 *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT textblock_control_get_word(uint64_t *out, uint64_t value)
{ if (!out) return E_POINTER; *out = value; return S_OK; }
static HRESULT textblock_control_put_word(uint64_t *field, uint64_t value)
{ *field = value; return S_OK; }
static HRESULT WINAPI textblock_control_get_font_size(control1 *iface, uint64_t out)
{
	if (!out) return E_POINTER;
	uint32_t bits = 0;
	memcpy(&bits, &textblock_control_owner(iface)->font_size, sizeof bits);
	*(uint64_t *)(uintptr_t)out = bits;
	return S_OK;
}
static HRESULT WINAPI textblock_control_put_font_size(control1 *iface, uint64_t value)
{
	uint32_t bits = (uint32_t)value;
	memcpy(&textblock_control_owner(iface)->font_size, &bits, sizeof bits);
	raven_render_changed();
	return S_OK;
}
#define TEXTBLOCK_CONTROL_WORD(name, field) \
	static HRESULT WINAPI textblock_control_get_##name(control1 *iface, uint64_t out) \
	{ return textblock_control_get_word((uint64_t *)(uintptr_t)out, textblock_control_owner(iface)->field); } \
	static HRESULT WINAPI textblock_control_put_##name(control1 *iface, uint64_t value) \
	{ return textblock_control_put_word(&textblock_control_owner(iface)->field, value); }
TEXTBLOCK_CONTROL_WORD(FontWeight, control_font_weight)
TEXTBLOCK_CONTROL_WORD(FontStyle, control_font_style)
TEXTBLOCK_CONTROL_WORD(FontStretch, control_font_stretch)
TEXTBLOCK_CONTROL_WORD(IsTabStop, control_is_tab_stop)
TEXTBLOCK_CONTROL_WORD(IsEnabled, control_is_enabled)
TEXTBLOCK_CONTROL_WORD(TabIndex, control_tab_index)
TEXTBLOCK_CONTROL_WORD(TabNavigation, control_tab_navigation)
TEXTBLOCK_CONTROL_WORD(HorizontalContentAlignment, control_horizontal_content_alignment)
TEXTBLOCK_CONTROL_WORD(VerticalContentAlignment, control_vertical_content_alignment)
#undef TEXTBLOCK_CONTROL_WORD
static HRESULT WINAPI textblock_control_get_character_spacing(control1 *iface, uint64_t out)
{ return textblock_control_get_word((uint64_t *)(uintptr_t)out, (uint32_t)textblock_control_owner(iface)->character_spacing); }
static HRESULT WINAPI textblock_control_put_character_spacing(control1 *iface, uint64_t value)
{ textblock_control_owner(iface)->character_spacing = (INT32)value; return S_OK; }
#define TEXTBLOCK_CONTROL_OBJECT(name, field) \
	static HRESULT WINAPI textblock_control_get_##name(control1 *iface, uint64_t out) \
	{ if (!out) return E_POINTER; IInspectable *value = textblock_control_owner(iface)->field; \
	  *(IInspectable **)(uintptr_t)out = value; if (value) IInspectable_AddRef(value); return S_OK; } \
	static HRESULT WINAPI textblock_control_put_##name(control1 *iface, uint64_t in) \
	{ struct textblock *self = textblock_control_owner(iface); IInspectable *value = (IInspectable *)(uintptr_t)in; \
	  if (value) IInspectable_AddRef(value); if (self->field) IInspectable_Release(self->field); self->field = value; return S_OK; }
TEXTBLOCK_CONTROL_OBJECT(FontFamily, control_font_family)
TEXTBLOCK_CONTROL_OBJECT(Template, control_template)
TEXTBLOCK_CONTROL_OBJECT(BorderBrush, control_border_brush)
#undef TEXTBLOCK_CONTROL_OBJECT
static HRESULT WINAPI textblock_control_get_background(control1 *iface, IInspectable **out)
{
	if (!out) return E_POINTER;
	*out = textblock_control_owner(iface)->control_background;
	if (*out) IInspectable_AddRef(*out);
	return S_OK;
}
static HRESULT WINAPI textblock_control_put_background(control1 *iface, IInspectable *value)
{
	struct textblock *self = textblock_control_owner(iface);
	if (value) IInspectable_AddRef(value);
	if (self->control_background) IInspectable_Release(self->control_background);
	self->control_background = value;
	return S_OK;
}
static HRESULT WINAPI textblock_control_get_foreground(control1 *iface, uint64_t out)
{
	if (!out) return E_POINTER;
	IInspectable *value = textblock_control_owner(iface)->foreground_brush;
	*(IInspectable **)(uintptr_t)out = value;
	if (value) IInspectable_AddRef(value);
	return S_OK;
}
static HRESULT WINAPI textblock_control_put_foreground(control1 *iface, uint64_t in)
{
	struct textblock *self = textblock_control_owner(iface);
	IInspectable *value = (IInspectable *)(uintptr_t)in;
	if (value) IInspectable_AddRef(value);
	if (self->foreground_brush) IInspectable_Release(self->foreground_brush);
	self->foreground_brush = value;
	return S_OK;
}
static HRESULT WINAPI textblock_control_unimplemented(control1 *iface, uint64_t value)
{ (void)iface; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI textblock_control_get_focus_state(control1 *iface, uint64_t out)
{ (void)iface; return textblock_control_get_word((uint64_t *)(uintptr_t)out, 0); }
static HRESULT WINAPI textblock_control_add_enabled_changed(control1 *iface, uint64_t handler, uint64_t token)
{ return raven_event_add(&textblock_control_owner(iface)->control_is_enabled_changed, (IUnknown *)(uintptr_t)handler, (EventRegistrationToken *)(uintptr_t)token); }
static HRESULT WINAPI textblock_control_remove_enabled_changed(control1 *iface, uint64_t token)
{ EventRegistrationToken value = {(INT64)token}; return raven_event_remove(&textblock_control_owner(iface)->control_is_enabled_changed, value); }
static HRESULT WINAPI textblock_control_apply_template(control1 *iface, uint64_t out)
{ (void)iface; if (!out) return E_POINTER; *(boolean *)(uintptr_t)out = FALSE; return S_OK; }
static HRESULT WINAPI textblock_control_focus(control1 *iface, uint64_t state, uint64_t out)
{ (void)iface; (void)state; if (!out) return E_POINTER; *(boolean *)(uintptr_t)out = FALSE; return S_OK; }
static const control1_vtbl textblock_control_table = {
	.QueryInterface = textblock_control_query, .AddRef = textblock_control_addref,
	.Release = textblock_control_release, .GetIids = textblock_control_iids,
	.GetRuntimeClassName = textblock_control_name, .GetTrustLevel = textblock_control_trust,
	.get_FontSize = textblock_control_get_font_size, .put_FontSize = textblock_control_put_font_size,
	.get_FontFamily = textblock_control_get_FontFamily, .put_FontFamily = textblock_control_put_FontFamily,
	.get_FontWeight = textblock_control_get_FontWeight, .put_FontWeight = textblock_control_put_FontWeight,
	.get_FontStyle = textblock_control_get_FontStyle, .put_FontStyle = textblock_control_put_FontStyle,
	.get_FontStretch = textblock_control_get_FontStretch, .put_FontStretch = textblock_control_put_FontStretch,
	.get_CharacterSpacing = textblock_control_get_character_spacing, .put_CharacterSpacing = textblock_control_put_character_spacing,
	.get_Foreground = textblock_control_get_foreground, .put_Foreground = textblock_control_put_foreground,
	.get_IsTabStop = textblock_control_get_IsTabStop, .put_IsTabStop = textblock_control_put_IsTabStop,
	.get_IsEnabled = textblock_control_get_IsEnabled, .put_IsEnabled = textblock_control_put_IsEnabled,
	.get_TabIndex = textblock_control_get_TabIndex, .put_TabIndex = textblock_control_put_TabIndex,
	.get_TabNavigation = textblock_control_get_TabNavigation, .put_TabNavigation = textblock_control_put_TabNavigation,
	.get_Template = textblock_control_get_Template, .put_Template = textblock_control_put_Template,
	.get_Padding = textblock_control_unimplemented, .put_Padding = textblock_control_unimplemented,
	.get_HorizontalContentAlignment = textblock_control_get_HorizontalContentAlignment,
	.put_HorizontalContentAlignment = textblock_control_put_HorizontalContentAlignment,
	.get_VerticalContentAlignment = textblock_control_get_VerticalContentAlignment,
	.put_VerticalContentAlignment = textblock_control_put_VerticalContentAlignment,
	.get_Background = textblock_control_get_background, .put_Background = textblock_control_put_background,
	.get_BorderThickness = textblock_control_unimplemented, .put_BorderThickness = textblock_control_unimplemented,
	.get_BorderBrush = textblock_control_get_BorderBrush, .put_BorderBrush = textblock_control_put_BorderBrush,
	.get_FocusState = textblock_control_get_focus_state,
	.add_IsEnabledChanged = textblock_control_add_enabled_changed,
	.remove_IsEnabledChanged = textblock_control_remove_enabled_changed,
	.ApplyTemplate = textblock_control_apply_template, .Focus = textblock_control_focus,
};

static HRESULT WINAPI menu_flyout_item_query(menu_flyout_item_part *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG WINAPI menu_flyout_item_addref(menu_flyout_item_part *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG WINAPI menu_flyout_item_release(menu_flyout_item_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT WINAPI menu_flyout_item_iids(menu_flyout_item_part *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT WINAPI menu_flyout_item_name(menu_flyout_item_part *iface, HSTRING *name)
{
	if (!name) return E_POINTER;
	return WindowsCreateString(menu_flyout_item_class, (UINT32)lstrlenW(menu_flyout_item_class), name);
}
static HRESULT WINAPI menu_flyout_item_trust(menu_flyout_item_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI menu_flyout_item_get_text(menu_flyout_item_part *iface, HSTRING *value)
{
	if (!value) return E_POINTER;
	*value = NULL;
	return WindowsDuplicateString(iface->owner->text, value);
}
static HRESULT WINAPI menu_flyout_item_put_text(menu_flyout_item_part *iface, HSTRING value)
{
	struct textblock *self = iface->owner;
	UINT32 length = 0;
	const WCHAR *text = value ? WindowsGetStringRawBuffer(value, &length) : NULL;
	store_name(&self->text, text, length);
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item_get_command(menu_flyout_item_part *iface, IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->menu_flyout_item_command;
	if (*value) IInspectable_AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item_put_command(menu_flyout_item_part *iface, IInspectable *value)
{
	struct textblock *self = iface->owner;
	if (value) IInspectable_AddRef(value);
	if (self->menu_flyout_item_command) IInspectable_Release(self->menu_flyout_item_command);
	self->menu_flyout_item_command = value;
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item_get_command_parameter(menu_flyout_item_part *iface, IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->menu_flyout_item_command_parameter;
	if (*value) IInspectable_AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item_put_command_parameter(menu_flyout_item_part *iface, IInspectable *value)
{
	struct textblock *self = iface->owner;
	if (value) IInspectable_AddRef(value);
	if (self->menu_flyout_item_command_parameter) IInspectable_Release(self->menu_flyout_item_command_parameter);
	self->menu_flyout_item_command_parameter = value;
	return S_OK;
}
static HRESULT WINAPI menu_flyout_item_add_click(menu_flyout_item_part *iface, IUnknown *handler,
	EventRegistrationToken *token)
{ return raven_event_add(&iface->owner->menu_flyout_item_click, handler, token); }
static HRESULT WINAPI menu_flyout_item_remove_click(menu_flyout_item_part *iface, EventRegistrationToken token)
{ return raven_event_remove(&iface->owner->menu_flyout_item_click, token); }
static const struct menu_flyout_item_vtbl menu_flyout_item_table = {
	{menu_flyout_item_query, menu_flyout_item_addref, menu_flyout_item_release,
	 menu_flyout_item_iids, menu_flyout_item_name, menu_flyout_item_trust},
	menu_flyout_item_get_text, menu_flyout_item_put_text,
	menu_flyout_item_get_command, menu_flyout_item_put_command,
	menu_flyout_item_get_command_parameter, menu_flyout_item_put_command_parameter,
	menu_flyout_item_add_click, menu_flyout_item_remove_click,
};

static HRESULT WINAPI toggle_menu_flyout_item_query(struct toggle_menu_flyout_item_part *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG WINAPI toggle_menu_flyout_item_addref(struct toggle_menu_flyout_item_part *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG WINAPI toggle_menu_flyout_item_release(struct toggle_menu_flyout_item_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT WINAPI toggle_menu_flyout_item_iids(struct toggle_menu_flyout_item_part *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT WINAPI toggle_menu_flyout_item_name(struct toggle_menu_flyout_item_part *iface, HSTRING *name)
{
	(void)iface;
	if (!name) return E_POINTER;
	return WindowsCreateString(toggle_menu_flyout_item_class, (UINT32)lstrlenW(toggle_menu_flyout_item_class), name);
}
static HRESULT WINAPI toggle_menu_flyout_item_trust(struct toggle_menu_flyout_item_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI toggle_menu_flyout_item_get_checked(struct toggle_menu_flyout_item_part *iface, boolean *value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->toggle_menu_flyout_item_is_checked;
	return S_OK;
}
static HRESULT WINAPI toggle_menu_flyout_item_put_checked(struct toggle_menu_flyout_item_part *iface, boolean value)
{
	iface->owner->toggle_menu_flyout_item_is_checked = value;
	raven_render_changed();
	return S_OK;
}
static const struct toggle_menu_flyout_item_vtbl toggle_menu_flyout_item_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))toggle_menu_flyout_item_query,
	  (ULONG (WINAPI *)(IInspectable *))toggle_menu_flyout_item_addref,
	  (ULONG (WINAPI *)(IInspectable *))toggle_menu_flyout_item_release,
	  (HRESULT (WINAPI *)(IInspectable *, ULONG *, IID **))toggle_menu_flyout_item_iids,
	  (HRESULT (WINAPI *)(IInspectable *, HSTRING *))toggle_menu_flyout_item_name,
	  (HRESULT (WINAPI *)(IInspectable *, TrustLevel *))toggle_menu_flyout_item_trust },
	toggle_menu_flyout_item_get_checked,
	toggle_menu_flyout_item_put_checked,
};

static HRESULT WINAPI menu_flyout_subitem_query(struct menu_flyout_subitem_part *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG WINAPI menu_flyout_subitem_addref(struct menu_flyout_subitem_part *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG WINAPI menu_flyout_subitem_release(struct menu_flyout_subitem_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT WINAPI menu_flyout_subitem_iids(struct menu_flyout_subitem_part *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT WINAPI menu_flyout_subitem_name(struct menu_flyout_subitem_part *iface, HSTRING *name)
{ return textblock_name((textblock1 *)iface->owner, name); }
static HRESULT WINAPI menu_flyout_subitem_trust(struct menu_flyout_subitem_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI menu_flyout_subitem_get_items(struct menu_flyout_subitem_part *iface, void **value)
{
	if (!value) return E_POINTER;
	*value = NULL;
	if (!iface->owner->menu_flyout_subitems) {
		iface->owner->menu_flyout_subitems = create_children(&IID___FIVector_1_MenuFlyoutItemBase,
			menu_flyout_subitem_vector_class_name, FALSE);
		if (!iface->owner->menu_flyout_subitems) return E_OUTOFMEMORY;
	}
	iface->owner->menu_flyout_subitems->lpVtbl->AddRef(iface->owner->menu_flyout_subitems);
	*value = iface->owner->menu_flyout_subitems;
	return S_OK;
}
static HRESULT WINAPI menu_flyout_subitem_get_text(struct menu_flyout_subitem_part *iface, HSTRING *value)
{
	if (!value) return E_POINTER;
	*value = NULL;
	return WindowsDuplicateString(iface->owner->text, value);
}
static HRESULT WINAPI menu_flyout_subitem_put_text(struct menu_flyout_subitem_part *iface, HSTRING value)
{
	UINT32 length = 0;
	const WCHAR *text = value ? WindowsGetStringRawBuffer(value, &length) : NULL;
	store_name(&iface->owner->text, text, length);
	raven_render_changed();
	return S_OK;
}
static const struct menu_flyout_subitem_vtbl menu_flyout_subitem_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))menu_flyout_subitem_query,
	  (ULONG (WINAPI *)(IInspectable *))menu_flyout_subitem_addref,
	  (ULONG (WINAPI *)(IInspectable *))menu_flyout_subitem_release,
	  (HRESULT (WINAPI *)(IInspectable *, ULONG *, IID **))menu_flyout_subitem_iids,
	  (HRESULT (WINAPI *)(IInspectable *, HSTRING *))menu_flyout_subitem_name,
	  (HRESULT (WINAPI *)(IInspectable *, TrustLevel *))menu_flyout_subitem_trust },
	menu_flyout_subitem_get_items, menu_flyout_subitem_get_text, menu_flyout_subitem_put_text,
};

static HRESULT WINAPI menu_flyout_subitem2_query(struct menu_flyout_subitem2_part *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG WINAPI menu_flyout_subitem2_addref(struct menu_flyout_subitem2_part *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG WINAPI menu_flyout_subitem2_release(struct menu_flyout_subitem2_part *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT WINAPI menu_flyout_subitem2_iids(struct menu_flyout_subitem2_part *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT WINAPI menu_flyout_subitem2_name(struct menu_flyout_subitem2_part *iface, HSTRING *name)
{ return textblock_name((textblock1 *)iface->owner, name); }
static HRESULT WINAPI menu_flyout_subitem2_trust(struct menu_flyout_subitem2_part *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI menu_flyout_subitem2_get_icon(struct menu_flyout_subitem2_part *iface, IInspectable **value)
{
	if (!value) return E_POINTER;
	*value = iface->owner->menu_flyout_item_icon;
	if (*value) IInspectable_AddRef(*value);
	return S_OK;
}
static HRESULT WINAPI menu_flyout_subitem2_put_icon(struct menu_flyout_subitem2_part *iface, IInspectable *value)
{
	if (value) IInspectable_AddRef(value);
	if (iface->owner->menu_flyout_item_icon) IInspectable_Release(iface->owner->menu_flyout_item_icon);
	iface->owner->menu_flyout_item_icon = value;
	return S_OK;
}
static const struct menu_flyout_subitem2_vtbl menu_flyout_subitem2_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))menu_flyout_subitem2_query,
	  (ULONG (WINAPI *)(IInspectable *))menu_flyout_subitem2_addref,
	  (ULONG (WINAPI *)(IInspectable *))menu_flyout_subitem2_release,
	  (HRESULT (WINAPI *)(IInspectable *, ULONG *, IID **))menu_flyout_subitem2_iids,
	  (HRESULT (WINAPI *)(IInspectable *, HSTRING *))menu_flyout_subitem2_name,
	  (HRESULT (WINAPI *)(IInspectable *, TrustLevel *))menu_flyout_subitem2_trust },
	menu_flyout_subitem2_get_icon, menu_flyout_subitem2_put_icon,
};

static HRESULT WINAPI selector_query(selector_face *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)iface->owner, iid, out); }
static ULONG WINAPI selector_addref(selector_face *iface)
{ return textblock_addref((textblock1 *)iface->owner); }
static ULONG WINAPI selector_release(selector_face *iface)
{ return textblock_release((textblock1 *)iface->owner); }
static HRESULT WINAPI selector_iids(selector_face *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)iface->owner, count, iids); }
static HRESULT WINAPI selector_name(selector_face *iface, HSTRING *name)
{ return textblock_name((textblock1 *)iface->owner, name); }
static HRESULT WINAPI selector_trust(selector_face *iface, TrustLevel *level)
{ return textblock_trust((textblock1 *)iface->owner, level); }
static HRESULT WINAPI selector_get_index(selector_face *iface, uint64_t out)
{ if (!out) return E_POINTER; *(INT32 *)(uintptr_t)out = iface->owner->selected_index; return S_OK; }
static HRESULT WINAPI selector_put_index(selector_face *iface, INT32 value)
{ iface->owner->selected_index = value; return S_OK; }
static HRESULT WINAPI selector_get_item(selector_face *iface, uint64_t out)
{ if (!out) return E_POINTER; *(IInspectable **)(uintptr_t)out = iface->owner->selected_item; if (iface->owner->selected_item) IInspectable_AddRef(iface->owner->selected_item); return S_OK; }
static HRESULT WINAPI selector_put_item(selector_face *iface, IInspectable *value)
{ if (value) IInspectable_AddRef(value); if (iface->owner->selected_item) IInspectable_Release(iface->owner->selected_item); iface->owner->selected_item = value; return S_OK; }
static HRESULT WINAPI selector_get_value(selector_face *iface, uint64_t out)
{ if (!out) return E_POINTER; *(IInspectable **)(uintptr_t)out = iface->owner->selected_value; if (iface->owner->selected_value) IInspectable_AddRef(iface->owner->selected_value); return S_OK; }
static HRESULT WINAPI selector_put_value(selector_face *iface, IInspectable *value)
{ if (value) IInspectable_AddRef(value); if (iface->owner->selected_value) IInspectable_Release(iface->owner->selected_value); iface->owner->selected_value = value; return S_OK; }
static HRESULT WINAPI selector_get_value_path(selector_face *iface, uint64_t out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(iface->owner->selected_value_path, (HSTRING *)(uintptr_t)out); }
static HRESULT WINAPI selector_put_value_path(selector_face *iface, HSTRING value)
{ HSTRING copy = NULL; HRESULT hr = WindowsDuplicateString(value, &copy); if (FAILED(hr)) return hr; if (iface->owner->selected_value_path) WindowsDeleteString(iface->owner->selected_value_path); iface->owner->selected_value_path = copy; return S_OK; }
static HRESULT WINAPI selector_get_sync(selector_face *iface, uint64_t out)
{ if (!out) return E_POINTER; *(IInspectable **)(uintptr_t)out = iface->owner->synchronized_with_current_item; if (iface->owner->synchronized_with_current_item) IInspectable_AddRef(iface->owner->synchronized_with_current_item); return S_OK; }
static HRESULT WINAPI selector_put_sync(selector_face *iface, IInspectable *value)
{ if (value) IInspectable_AddRef(value); if (iface->owner->synchronized_with_current_item) IInspectable_Release(iface->owner->synchronized_with_current_item); iface->owner->synchronized_with_current_item = value; return S_OK; }
static HRESULT WINAPI selector_add_changed(selector_face *iface, IUnknown *handler, uint64_t out)
{ (void)iface; (void)handler; if (!out) return E_POINTER; *(uint64_t *)(uintptr_t)out = 0; return S_OK; }
static HRESULT WINAPI selector_remove_changed(selector_face *iface, uint64_t token)
{ (void)iface; (void)token; return S_OK; }
static const struct selector_vtbl selector_table = {
	selector_query, selector_addref, selector_release, selector_iids, selector_name, selector_trust,
	selector_get_index, selector_put_index, selector_get_item, selector_put_item,
	selector_get_value, selector_put_value, selector_get_value_path, selector_put_value_path,
	selector_get_sync, selector_put_sync, selector_add_changed, selector_remove_changed,
};

static ULONG WINAPI textblock_addref(textblock1 *iface)
{
	return (ULONG)InterlockedIncrement(&((struct textblock *)iface)->refs);
}

static ULONG WINAPI textblock_release(textblock1 *iface)
{
	struct textblock *self = (struct textblock *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name) WindowsDeleteString(self->name);
		if (self->text) WindowsDeleteString(self->text);
		if (self->foreground_brush)
			self->foreground_brush->lpVtbl->Release(self->foreground_brush);
		if (self->style)
			self->style->lpVtbl->Release(self->style);
		if (self->resources)
			self->resources->lpVtbl->Release(self->resources);
		if (self->menu_items)
			IInspectable_Release(self->menu_items);
		if (self->menu_flyout_subitems)
			self->menu_flyout_subitems->lpVtbl->Release(self->menu_flyout_subitems);
		if (self->flyout_content)
			IInspectable_Release(self->flyout_content);
		if (self->control_font_family) IInspectable_Release(self->control_font_family);
		if (self->control_template) IInspectable_Release(self->control_template);
		if (self->control_background) IInspectable_Release(self->control_background);
		if (self->control_border_brush) IInspectable_Release(self->control_border_brush);
		if (self->menu_flyout_item_command)
			IInspectable_Release(self->menu_flyout_item_command);
		if (self->menu_flyout_item_command_parameter)
			IInspectable_Release(self->menu_flyout_item_command_parameter);
		if (self->menu_flyout_item_icon)
			IInspectable_Release(self->menu_flyout_item_icon);
		if (self->menu_flyout_item_template_settings)
			IInspectable_Release(self->menu_flyout_item_template_settings);
		if (self->menu_flyout_item_keyboard_accelerator_text)
			WindowsDeleteString(self->menu_flyout_item_keyboard_accelerator_text);
		if (self->data_context)
			IInspectable_Release(self->data_context);
		if (self->combobox_template)
			self->combobox_template->lpVtbl->Release(self->combobox_template);
		if (self->selected_item) IInspectable_Release(self->selected_item);
		if (self->selected_value) IInspectable_Release(self->selected_value);
		if (self->synchronized_with_current_item) IInspectable_Release(self->synchronized_with_current_item);
		if (self->selected_value_path) WindowsDeleteString(self->selected_value_path);
		if (self->autosuggest_text_member_path) WindowsDeleteString(self->autosuggest_text_member_path);
		if (self->autosuggest_placeholder_text) WindowsDeleteString(self->autosuggest_placeholder_text);
		if (self->autosuggest_header) IInspectable_Release(self->autosuggest_header);
		if (self->autosuggest_textbox_style) IInspectable_Release(self->autosuggest_textbox_style);
		raven_event_close(&self->ui_character_received);
		DeleteCriticalSection(&self->ui_character_received.lock);
		raven_event_close(&self->ui_process_keyboard_accelerators);
		DeleteCriticalSection(&self->ui_process_keyboard_accelerators.lock);
		raven_event_close(&self->ui_preview_key_down);
		DeleteCriticalSection(&self->ui_preview_key_down.lock);
		raven_event_close(&self->ui_preview_key_up);
		DeleteCriticalSection(&self->ui_preview_key_up.lock);
		for (unsigned i = 0; i < 4; ++i) {
			raven_event_close(&self->framework_events[i]);
			DeleteCriticalSection(&self->framework_events[i].lock);
		}
		if (self->runtime_class_name == autosuggestbox_class) {
			raven_event_close(&self->autosuggest_suggestion_chosen);
			DeleteCriticalSection(&self->autosuggest_suggestion_chosen.lock);
			raven_event_close(&self->autosuggest_text_changed);
			DeleteCriticalSection(&self->autosuggest_text_changed.lock);
		}
		if (self->runtime_class_name == menu_flyout_item_class) {
			raven_event_close(&self->menu_flyout_item_click);
			DeleteCriticalSection(&self->menu_flyout_item_click.lock);
			raven_event_close(&self->control_is_enabled_changed);
			DeleteCriticalSection(&self->control_is_enabled_changed.lock);
		}
		if (self->inline_text_cache) WindowsDeleteString(self->inline_text_cache);
		if (self->inlines)
			self->inlines->lpVtbl->Release(self->inlines);
		element_ui_release(&self->ui);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI textblock_iids(textblock1 *iface, ULONG *count, IID **iids)
{
	return element_honest_iids((element_query_function)textblock_query, (struct textblock *)iface, count, iids);
}

static HRESULT WINAPI textblock_framework_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)((struct textblock_framework_part *)iface)->owner, iid, out); }
static ULONG WINAPI textblock_framework_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)((struct textblock_framework_part *)iface)->owner); }
static ULONG WINAPI textblock_framework_release(IInspectable *iface)
{ return textblock_release((textblock1 *)((struct textblock_framework_part *)iface)->owner); }
static HRESULT WINAPI textblock_framework_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)((struct textblock_framework_part *)iface)->owner, count, iids); }
static HRESULT WINAPI textblock_framework_name(IInspectable *iface, HSTRING *name)
{ struct textblock *self = ((struct textblock_framework_part *)iface)->owner; if (!name) return E_POINTER; return WindowsCreateString(self->runtime_class_name, (UINT32)lstrlenW(self->runtime_class_name), name); }
static HRESULT WINAPI textblock_framework_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI textblock_framework_stub(IInspectable *iface)
{ (void)iface; return E_NOTIMPL; }
static HRESULT textblock_framework_event_add(IInspectable *iface, IUnknown *handler, INT64 *token, unsigned event)
{
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	if (event == 0) raven_trace_note("raven-xaml: TextBlock Loaded handler registered\n");
	return raven_event_add(&self->framework_events[event], handler, (EventRegistrationToken *)token);
}
static HRESULT textblock_framework_event_remove(IInspectable *iface, INT64 token, unsigned event)
{
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	EventRegistrationToken registration = { token };
	return raven_event_remove(&self->framework_events[event], registration);
}
#define TEXTBLOCK_FRAMEWORK_EVENT(name, event) \
	static HRESULT WINAPI textblock_framework_add_##name(IInspectable *iface, IUnknown *handler, INT64 *token) \
	{ return textblock_framework_event_add(iface, handler, token, event); } \
	static HRESULT WINAPI textblock_framework_remove_##name(IInspectable *iface, INT64 token) \
	{ return textblock_framework_event_remove(iface, token, event); }
TEXTBLOCK_FRAMEWORK_EVENT(loaded, 0)
TEXTBLOCK_FRAMEWORK_EVENT(unloaded, 1)
TEXTBLOCK_FRAMEWORK_EVENT(size_changed, 2)
TEXTBLOCK_FRAMEWORK_EVENT(layout_updated, 3)
#undef TEXTBLOCK_FRAMEWORK_EVENT
static HRESULT WINAPI textblock_framework_get_name(IInspectable *iface, HSTRING *out)
{
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	if (!out) return E_POINTER;
	if (!self->name) { *out = NULL; return S_OK; }
	return WindowsDuplicateString(self->name, out);
}
static HRESULT WINAPI textblock_framework_put_name(IInspectable *iface, HSTRING value)
{
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	HSTRING copy = NULL;
	HRESULT hr = WindowsDuplicateString(value, &copy);
	if (FAILED(hr)) return hr;
	if (self->name) WindowsDeleteString(self->name);
	self->name = copy;
	return S_OK;
}
static HRESULT WINAPI textblock_framework_get_data_context(IInspectable *iface, IInspectable **out)
{
	static volatile LONG trace_count;
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	if (!out) return E_POINTER;
	*out = self->data_context;
	if (*out) IInspectable_AddRef(*out);
	if (InterlockedIncrement(&trace_count) <= 32) {
		char note[128];
		wsprintfA(note, "raven-xaml: TextBlock DataContext read owner=%08lx%08lx present=%u\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self, self->data_context != NULL);
		raven_trace_note(note);
	}
	return S_OK;
}
static HRESULT WINAPI textblock_framework_put_data_context(IInspectable *iface, IInspectable *value)
{
	struct textblock *self = ((struct textblock_framework_part *)iface)->owner;
	if (value) raven_trace_note("raven-xaml: TextBlock DataContext assigned\n");
	if (value) IInspectable_AddRef(value);
	if (self->data_context) IInspectable_Release(self->data_context);
	self->data_context = value;
	return S_OK;
}
static HRESULT WINAPI textblock_framework_set_binding(IInspectable *iface, void *property, void *binding)
{ (void)iface; (void)property; (void)binding; raven_trace_note("raven-xaml: TextBlock SetBinding called\n"); return E_NOTIMPL; }
static const struct textblock_framework_vtbl textblock_framework_table = {
	.inspectable = { textblock_framework_query, textblock_framework_addref, textblock_framework_release,
		textblock_framework_iids, textblock_framework_name, textblock_framework_trust },
	.slots = {
		[0 ... 46] = (void *)textblock_framework_stub,
		[37] = (void *)textblock_framework_add_loaded,
		[38] = (void *)textblock_framework_remove_loaded,
		[39] = (void *)textblock_framework_add_unloaded,
		[40] = (void *)textblock_framework_remove_unloaded,
		[41] = (void *)textblock_framework_add_size_changed,
		[42] = (void *)textblock_framework_remove_size_changed,
		[43] = (void *)textblock_framework_add_layout_updated,
		[44] = (void *)textblock_framework_remove_layout_updated,
		[27] = (void *)textblock_framework_get_name,
		[28] = (void *)textblock_framework_put_name,
		[30] = (void *)textblock_framework_get_data_context,
		[31] = (void *)textblock_framework_put_data_context,
		[46] = (void *)textblock_framework_set_binding,
	},
};

static struct textblock *autosuggest_owner(IInspectable *iface)
{ return ((struct autosuggestbox_part *)iface)->owner; }
static HRESULT WINAPI autosuggest_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)autosuggest_owner(iface), iid, out); }
static ULONG WINAPI autosuggest_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)autosuggest_owner(iface)); }
static ULONG WINAPI autosuggest_release(IInspectable *iface)
{ return textblock_release((textblock1 *)autosuggest_owner(iface)); }
static HRESULT WINAPI autosuggest_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)autosuggest_owner(iface), count, iids); }
static HRESULT WINAPI autosuggest_name(IInspectable *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(autosuggestbox_class, ARRAYSIZE(autosuggestbox_class)-1, name); }
static HRESULT WINAPI autosuggest_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
#define AUTOSUGGEST_OWNER(iface) autosuggest_owner((IInspectable *)(iface))
static HRESULT WINAPI autosuggest_get_height(IInspectable *iface, double *value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_max_suggestion_height; return S_OK; }
static HRESULT WINAPI autosuggest_put_height(IInspectable *iface, double value)
{ AUTOSUGGEST_OWNER(iface)->autosuggest_max_suggestion_height = value; return S_OK; }
static HRESULT WINAPI autosuggest_get_bool_open(IInspectable *iface, boolean *value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_is_list_open; return S_OK; }
static HRESULT WINAPI autosuggest_put_bool_open(IInspectable *iface, boolean value)
{ AUTOSUGGEST_OWNER(iface)->autosuggest_is_list_open = value != FALSE; return S_OK; }
static HRESULT WINAPI autosuggest_get_member_path(IInspectable *iface, HSTRING *value)
{ HSTRING current = AUTOSUGGEST_OWNER(iface)->autosuggest_text_member_path; if (!value) return E_POINTER; *value = NULL; return current ? WindowsDuplicateString(current, value) : S_OK; }
static HRESULT WINAPI autosuggest_put_member_path(IInspectable *iface, HSTRING value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); HSTRING copy = NULL; if (value && FAILED(WindowsDuplicateString(value, &copy))) return E_OUTOFMEMORY; if (self->autosuggest_text_member_path) WindowsDeleteString(self->autosuggest_text_member_path); self->autosuggest_text_member_path = copy; return S_OK; }
static HRESULT WINAPI autosuggest_get_text(IInspectable *iface, HSTRING *value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); if (!value) return E_POINTER; *value = NULL; return self->text ? WindowsDuplicateString(self->text, value) : S_OK; }
static HRESULT WINAPI autosuggest_put_text(IInspectable *iface, HSTRING value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); UINT32 length = 0; const WCHAR *text = WindowsGetStringRawBuffer(value, &length); store_name(&self->text, text, length); raven_render_changed(); return S_OK; }
static HRESULT WINAPI autosuggest_get_bool_update(IInspectable *iface, boolean *value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_update_text_on_select; return S_OK; }
static HRESULT WINAPI autosuggest_put_bool_update(IInspectable *iface, boolean value)
{ AUTOSUGGEST_OWNER(iface)->autosuggest_update_text_on_select = value != FALSE; return S_OK; }
static HRESULT WINAPI autosuggest_get_placeholder(IInspectable *iface, HSTRING *value)
{ HSTRING current = AUTOSUGGEST_OWNER(iface)->autosuggest_placeholder_text; if (!value) return E_POINTER; *value = NULL; return current ? WindowsDuplicateString(current, value) : S_OK; }
static HRESULT WINAPI autosuggest_put_placeholder(IInspectable *iface, HSTRING value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); HSTRING copy = NULL; if (value && FAILED(WindowsDuplicateString(value, &copy))) return E_OUTOFMEMORY; if (self->autosuggest_placeholder_text) WindowsDeleteString(self->autosuggest_placeholder_text); self->autosuggest_placeholder_text = copy; return S_OK; }
static HRESULT WINAPI autosuggest_get_object(IInspectable *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_header; if (*value) IInspectable_AddRef(*value); return S_OK; }
static HRESULT WINAPI autosuggest_put_object(IInspectable *iface, IInspectable *value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); if (value) IInspectable_AddRef(value); if (self->autosuggest_header) IInspectable_Release(self->autosuggest_header); self->autosuggest_header = value; return S_OK; }
static HRESULT WINAPI autosuggest_get_bool_maximize(IInspectable *iface, boolean *value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_auto_maximize; return S_OK; }
static HRESULT WINAPI autosuggest_put_bool_maximize(IInspectable *iface, boolean value)
{ AUTOSUGGEST_OWNER(iface)->autosuggest_auto_maximize = value != FALSE; return S_OK; }
static HRESULT WINAPI autosuggest_get_style(IInspectable *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = AUTOSUGGEST_OWNER(iface)->autosuggest_textbox_style; if (*value) IInspectable_AddRef(*value); return S_OK; }
static HRESULT WINAPI autosuggest_put_style(IInspectable *iface, IInspectable *value)
{ struct textblock *self = AUTOSUGGEST_OWNER(iface); if (value) IInspectable_AddRef(value); if (self->autosuggest_textbox_style) IInspectable_Release(self->autosuggest_textbox_style); self->autosuggest_textbox_style = value; return S_OK; }
static HRESULT WINAPI autosuggest_add_suggestion_chosen(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&AUTOSUGGEST_OWNER(iface)->autosuggest_suggestion_chosen, handler, token); }
static HRESULT WINAPI autosuggest_remove_suggestion_chosen(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&AUTOSUGGEST_OWNER(iface)->autosuggest_suggestion_chosen, token); }
static HRESULT WINAPI autosuggest_add_text_changed(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&AUTOSUGGEST_OWNER(iface)->autosuggest_text_changed, handler, token); }
static HRESULT WINAPI autosuggest_remove_text_changed(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&AUTOSUGGEST_OWNER(iface)->autosuggest_text_changed, token); }
#undef AUTOSUGGEST_OWNER
static const struct autosuggestbox_vtbl autosuggestbox_table = {
	{ autosuggest_query, autosuggest_addref, autosuggest_release, autosuggest_iids, autosuggest_name, autosuggest_trust },
	{ (void *)autosuggest_get_height, (void *)autosuggest_put_height,
	  (void *)autosuggest_get_bool_open, (void *)autosuggest_put_bool_open,
	  (void *)autosuggest_get_member_path, (void *)autosuggest_put_member_path,
	  (void *)autosuggest_get_text, (void *)autosuggest_put_text,
	  (void *)autosuggest_get_bool_update, (void *)autosuggest_put_bool_update,
	  (void *)autosuggest_get_placeholder, (void *)autosuggest_put_placeholder,
	  (void *)autosuggest_get_object, (void *)autosuggest_put_object,
	  (void *)autosuggest_get_bool_maximize, (void *)autosuggest_put_bool_maximize,
	  (void *)autosuggest_get_style, (void *)autosuggest_put_style,
	  (void *)autosuggest_add_suggestion_chosen, (void *)autosuggest_remove_suggestion_chosen,
	  (void *)autosuggest_add_text_changed, (void *)autosuggest_remove_text_changed }
};
static struct textblock *autosuggest_control_owner(IInspectable *iface)
{ return ((struct autosuggest_control_part *)iface)->owner; }
static HRESULT WINAPI autosuggest_control_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)autosuggest_control_owner(iface), iid, out); }
static ULONG WINAPI autosuggest_control_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)autosuggest_control_owner(iface)); }
static ULONG WINAPI autosuggest_control_release(IInspectable *iface)
{ return textblock_release((textblock1 *)autosuggest_control_owner(iface)); }
static HRESULT WINAPI autosuggest_control_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)autosuggest_control_owner(iface), count, iids); }
static HRESULT WINAPI autosuggest_control_name(IInspectable *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(autosuggestbox_class, ARRAYSIZE(autosuggestbox_class)-1, name); }
static HRESULT WINAPI autosuggest_control_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static const struct autosuggest_control_vtbl autosuggest_control_table = {
	{ autosuggest_control_query, autosuggest_control_addref, autosuggest_control_release,
	  autosuggest_control_iids, autosuggest_control_name, autosuggest_control_trust },
	{
		(void *)splitview_stub_0, (void *)splitview_stub_1, (void *)splitview_stub_2, (void *)splitview_stub_3,
		(void *)splitview_stub_4, (void *)splitview_stub_5, (void *)splitview_stub_6, (void *)splitview_stub_7,
		(void *)splitview_stub_8, (void *)splitview_stub_9, (void *)splitview_stub_10, (void *)splitview_stub_11,
		(void *)splitview_stub_12, (void *)splitview_stub_13, (void *)splitview_stub_14, (void *)splitview_stub_15,
		(void *)splitview_stub_16, (void *)splitview_stub_17, (void *)splitview_stub_18, (void *)splitview_stub_19,
		(void *)splitview_stub_20, (void *)splitview_stub_0, (void *)splitview_stub_1, (void *)splitview_stub_2,
		(void *)splitview_stub_3, (void *)splitview_stub_4, (void *)splitview_stub_5, (void *)splitview_stub_6,
		(void *)splitview_stub_7, (void *)splitview_stub_8, (void *)splitview_stub_9, (void *)splitview_stub_10,
		(void *)splitview_stub_11, (void *)splitview_stub_12, (void *)splitview_stub_13, (void *)splitview_stub_14,
		(void *)splitview_stub_15, (void *)splitview_stub_16, (void *)splitview_stub_17, (void *)splitview_stub_18,
		(void *)splitview_stub_19
	}
};
static struct textblock *ui_element7_owner(IInspectable *iface)
{ return ((struct ui_element7_part *)iface)->owner; }
static HRESULT WINAPI ui_element7_query(IInspectable *iface, REFIID iid, void **out)
{ return textblock_query((textblock1 *)ui_element7_owner(iface), iid, out); }
static ULONG WINAPI ui_element7_addref(IInspectable *iface)
{ return textblock_addref((textblock1 *)ui_element7_owner(iface)); }
static ULONG WINAPI ui_element7_release(IInspectable *iface)
{ return textblock_release((textblock1 *)ui_element7_owner(iface)); }
static HRESULT WINAPI ui_element7_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return textblock_iids((textblock1 *)ui_element7_owner(iface), count, iids); }
static HRESULT WINAPI ui_element7_name(IInspectable *iface, HSTRING *name)
{ (void)iface; if (!name) return E_POINTER; return WindowsCreateString(L"Windows.UI.Xaml.UIElement", ARRAYSIZE(L"Windows.UI.Xaml.UIElement")-1, name); }
static HRESULT WINAPI ui_element7_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI ui_element7_get_keyboard_accelerators(IInspectable *iface, IInspectable **value)
{ if (!value) return E_POINTER; *value = NULL; return S_OK; }
static HRESULT WINAPI ui_element7_add_character_received(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&ui_element7_owner(iface)->ui_character_received, handler, token); }
static HRESULT WINAPI ui_element7_remove_character_received(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&ui_element7_owner(iface)->ui_character_received, token); }
static HRESULT WINAPI ui_element7_add_process_accelerators(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&ui_element7_owner(iface)->ui_process_keyboard_accelerators, handler, token); }
static HRESULT WINAPI ui_element7_remove_process_accelerators(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&ui_element7_owner(iface)->ui_process_keyboard_accelerators, token); }
static HRESULT WINAPI ui_element7_add_preview_key_down(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&ui_element7_owner(iface)->ui_preview_key_down, handler, token); }
static HRESULT WINAPI ui_element7_remove_preview_key_down(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&ui_element7_owner(iface)->ui_preview_key_down, token); }
static HRESULT WINAPI ui_element7_add_preview_key_up(IInspectable *iface, IUnknown *handler, EventRegistrationToken *token)
{ return raven_event_add(&ui_element7_owner(iface)->ui_preview_key_up, handler, token); }
static HRESULT WINAPI ui_element7_remove_preview_key_up(IInspectable *iface, EventRegistrationToken token)
{ return raven_event_remove(&ui_element7_owner(iface)->ui_preview_key_up, token); }
static HRESULT WINAPI ui_element7_try_invoke_accelerator(IInspectable *iface, IInspectable *args, boolean *handled)
{ (void)iface; (void)args; if (!handled) return E_POINTER; *handled = FALSE; return S_OK; }
static const struct ui_element7_vtbl ui_element7_table = {
	{ ui_element7_query, ui_element7_addref, ui_element7_release, ui_element7_iids, ui_element7_name, ui_element7_trust },
	{ (void *)ui_element7_get_keyboard_accelerators,
	  (void *)ui_element7_add_character_received, (void *)ui_element7_remove_character_received,
	  (void *)ui_element7_add_process_accelerators, (void *)ui_element7_remove_process_accelerators,
	  (void *)ui_element7_add_preview_key_down, (void *)ui_element7_remove_preview_key_down,
	  (void *)ui_element7_add_preview_key_up, (void *)ui_element7_remove_preview_key_up,
	  (void *)ui_element7_try_invoke_accelerator }
};

static HRESULT WINAPI textblock_name(textblock1 *iface, HSTRING *name)
{
	struct textblock *self = (struct textblock *)iface;
	const WCHAR *class_name = self->combobox ? combobox_class : self->hyperlink ? L"Windows.UI.Xaml.Documents.Hyperlink" : self->runtime_class_name;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(class_name, (UINT32)lstrlenW(class_name), name);
}

static HRESULT WINAPI textblock_trust(textblock1 *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI text_font_size(textblock1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(float *)(uintptr_t)out = ((struct textblock *)iface)->font_size;
	return S_OK;
}
static HRESULT WINAPI text_put_font_size(textblock1 *iface, uint64_t value)
{
	struct textblock *self = (struct textblock *)iface;
	const float size = float_of_word(value);
	if (size <= 0.0f)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:1093\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	self->font_size = size;
	raven_render_changed();
	return S_OK;
}
STUB1(textblock1, text_font_family)
STUB1_SET(textblock1, text_put_font_family)
STUB1(textblock1, text_font_weight)
STUB1_SET(textblock1, text_put_font_weight)
STUB1(textblock1, text_font_style)
STUB1_SET(textblock1, text_put_font_style)
STUB1(textblock1, text_font_stretch)
STUB1_SET(textblock1, text_put_font_stretch)
static HRESULT WINAPI text_spacing(textblock1 *iface, uint64_t out)
{
	if (!out) return E_POINTER;
	*(INT32 *)(uintptr_t)out = ((struct textblock *)iface)->character_spacing;
	return S_OK;
}
static HRESULT WINAPI text_put_spacing(textblock1 *iface, uint64_t value)
{
	((struct textblock *)iface)->character_spacing = (INT32)value;
	return S_OK;
}
static HRESULT WINAPI text_foreground(textblock1 *iface, uint64_t out)
{
	struct textblock *self = (struct textblock *)iface;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->foreground_brush;
	if (self->foreground_brush)
		self->foreground_brush->lpVtbl->AddRef(self->foreground_brush);
	return S_OK;
}
/* Foreground takes a Brush; like Panel.Background the composition colour brush is the brush the engine can read a colour
 * from today, and any other brush is stored without effect until the media brushes arrive. */
static HRESULT WINAPI text_put_foreground(textblock1 *iface, uint64_t value)
{
	struct textblock *self = (struct textblock *)iface;
	IInspectable *brush = (IInspectable *)(uintptr_t)value;
	COLORREF color = 0;
	BYTE alpha = 0;
	if (brush) {
		__x_ABI_CWindows_CUI_CColor read;
		if (raven_solid_brush_get_color(brush, &read) != S_OK) {
			__x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush *color_brush = NULL;
			if (SUCCEEDED(brush->lpVtbl->QueryInterface(brush,
				&IID___x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush, (void **)&color_brush)) && color_brush) {
				if (color_brush->lpVtbl->get_Color(color_brush, &read) == S_OK) {
					color = RGB(read.R, read.G, read.B);
					alpha = read.A;
				}
				color_brush->lpVtbl->Release(color_brush);
			}
		} else {
			color = RGB(read.R, read.G, read.B);
			alpha = read.A;
		}
		brush->lpVtbl->AddRef(brush);
	}
	if (self->foreground_brush)
		self->foreground_brush->lpVtbl->Release(self->foreground_brush);
	self->foreground_brush = brush;
	self->foreground = color;
	self->foreground_alpha = alpha;
	raven_render_changed();
	return S_OK;
}
STUB1(textblock1, text_wrapping)
STUB1_SET(textblock1, text_put_wrapping)
STUB1(textblock1, text_trimming)
STUB1_SET(textblock1, text_put_trimming)
STUB1(textblock1, text_alignment)
STUB1_SET(textblock1, text_put_alignment)
static HRESULT WINAPI textblock_text(textblock1 *iface, uint64_t out)
{
	struct textblock *self = (struct textblock *)iface;
	if (!out)
		return E_POINTER;
	*(HSTRING *)(uintptr_t)out = self->text;
	if (self->text)
		WindowsDuplicateString(self->text, (HSTRING *)(uintptr_t)out);
	return S_OK;
}
static HRESULT WINAPI textblock_put_text(textblock1 *iface, uint64_t value)
{
	struct textblock *self = (struct textblock *)iface;
	HSTRING string = (HSTRING)(uintptr_t)value;
	UINT32 length = 0;
	const WCHAR *text = string ? WindowsGetStringRawBuffer(string, &length) : NULL;
	static volatile LONG trace_count;
	if (InterlockedIncrement(&trace_count) <= 40) {
		char note[512];
		wsprintfA(note, "raven-xaml: TextBlock put_Text target=%p length=%lu value='%ls'\n", self, (unsigned long)length, text ? text : L"");
		raven_trace_note(note);
	}
	store_name(&self->text, text, length);
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI text_inlines(textblock1 *iface, uint64_t out)
{
	struct textblock *self = (struct textblock *)iface;
	if (!out) return E_POINTER;
	*(IInspectable **)(uintptr_t)out = (IInspectable *)self->inlines;
	if (self->inlines) self->inlines->lpVtbl->AddRef(self->inlines);
	return self->inlines ? S_OK : E_OUTOFMEMORY;
}
STUB1(textblock1, text_padding)
STUB1_SET(textblock1, text_put_padding)
STUB1(textblock1, text_line_height)
STUB1_SET(textblock1, text_put_line_height)
STUB1(textblock1, text_stacking)
STUB1_SET(textblock1, text_put_stacking)
STUB1(textblock1, text_selection_enabled)
STUB1_SET(textblock1, text_put_selection_enabled)
STUB1(textblock1, text_selected)
STUB1(textblock1, text_content_start)
STUB1(textblock1, text_content_end)
STUB1(textblock1, text_selection_start)
STUB1(textblock1, text_selection_end)
STUB1(textblock1, text_baseline)
STUB2(textblock1, text_add_selection)
STUB1(textblock1, text_remove_selection)
STUB2(textblock1, text_add_context)
STUB1(textblock1, text_remove_context)
static HRESULT WINAPI textblock_select_all(textblock1 *iface)
{
	(void)iface;
	{ raven_trace_not_implemented(__func__); return E_NOTIMPL; }
}
STUB2(textblock1, text_select)
STUB2(textblock1, text_focus)

static const __x_ABI_CWindows_CUI_CXaml_CControls_CITextBlockVtbl textblock_table = {
	.QueryInterface = textblock_query,
	.AddRef = textblock_addref,
	.Release = textblock_release,
	.GetIids = textblock_iids,
	.GetRuntimeClassName = textblock_name,
	.GetTrustLevel = textblock_trust,
	.get_FontSize = text_font_size,
	.put_FontSize = text_put_font_size,
	.get_FontFamily = text_font_family,
	.put_FontFamily = text_put_font_family,
	.get_FontWeight = text_font_weight,
	.put_FontWeight = text_put_font_weight,
	.get_FontStyle = text_font_style,
	.put_FontStyle = text_put_font_style,
	.get_FontStretch = text_font_stretch,
	.put_FontStretch = text_put_font_stretch,
	.get_CharacterSpacing = text_spacing,
	.put_CharacterSpacing = text_put_spacing,
	.get_Foreground = text_foreground,
	.put_Foreground = text_put_foreground,
	.get_TextWrapping = text_wrapping,
	.put_TextWrapping = text_put_wrapping,
	.get_TextTrimming = text_trimming,
	.put_TextTrimming = text_put_trimming,
	.get_TextAlignment = text_alignment,
	.put_TextAlignment = text_put_alignment,
	.get_Text = textblock_text,
	.put_Text = textblock_put_text,
	.get_Inlines = text_inlines,
	.get_Padding = text_padding,
	.put_Padding = text_put_padding,
	.get_LineHeight = text_line_height,
	.put_LineHeight = text_put_line_height,
	.get_LineStackingStrategy = text_stacking,
	.put_LineStackingStrategy = text_put_stacking,
	.get_IsTextSelectionEnabled = text_selection_enabled,
	.put_IsTextSelectionEnabled = text_put_selection_enabled,
	.get_SelectedText = text_selected,
	.get_ContentStart = text_content_start,
	.get_ContentEnd = text_content_end,
	.get_SelectionStart = text_selection_start,
	.get_SelectionEnd = text_selection_end,
	.get_BaselineOffset = text_baseline,
	.add_SelectionChanged = text_add_selection,
	.remove_SelectionChanged = text_remove_selection,
	.add_ContextMenuOpening = text_add_context,
	.remove_ContextMenuOpening = text_remove_context,
	.SelectAll = textblock_select_all,
	.Select = text_select,
	.Focus = text_focus,
};

static struct textblock *create_textblock_named(const WCHAR *runtime_class_name)
{
	struct textblock *textblock = ALLOC(sizeof *textblock);
	if (!textblock)
		return NULL;
	textblock->lpVtbl = &textblock_table;
	textblock->framework.lpVtbl = &textblock_framework_table;
	textblock->framework.owner = textblock;
	textblock->control.lpVtbl = &textblock_control_table;
	textblock->control.owner = textblock;
	textblock->menu_flyout_item3.lpVtbl = (const IInspectableVtbl *)&menu_flyout_item3_table;
	textblock->menu_flyout_item3.owner = textblock;
	textblock->menu_flyout_item.lpVtbl = &menu_flyout_item_table;
	textblock->menu_flyout_item.owner = textblock;
	textblock->menu_flyout_subitem.lpVtbl = (const IInspectableVtbl *)&menu_flyout_subitem_table;
	textblock->menu_flyout_subitem.owner = textblock;
	textblock->menu_flyout_subitem2.lpVtbl = (const IInspectableVtbl *)&menu_flyout_subitem2_table;
	textblock->menu_flyout_subitem2.owner = textblock;
	textblock->runtime_class_name = runtime_class_name;
	textblock->autosuggestbox.lpVtbl = &autosuggestbox_table;
	textblock->autosuggestbox.owner = textblock;
	textblock->autosuggest_control.lpVtbl = &autosuggest_control_table;
	textblock->autosuggest_control.owner = textblock;
	textblock->ui_element7.lpVtbl = &ui_element7_table;
	textblock->ui_element7.owner = textblock;
	textblock->menu_flyout.lpVtbl = &menu_flyout_table;
	textblock->menu_flyout.owner = textblock;
	textblock->flyout_base.lpVtbl = &flyout_base_table;
	textblock->flyout_base.owner = textblock;
	InitializeCriticalSection(&textblock->ui_character_received.lock);
	InitializeCriticalSection(&textblock->ui_process_keyboard_accelerators.lock);
	InitializeCriticalSection(&textblock->ui_preview_key_down.lock);
	InitializeCriticalSection(&textblock->ui_preview_key_up.lock);
	for (unsigned i = 0; i < 4; ++i)
		InitializeCriticalSection(&textblock->framework_events[i].lock);
	if (runtime_class_name == autosuggestbox_class) {
		InitializeCriticalSection(&textblock->autosuggest_suggestion_chosen.lock);
		InitializeCriticalSection(&textblock->autosuggest_text_changed.lock);
	}
	if (runtime_class_name == menu_flyout_item_class) {
		InitializeCriticalSection(&textblock->menu_flyout_item_click.lock);
		InitializeCriticalSection(&textblock->control_is_enabled_changed.lock);
	}
	element_ui_init(&textblock->ui, textblock, (element_query_function)textblock_query,
		(element_reference_function)textblock_addref, (element_reference_function)textblock_release, runtime_class_name);
	textblock->refs = 1;
	textblock->selector.lpVtbl = &selector_table;
	textblock->selector.owner = textblock;
	textblock->selected_index = -1;
	raven_tracker_part_init(&textblock->tracker, textblock, &textblock->refs,
		(raven_weak_query_fn)textblock_query);
	textblock->horizontal_alignment = textblock->vertical_alignment = 3; /* Stretch */
	/* The UWP defaults: FontSize 14 and the light theme's black foreground. */
	textblock->font_size = 14.0f;
	textblock->control_font_weight = 400;
	textblock->control_is_enabled = TRUE;
	textblock->control_tab_navigation = 1;
	textblock->control_horizontal_content_alignment = 1;
	textblock->control_vertical_content_alignment = 1;
	textblock->inlines = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	if (!textblock->inlines) {
		FREE(textblock);
		return NULL;
	}
	textblock->inlines->inline_text = TRUE;
	textblock->inlines->inline_owner = textblock;
	textblock->foreground = RGB(0, 0, 0);
	textblock->foreground_alpha = 255;
	InterlockedIncrement(&raven_xaml_objects);
	return textblock;
}

static struct textblock *create_textblock(void)
{
	return create_textblock_named(textblock_class);
}

/* Button */

struct button;

struct button1_part { const __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonVtbl *lpVtbl; struct button *owner; };
struct buttonbase_part { const __x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBaseVtbl *lpVtbl; struct button *owner; };
struct content_part { const __x_ABI_CWindows_CUI_CXaml_CControls_CIContentControlVtbl *lpVtbl; struct button *owner; };
struct control_part { const control1_vtbl *lpVtbl; struct button *owner; };

/* The FrameworkElement continuation family the frame carries (xaml_controls.c's fe2/fe3/fe4/theme parts,
 * hand-declared there the same way because mingw's windows.ui.xaml.h models none of them): the projected
 * FrameworkElement surface spreads its members across the version interfaces, and generated app code casts
 * the object to the exact version declaring the member it touches. The traced Shapr3D constructor created a
 * fresh Button through IButtonFactory and cast it to a face in this family — the traced cast message names
 * the target EETypeRva 0x1afa0, the face after the WelcomePage round's IFrameworkElement3 (0x1af60) in the
 * app's type table — and the button answered only its control faces, so the projection threw the
 * InvalidCastException the unhandled rethrow fail-fasts on. The button now carries the same family the
 * frame answers, with the same storage defaults. */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2;   /* f19104be-422a-4904-a52f-ee72010429e5 (xaml_controls.c) */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3;   /* c81c2720-5c52-4bbe-a199-2b1e34f00f70 (xaml_controls.c) */
extern const IID IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4;   /* 6b765bb3-fba3-4404-bdee-1a45d1ca5f21 (xaml_controls.c) */
extern const IID IID_frame_theme;                                     /* 792a5d91-62a1-40bf-a0ce-f9c131fcb7a7 (xaml_controls.c, IFrameworkElement6) */
struct button_framework_thickness { double left, top, right, bottom; };
typedef struct __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2 button_fe2_iface;
typedef struct __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3 button_fe3_iface;
typedef struct __x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4 button_fe4_iface;
struct button_fe2_part { const void *lpVtbl; struct button *owner; };
struct button_fe3_part { const void *lpVtbl; struct button *owner; };
struct button_fe4_part { const void *lpVtbl; struct button *owner; };
struct button_theme_part { const void *lpVtbl; struct button *owner; };
/* The three vtbls and the IFrameworkElement6 (ActualTheme) face, slot order the winmd's member order the
 * frame's tables reconstruct. */
struct button_fe2_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(button_fe2_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(button_fe2_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(button_fe2_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(button_fe2_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(button_fe2_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(button_fe2_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_RequestedTheme)(button_fe2_iface *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *put_RequestedTheme)(button_fe2_iface *, INT32);
	HRESULT (STDMETHODCALLTYPE *add_DataContextChanged)(button_fe2_iface *, IUnknown *, EventRegistrationToken *);
	HRESULT (STDMETHODCALLTYPE *remove_DataContextChanged)(button_fe2_iface *, EventRegistrationToken);
	HRESULT (STDMETHODCALLTYPE *GetBindingExpression)(button_fe2_iface *, void *, void **);
};
struct button_fe3_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(button_fe3_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(button_fe3_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(button_fe3_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(button_fe3_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(button_fe3_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(button_fe3_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *add_Loading)(button_fe3_iface *, IUnknown *, EventRegistrationToken *);
	HRESULT (STDMETHODCALLTYPE *remove_Loading)(button_fe3_iface *, EventRegistrationToken);
};
struct button_fe4_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(button_fe4_iface *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(button_fe4_iface *);
	ULONG (STDMETHODCALLTYPE *Release)(button_fe4_iface *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(button_fe4_iface *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(button_fe4_iface *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(button_fe4_iface *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_AllowFocusOnInteraction)(button_fe4_iface *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *put_AllowFocusOnInteraction)(button_fe4_iface *, INT32);
	HRESULT (STDMETHODCALLTYPE *get_FocusVisualMargin)(button_fe4_iface *, struct button_framework_thickness *);
	HRESULT (STDMETHODCALLTYPE *put_FocusVisualMargin)(button_fe4_iface *, struct button_framework_thickness);
	HRESULT (STDMETHODCALLTYPE *get_FocusVisualSecondaryThickness)(button_fe4_iface *, struct button_framework_thickness *);
	HRESULT (STDMETHODCALLTYPE *put_FocusVisualSecondaryThickness)(button_fe4_iface *, struct button_framework_thickness);
	HRESULT (STDMETHODCALLTYPE *get_FocusVisualPrimaryThickness)(button_fe4_iface *, struct button_framework_thickness *);
	HRESULT (STDMETHODCALLTYPE *put_FocusVisualPrimaryThickness)(button_fe4_iface *, struct button_framework_thickness);
	HRESULT (STDMETHODCALLTYPE *get_FocusVisualSecondaryBrush)(button_fe4_iface *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_FocusVisualSecondaryBrush)(button_fe4_iface *, IInspectable *);
	HRESULT (STDMETHODCALLTYPE *get_FocusVisualPrimaryBrush)(button_fe4_iface *, IInspectable **);
	HRESULT (STDMETHODCALLTYPE *put_FocusVisualPrimaryBrush)(button_fe4_iface *, IInspectable *);
	HRESULT (STDMETHODCALLTYPE *get_AllowFocusWhenDisabled)(button_fe4_iface *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *put_AllowFocusWhenDisabled)(button_fe4_iface *, INT32);
};
struct button_theme_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct button_theme_part *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(struct button_theme_part *);
	ULONG (STDMETHODCALLTYPE *Release)(struct button_theme_part *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(struct button_theme_part *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(struct button_theme_part *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(struct button_theme_part *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *get_ActualTheme)(struct button_theme_part *, INT32 *);
	HRESULT (STDMETHODCALLTYPE *add_ActualThemeChanged)(struct button_theme_part *, IUnknown *, EventRegistrationToken *);
	HRESULT (STDMETHODCALLTYPE *remove_ActualThemeChanged)(struct button_theme_part *, EventRegistrationToken);
};

/* Windows.UI.Xaml.IFrameworkElement itself — the interface the app's castclass of a fresh Button asks the
 * projection for (Shapr3D.dll EETypeRva 0x1afa0, name hash 0xea8ccd28 verified against the recovered .NET Native
 * ComputeNameHashCode; the app image's own interface record pairs the EEType pointer with the GUID a391d09b-4a99-
 * 4b7c-9d8d-6fa5d01f6fbf, the same value the frame's face already carries). The 47 members follow the slot order
 * the frame's face reconstructed from the winmd (xaml_controls.c): the members the button has storage for answer
 * from it, the rest keep the frame's safe shapes (null-filled out slots on E_NOTIMPL). */
struct button_framework_part { const void *lpVtbl; struct button *owner; };
struct button_framework_vtbl {
	IInspectableVtbl inspectable;
	void *slots[47];
};

struct button {
	struct button1_part first;
	struct buttonbase_part base;
	struct content_part content;
	struct control_part control;
	struct element_ui ui;
	struct raven_tracker_part tracker;
	LONG refs;
	BOOL is_loaded;
	HSTRING name;
	IInspectable *content_value;
	/* The ControlTemplate the control carries (an owned reference): put_Template and the "Template" setter route here,
	 * and the render hook answers the template's root as the control's single visual child while it is set. The stored
	 * Content is NOT rendered while a template is applied — the engine has no chrome ContentPresenter to host it (the
	 * real control's template carries one), so a template that wants the content shown must place it itself. */
	IInspectable *template_value;
	IInspectable *command, *command_parameter;
	struct raven_event_list click;
	/* The Control.IsEnabledChanged subscriptions the IControl face retains; the Click pair shares the same
	 * machinery. */
	struct raven_event_list is_enabled_changed;
	UINT32 click_mode; /* enum raven_xaml_click_mode; the zero initialization is ClickMode.Release, the platform default */
	boolean is_pressed, is_pointer_over;
	/* The size the layout pass gave the button: its Width and Height, or the cell it lays out into. The routing records the
	 * rectangle this produces and the release-within-bounds check reads it back. */
	float width, height;
	/* The Style the element was given (an owned reference); put_Style applied its setters at the put. The Background a
	 * setter carried sits in the fields below it — the control chrome does not render yet, so the colour waits for that
	 * stage the way the reference itself waited for the style stage. */
	IInspectable *style;
	IInspectable *resources;
	COLORREF color;
	BYTE alpha;
	/* The attached Grid.Row and Grid.Column this element was given; children without them lay out at cell (0, 0). The spans
	 * sit beside them in the same order the store selector uses; a child without a span reads back one track. */
	UINT32 row, column;
	UINT32 row_span, column_span;
	/* The FrameworkElement continuation storage: the fields the fe2/fe3/fe4/theme faces read and write, with
	 * the real metadata defaults (RequestedTheme from the app theme, AllowFocusOnInteraction true, the
	 * thicknesses empty, the brushes null, AllowFocusWhenDisabled false). The event lists retain the
	 * DataContextChanged / Loading / ActualThemeChanged subscriptions the version faces carry. */
	INT32 requested_theme, allow_focus_on_interaction, allow_focus_when_disabled;
	struct button_framework_thickness focus_visual_margin, focus_visual_secondary_thickness, focus_visual_primary_thickness;
	IInspectable *focus_visual_secondary_brush, *focus_visual_primary_brush;
	struct raven_event_list data_context_changed, loading, actual_theme_changed;
	struct button_fe2_part fe2;
	struct button_fe3_part fe3;
	struct button_fe4_part fe4;
	struct button_theme_part theme;
	/* The IFrameworkElement members' storage (the base face the generated cast obtains): the extents as
	 * doubles with the real metadata defaults (Width/Height NaN auto, Min 0, Max PositiveInfinity — set in
	 * create_button), the alignments Stretch, FlowDirection LeftToRight, an empty Margin, and the object
	 * members Tag and DataContext (Style and Resources ride the button's own fields). The Loaded/Unloaded/
	 * SizeChanged/LayoutUpdated pairs share the event machinery the other faces use. */
	double fw_width, fw_height, fw_min_width, fw_max_width, fw_min_height, fw_max_height;
	INT32 fw_horizontal_alignment, fw_vertical_alignment, fw_flow_direction;
	struct button_framework_thickness fw_margin;
	IInspectable *fw_tag, *fw_data_context;
	struct raven_event_list fw_loaded, fw_unloaded, fw_size_changed, fw_layout_updated;
	struct button_framework_part fw;
};

static HRESULT button_query_any(struct button *self, REFIID iid, void **out);
static ULONG button_addref(struct button *self);
static ULONG button_release(struct button *self);

#define BUTTON_PART(part, iface, prefix) \
	static HRESULT WINAPI prefix##_query(iface *This, REFIID iid, void **out) \
	{ return button_query_any(((struct part *)This)->owner, iid, out); } \
	static ULONG WINAPI prefix##_addref(iface *This) { return button_addref(((struct part *)This)->owner); } \
	static ULONG WINAPI prefix##_release(iface *This) { return button_release(((struct part *)This)->owner); } \
	static HRESULT WINAPI prefix##_iids(iface *This, ULONG *count, IID **iids) \
	{ \
		struct button *owner = ((struct part *)This)->owner; \
		HRESULT hr = element_honest_iids((element_query_function)button_query_any, owner, count, iids); \
		static int trace_gate = -1; \
		if (trace_gate < 0) { char flag[8] = ""; trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0; } \
		if (trace_gate) { \
			char line[160]; \
			wsprintfA(line, "raven-element: Button GetIids owner=%08lx%08lx hr=0x%08lx count=%u\\n", \
				(unsigned long)((uintptr_t)owner >> 32), (unsigned long)(uintptr_t)owner, (unsigned long)hr, \
				(unsigned)(count ? *count : 0)); \
			raven_trace_note(line); \
		} \
		return hr; \
	} \
	static HRESULT WINAPI prefix##_name(iface *This, HSTRING *name) \
	{ \
		struct button *owner = ((struct part *)This)->owner; \
		HRESULT hr; \
		if (!name) return E_POINTER; \
		hr = WindowsCreateString(button_class, (UINT32)lstrlenW(button_class), name); \
		static int trace_gate = -1; \
		if (trace_gate < 0) { char flag[8] = ""; trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0; } \
		if (trace_gate) { \
			char line[144]; \
			wsprintfA(line, "raven-element: Button GetRuntimeClassName owner=%08lx%08lx hr=0x%08lx\n", \
				(unsigned long)((uintptr_t)owner >> 32), (unsigned long)(uintptr_t)owner, (unsigned long)hr); \
			raven_trace_note(line); \
		} \
		return hr; \
	} \
	static HRESULT WINAPI prefix##_trust(iface *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }

BUTTON_PART(button1_part, button1, buttonp)
BUTTON_PART(buttonbase_part, __x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase, basep)
BUTTON_PART(content_part, content_control, contentp)
BUTTON_PART(control_part, control1, controlp)

static HRESULT button_query_any(struct button *self, REFIID iid, void **out)
{
	static int query_trace_gate = -1;
	if (query_trace_gate < 0) {
		char flag[8] = "";
		query_trace_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0;
	}
	if (query_trace_gate) {
		char line[176];
		wsprintfA(line, "raven-element: QI object=%08lx%08lx iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
			(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1],
			iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
		raven_trace_note(line);
	}
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
		equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton))
		*out = &self->first;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker))
		*out = &self->tracker;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase))
		*out = &self->base;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement))
		*out = &self->ui;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl))
		*out = &self->content;
	else if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIControl))
		*out = &self->control;
	else if (equal_iid(iid, &IID_frame_framework))
		*out = &self->fw;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement2))
		*out = &self->fe2;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement3))
		*out = &self->fe3;
	else if (equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CIFrameworkElement4))
		*out = &self->fe4;
	else if (equal_iid(iid, &IID_frame_theme))
		*out = &self->theme;
	else {
		/* Which face the caller asks the button for and the button refuses — the cast the .NET projection
		 * drives on a fresh Button lands here, and a refused face is the InvalidCastException shape.
		 * RAVEN_TRACE_ELEMENT_QI=1 in the guest enables it; the note rides raven-shell's RavenTrace host
		 * call, which the trace carries without the debugger play. */
		static int element_qi_gate = -1;
		if (element_qi_gate < 0) {
			char flag[8] = "";
			element_qi_gate = GetEnvironmentVariableA("RAVEN_TRACE_ELEMENT_QI", flag, sizeof flag) ? 1 : 0;
		}
		if (element_qi_gate) {
			static void (WINAPI *host_trace)(const char *);
			if (!host_trace)
				host_trace = (void (WINAPI *)(const char *))GetProcAddress(LoadLibraryW(L"ravenhost.dll"), "RavenTrace");
			if (host_trace) {
				char line[160];
				wsprintfA(line, "raven-element: refused QI %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
					(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1],
					iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
				host_trace(line);
			}
		}
		return E_NOINTERFACE;
	}
	button_addref(self);
	return S_OK;
}

static ULONG button_addref(struct button *self)
{
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG button_release(struct button *self)
{
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name)
			WindowsDeleteString(self->name);
		if (self->content_value)
			IInspectable_Release(self->content_value);
		if (self->template_value)
			IInspectable_Release(self->template_value);
		if (self->command)
			IInspectable_Release(self->command);
		if (self->command_parameter)
			IInspectable_Release(self->command_parameter);
		if (self->style)
			IInspectable_Release(self->style);
		if (self->resources)
			IInspectable_Release(self->resources);
		raven_event_close(&self->click);
		DeleteCriticalSection(&self->click.lock);
		raven_event_close(&self->is_enabled_changed);
		DeleteCriticalSection(&self->is_enabled_changed.lock);
		raven_event_close(&self->data_context_changed);
		DeleteCriticalSection(&self->data_context_changed.lock);
		raven_event_close(&self->loading);
		DeleteCriticalSection(&self->loading.lock);
		raven_event_close(&self->actual_theme_changed);
		DeleteCriticalSection(&self->actual_theme_changed.lock);
		if (self->focus_visual_secondary_brush)
			IInspectable_Release(self->focus_visual_secondary_brush);
		if (self->focus_visual_primary_brush)
			IInspectable_Release(self->focus_visual_primary_brush);
		element_ui_release(&self->ui);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

/* The FrameworkElement continuation members: RequestedTheme (FE2) rides the button's theme field, the
 * DataContextChanged / Loading / ActualThemeChanged pairs retain through the shared event lists, the FE4
 * focus-visual scalars/thicknesses/brushes store over the button's own fields with the metadata defaults,
 * GetBindingExpression answers the null a no-binding runtime answers. The ABI shapes mirror the frame's
 * fe2/fe3/fe4/theme tables (xaml_controls.c). */
#define BUTTON_FE_BOILERPLATE(prefix, iface_type, part_type) \
	static HRESULT WINAPI prefix##_query(iface_type *This, REFIID iid, void **out) \
	{ return button_query_any(((struct part_type *)This)->owner, iid, out); } \
	static ULONG WINAPI prefix##_addref(iface_type *This) { return button_addref(((struct part_type *)This)->owner); } \
	static ULONG WINAPI prefix##_release(iface_type *This) { return button_release(((struct part_type *)This)->owner); } \
	static HRESULT WINAPI prefix##_iids(iface_type *This, ULONG *count, IID **iids) \
	{ return element_honest_iids((element_query_function)button_query_any, ((struct part_type *)This)->owner, count, iids); } \
	static HRESULT WINAPI prefix##_name(iface_type *This, HSTRING *name) \
	{ (void)This; if (!name) return E_POINTER; return WindowsCreateString(button_class, (UINT32)lstrlenW(button_class), name); } \
	static HRESULT WINAPI prefix##_trust(iface_type *This, TrustLevel *level) \
	{ (void)This; return inspectable_trust(level); }
BUTTON_FE_BOILERPLATE(button_fe2, button_fe2_iface, button_fe2_part)
BUTTON_FE_BOILERPLATE(button_fe3, button_fe3_iface, button_fe3_part)
BUTTON_FE_BOILERPLATE(button_fe4, button_fe4_iface, button_fe4_part)
BUTTON_FE_BOILERPLATE(button_theme, struct button_theme_part, button_theme_part)
static HRESULT WINAPI button_fe2_get_requested_theme(button_fe2_iface *This, INT32 *out)
{ (void)This; if (!out) return E_POINTER; *out = ((struct button_fe2_part *)This)->owner->requested_theme; return S_OK; }
static HRESULT WINAPI button_fe2_put_requested_theme(button_fe2_iface *This, INT32 value)
{ ((struct button_fe2_part *)This)->owner->requested_theme = value; return S_OK; }
static HRESULT WINAPI button_fe2_add_data_context_changed(button_fe2_iface *This, IUnknown *handler, EventRegistrationToken *token)
{ if (!handler || !token) return E_POINTER; return raven_event_add(&((struct button_fe2_part *)This)->owner->data_context_changed, handler, token); }
static HRESULT WINAPI button_fe2_remove_data_context_changed(button_fe2_iface *This, EventRegistrationToken token)
{ return raven_event_remove(&((struct button_fe2_part *)This)->owner->data_context_changed, token); }
static HRESULT WINAPI button_fe2_get_binding_expression(button_fe2_iface *This, void *dp, void **out)
{ (void)This; (void)dp; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI button_fe3_add_loading(button_fe3_iface *This, IUnknown *handler, EventRegistrationToken *token)
{ if (!handler || !token) return E_POINTER; return raven_event_add(&((struct button_fe3_part *)This)->owner->loading, handler, token); }
static HRESULT WINAPI button_fe3_remove_loading(button_fe3_iface *This, EventRegistrationToken token)
{ return raven_event_remove(&((struct button_fe3_part *)This)->owner->loading, token); }
#define BUTTON_FE4_INT(name, field) \
	static HRESULT WINAPI button_fe4_get_##name(button_fe4_iface *This, INT32 *out) \
	{ (void)This; if (!out) return E_POINTER; *out = ((struct button_fe4_part *)This)->owner->field; return S_OK; } \
	static HRESULT WINAPI button_fe4_put_##name(button_fe4_iface *This, INT32 value) \
	{ ((struct button_fe4_part *)This)->owner->field = value; return S_OK; }
BUTTON_FE4_INT(AllowFocusOnInteraction, allow_focus_on_interaction)
BUTTON_FE4_INT(AllowFocusWhenDisabled, allow_focus_when_disabled)
#undef BUTTON_FE4_INT
#define BUTTON_FE4_THICKNESS(name, field) \
	static HRESULT WINAPI button_fe4_get_##name(button_fe4_iface *This, struct button_framework_thickness *out) \
	{ (void)This; if (!out) return E_POINTER; *out = ((struct button_fe4_part *)This)->owner->field; return S_OK; } \
	static HRESULT WINAPI button_fe4_put_##name(button_fe4_iface *This, struct button_framework_thickness value) \
	{ ((struct button_fe4_part *)This)->owner->field = value; return S_OK; }
BUTTON_FE4_THICKNESS(FocusVisualMargin, focus_visual_margin)
BUTTON_FE4_THICKNESS(FocusVisualSecondaryThickness, focus_visual_secondary_thickness)
BUTTON_FE4_THICKNESS(FocusVisualPrimaryThickness, focus_visual_primary_thickness)
#undef BUTTON_FE4_THICKNESS
#define BUTTON_FE4_BRUSH(name, field) \
	static HRESULT WINAPI button_fe4_get_##name(button_fe4_iface *This, IInspectable **out) \
	{ if (!out) return E_POINTER; *out = ((struct button_fe4_part *)This)->owner->field; if (*out) IInspectable_AddRef(*out); return S_OK; } \
	static HRESULT WINAPI button_fe4_put_##name(button_fe4_iface *This, IInspectable *value) \
	{ \
		struct button *self = ((struct button_fe4_part *)This)->owner; \
		if (value) IInspectable_AddRef(value); \
		if (self->field) IInspectable_Release(self->field); \
		self->field = value; return S_OK; \
	}
BUTTON_FE4_BRUSH(FocusVisualSecondaryBrush, focus_visual_secondary_brush)
BUTTON_FE4_BRUSH(FocusVisualPrimaryBrush, focus_visual_primary_brush)
#undef BUTTON_FE4_BRUSH
static HRESULT WINAPI button_theme_get_actual_theme(struct button_theme_part *This, INT32 *out)
{ (void)This; if (!out) return E_POINTER; *out = 1; return S_OK; } /* the app theme the frame's face answers */
static HRESULT WINAPI button_theme_add_actual_theme_changed(struct button_theme_part *This, IUnknown *handler, EventRegistrationToken *token)
{ if (!handler || !token) return E_POINTER; return raven_event_add(&((struct button_theme_part *)This)->owner->actual_theme_changed, handler, token); }
static HRESULT WINAPI button_theme_remove_actual_theme_changed(struct button_theme_part *This, EventRegistrationToken token)
{ return raven_event_remove(&((struct button_theme_part *)This)->owner->actual_theme_changed, token); }
static const struct button_fe2_vtbl button_fe2_table = {
	button_fe2_query, button_fe2_addref, button_fe2_release,
	button_fe2_iids, button_fe2_name, button_fe2_trust,
	button_fe2_get_requested_theme, button_fe2_put_requested_theme,
	button_fe2_add_data_context_changed, button_fe2_remove_data_context_changed,
	button_fe2_get_binding_expression,
};
static const struct button_fe3_vtbl button_fe3_table = {
	button_fe3_query, button_fe3_addref, button_fe3_release,
	button_fe3_iids, button_fe3_name, button_fe3_trust,
	button_fe3_add_loading, button_fe3_remove_loading,
};
static const struct button_fe4_vtbl button_fe4_table = {
	button_fe4_query, button_fe4_addref, button_fe4_release,
	button_fe4_iids, button_fe4_name, button_fe4_trust,
	button_fe4_get_AllowFocusOnInteraction, button_fe4_put_AllowFocusOnInteraction,
	button_fe4_get_FocusVisualMargin, button_fe4_put_FocusVisualMargin,
	button_fe4_get_FocusVisualSecondaryThickness, button_fe4_put_FocusVisualSecondaryThickness,
	button_fe4_get_FocusVisualPrimaryThickness, button_fe4_put_FocusVisualPrimaryThickness,
	button_fe4_get_FocusVisualSecondaryBrush, button_fe4_put_FocusVisualSecondaryBrush,
	button_fe4_get_FocusVisualPrimaryBrush, button_fe4_put_FocusVisualPrimaryBrush,
	button_fe4_get_AllowFocusWhenDisabled, button_fe4_put_AllowFocusWhenDisabled,
};
static const struct button_theme_vtbl button_theme_table = {
	button_theme_query, button_theme_addref, button_theme_release,
	button_theme_iids, button_theme_name, button_theme_trust,
	button_theme_get_actual_theme, button_theme_add_actual_theme_changed,
	button_theme_remove_actual_theme_changed,
};

/* The IFrameworkElement base face's members, in the winmd slot order the frame's face documents. */
static HRESULT WINAPI button_fw_query(struct button_framework_part *This, REFIID iid, void **out)
{ return button_query_any(This->owner, iid, out); }
static ULONG WINAPI button_fw_addref(struct button_framework_part *This)
{ return button_addref(This->owner); }
static ULONG WINAPI button_fw_release(struct button_framework_part *This)
{ return button_release(This->owner); }
static HRESULT WINAPI button_fw_iids(struct button_framework_part *This, ULONG *count, IID **iids)
{ return element_honest_iids((element_query_function)button_query_any, This->owner, count, iids); }
static HRESULT WINAPI button_fw_name_iface(struct button_framework_part *This, HSTRING *name)
{ (void)This; if (!name) return E_POINTER; return WindowsCreateString(button_class, (UINT32)lstrlenW(button_class), name); }
static HRESULT WINAPI button_fw_trust_iface(struct button_framework_part *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI button_fw_triggers(struct button_framework_part *This, IInspectable **out)
{ (void)This; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI button_fw_get_resources(struct button_framework_part *This, IInspectable **out)
{ if (!out) return E_POINTER; *out = This->owner->resources; if (*out) IInspectable_AddRef(*out); return S_OK; }
static HRESULT WINAPI button_fw_put_resources(struct button_framework_part *This, IInspectable *value)
{
	struct button *self = This->owner;
	if (value) IInspectable_AddRef(value);
	if (self->resources) IInspectable_Release(self->resources);
	self->resources = value;
	return S_OK;
}
#define BUTTON_FW_OBJECT(name, field) \
	static HRESULT WINAPI button_fw_get_##name(struct button_framework_part *This, IInspectable **out) \
	{ if (!out) return E_POINTER; *out = This->owner->field; if (*out) IInspectable_AddRef(*out); return S_OK; } \
	static HRESULT WINAPI button_fw_put_##name(struct button_framework_part *This, IInspectable *value) \
	{ \
		struct button *self = This->owner; \
		if (value) IInspectable_AddRef(value); \
		if (self->field) IInspectable_Release(self->field); \
		self->field = value; return S_OK; \
	}
BUTTON_FW_OBJECT(Tag, fw_tag)
BUTTON_FW_OBJECT(Style, style)
#undef BUTTON_FW_OBJECT
static HRESULT WINAPI button_fw_get_DataContext(struct button_framework_part *This, IInspectable **out)
{
	static volatile LONG trace_count;
	struct button *self = This->owner;
	if (!out) return E_POINTER;
	*out = self->fw_data_context;
	if (*out) IInspectable_AddRef(*out);
	if (InterlockedIncrement(&trace_count) <= 32) {
		char note[128];
		wsprintfA(note, "raven-xaml: Button DataContext read owner=%08lx%08lx present=%u\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self, self->fw_data_context != NULL);
		raven_trace_note(note);
	}
	return S_OK;
}
static HRESULT WINAPI button_fw_put_DataContext(struct button_framework_part *This, IInspectable *value)
{
	struct button *self = This->owner;
	char note[128];
	wsprintfA(note, "raven-xaml: Button DataContext set present=%u owner=%08lx%08lx value=%08lx%08lx\n",
		value != NULL, (unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
		(unsigned long)((uintptr_t)value >> 32), (unsigned long)(uintptr_t)value);
	raven_trace_note(note);
	if (value) IInspectable_AddRef(value);
	if (self->fw_data_context) IInspectable_Release(self->fw_data_context);
	self->fw_data_context = value;
	return S_OK;
}
static HRESULT WINAPI button_fw_get_language(struct button_framework_part *This, HSTRING *out)
{ (void)This; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI button_fw_put_language(struct button_framework_part *This, HSTRING value)
{ (void)This; (void)value; return S_OK; }
#define BUTTON_FW_ACTUAL(name, field) \
	static HRESULT WINAPI button_fw_get_##name(struct button_framework_part *This, double *out) \
	{ if (!out) return E_POINTER; *out = (double)This->owner->field; return S_OK; }
BUTTON_FW_ACTUAL(ActualWidth, width)
BUTTON_FW_ACTUAL(ActualHeight, height)
#undef BUTTON_FW_ACTUAL
#define BUTTON_FW_DOUBLE(name, field) \
	static HRESULT WINAPI button_fw_get_##name(struct button_framework_part *This, double *out) \
	{ if (!out) return E_POINTER; *out = This->owner->field; return S_OK; } \
	static HRESULT WINAPI button_fw_put_##name(struct button_framework_part *This, double value) \
	{ This->owner->field = value; raven_render_changed(); return S_OK; }
BUTTON_FW_DOUBLE(Width, fw_width)
BUTTON_FW_DOUBLE(Height, fw_height)
BUTTON_FW_DOUBLE(MinWidth, fw_min_width)
BUTTON_FW_DOUBLE(MaxWidth, fw_max_width)
BUTTON_FW_DOUBLE(MinHeight, fw_min_height)
BUTTON_FW_DOUBLE(MaxHeight, fw_max_height)
#undef BUTTON_FW_DOUBLE
#define BUTTON_FW_INT(name, field) \
	static HRESULT WINAPI button_fw_get_##name(struct button_framework_part *This, INT32 *out) \
	{ if (!out) return E_POINTER; *out = This->owner->field; return S_OK; } \
	static HRESULT WINAPI button_fw_put_##name(struct button_framework_part *This, INT32 value) \
	{ This->owner->field = value; return S_OK; }
BUTTON_FW_INT(HorizontalAlignment, fw_horizontal_alignment)
BUTTON_FW_INT(VerticalAlignment, fw_vertical_alignment)
BUTTON_FW_INT(FlowDirection, fw_flow_direction)
#undef BUTTON_FW_INT
static HRESULT WINAPI button_fw_get_margin(struct button_framework_part *This, struct button_framework_thickness *out)
{ if (!out) return E_POINTER; *out = This->owner->fw_margin; return S_OK; }
static HRESULT WINAPI button_fw_put_margin(struct button_framework_part *This, struct button_framework_thickness value)
{ This->owner->fw_margin = value; return S_OK; }
static HRESULT WINAPI button_fw_get_name(struct button_framework_part *This, HSTRING *out)
{ if (!out) return E_POINTER; return WindowsDuplicateString(This->owner->name, out); }
static HRESULT WINAPI button_fw_put_name(struct button_framework_part *This, HSTRING value)
{
	struct button *self = This->owner;
	HSTRING copy = NULL;
	HRESULT hr = WindowsDuplicateString(value, &copy);
	if (FAILED(hr)) return hr;
	if (self->name) WindowsDeleteString(self->name);
	self->name = copy;
	{
		UINT32 length = 0;
		const WCHAR *text = WindowsGetStringRawBuffer(value, &length);
		char name[64] = {0}, note[160];
		if (text && length)
			WideCharToMultiByte(CP_UTF8, 0, text, (int)length, name, sizeof(name) - 1, NULL, NULL);
		wsprintfA(note, "raven-xaml: Button Name owner=%08lx%08lx name=%s\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self, name);
		raven_trace_note(note);
	}
	return S_OK;
}
static HRESULT WINAPI button_fw_get_base_uri(struct button_framework_part *This, IInspectable **out)
{ (void)This; if (!out) return E_POINTER; *out = NULL; return S_OK; }
static HRESULT WINAPI button_fw_get_parent(struct button_framework_part *This, IInspectable **out)
{ (void)This; if (!out) return E_POINTER; *out = NULL; return S_OK; }
#define BUTTON_FW_EVENT(name, list) \
	static HRESULT WINAPI button_fw_add_##name(struct button_framework_part *This, IUnknown *handler, EventRegistrationToken *token) \
	{ if (!handler || !token) return E_POINTER; return raven_event_add(&This->owner->list, handler, token); } \
	static HRESULT WINAPI button_fw_remove_##name(struct button_framework_part *This, EventRegistrationToken token) \
	{ return raven_event_remove(&This->owner->list, token); }
static HRESULT WINAPI button_fw_add_loaded(struct button_framework_part *This, IUnknown *handler, EventRegistrationToken *token)
{ if (!handler || !token) return E_POINTER; raven_trace_note("raven-xaml: Button Loaded handler registered\n"); return raven_event_add(&This->owner->fw_loaded, handler, token); }
static HRESULT WINAPI button_fw_remove_loaded(struct button_framework_part *This, EventRegistrationToken token)
{ return raven_event_remove(&This->owner->fw_loaded, token); }
BUTTON_FW_EVENT(unloaded, fw_unloaded)
BUTTON_FW_EVENT(size_changed, fw_size_changed)
BUTTON_FW_EVENT(layout_updated, fw_layout_updated)
#undef BUTTON_FW_EVENT
static HRESULT WINAPI button_fw_find_name(struct button_framework_part *This, HSTRING name, IInspectable **out)
{ (void)This; (void)name; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static HRESULT WINAPI button_fw_set_binding(struct button_framework_part *This, void *dp, void *binding)
{ (void)This; (void)dp; (void)binding; raven_trace_note("raven-xaml: Button SetBinding called\n"); return E_NOTIMPL; }
/* The part's member functions take the part-typed first parameter; the IInspectable vtbl's slots cast them the
 * way the engine's part tables cast their typed handlers ((element_query_function) and friends). */
typedef HRESULT (STDMETHODCALLTYPE *button_fw_qi_t)(IInspectable *, REFIID, void **);
typedef ULONG (STDMETHODCALLTYPE *button_fw_ref_t)(IInspectable *);
typedef HRESULT (STDMETHODCALLTYPE *button_fw_iids_t)(IInspectable *, ULONG *, IID **);
typedef HRESULT (STDMETHODCALLTYPE *button_fw_name_t)(IInspectable *, HSTRING *);
typedef HRESULT (STDMETHODCALLTYPE *button_fw_trust_t)(IInspectable *, TrustLevel *);
static const struct button_framework_vtbl button_framework_table = {
	{
		(button_fw_qi_t)button_fw_query,
		(button_fw_ref_t)button_fw_addref,
		(button_fw_ref_t)button_fw_release,
		(button_fw_iids_t)button_fw_iids,
		(button_fw_name_t)button_fw_name_iface,
		(button_fw_trust_t)button_fw_trust_iface,
	},
	{
		(void *)button_fw_triggers,                 /* 6  get_Triggers */
		(void *)button_fw_get_resources,            /* 7  get_Resources */
		(void *)button_fw_put_resources,            /* 8  put_Resources */
		(void *)button_fw_get_Tag,                  /* 9  get_Tag */
		(void *)button_fw_put_Tag,                  /* 10 put_Tag */
		(void *)button_fw_get_language,             /* 11 get_Language */
		(void *)button_fw_put_language,             /* 12 put_Language */
		(void *)button_fw_get_ActualWidth,          /* 13 get_ActualWidth */
		(void *)button_fw_get_ActualHeight,         /* 14 get_ActualHeight */
		(void *)button_fw_get_Width,                /* 15 get_Width */
		(void *)button_fw_put_Width,                /* 16 put_Width */
		(void *)button_fw_get_Height,               /* 17 get_Height */
		(void *)button_fw_put_Height,               /* 18 put_Height */
		(void *)button_fw_get_MinWidth,             /* 19 get_MinWidth */
		(void *)button_fw_put_MinWidth,             /* 20 put_MinWidth */
		(void *)button_fw_get_MaxWidth,             /* 21 get_MaxWidth */
		(void *)button_fw_put_MaxWidth,             /* 22 put_MaxWidth */
		(void *)button_fw_get_MinHeight,            /* 23 get_MinHeight */
		(void *)button_fw_put_MinHeight,            /* 24 put_MinHeight */
		(void *)button_fw_get_MaxHeight,            /* 25 get_MaxHeight */
		(void *)button_fw_put_MaxHeight,            /* 26 put_MaxHeight */
		(void *)button_fw_get_HorizontalAlignment,  /* 27 get_HorizontalAlignment */
		(void *)button_fw_put_HorizontalAlignment,  /* 28 put_HorizontalAlignment */
		(void *)button_fw_get_VerticalAlignment,    /* 29 get_VerticalAlignment */
		(void *)button_fw_put_VerticalAlignment,    /* 30 put_VerticalAlignment */
		(void *)button_fw_get_margin,               /* 31 get_Margin */
		(void *)button_fw_put_margin,               /* 32 put_Margin */
		(void *)button_fw_get_name,                 /* 33 get_Name */
		(void *)button_fw_put_name,                 /* 34 put_Name */
		(void *)button_fw_get_base_uri,             /* 35 get_BaseUri */
		(void *)button_fw_get_DataContext,          /* 36 get_DataContext */
		(void *)button_fw_put_DataContext,          /* 37 put_DataContext */
		(void *)button_fw_get_Style,                /* 38 get_Style */
		(void *)button_fw_put_Style,                /* 39 put_Style */
		(void *)button_fw_get_parent,               /* 40 get_Parent */
		(void *)button_fw_get_FlowDirection,        /* 41 get_FlowDirection */
		(void *)button_fw_put_FlowDirection,        /* 42 put_FlowDirection */
		(void *)button_fw_add_loaded, (void *)button_fw_remove_loaded,
		(void *)button_fw_add_unloaded, (void *)button_fw_remove_unloaded,
		(void *)button_fw_add_size_changed, (void *)button_fw_remove_size_changed,
		(void *)button_fw_add_layout_updated, (void *)button_fw_remove_layout_updated,
		(void *)button_fw_find_name,                /* 51 FindName */
		(void *)button_fw_set_binding               /* 52 SetBinding */
	}
};
/* IButton declares no members of its own. */

/* The RoutedEventArgs snapshot a Click raise carries: an IInspectable with the runtime class name, since the event carries no
 * data until the routed-event stage of the engine. */
struct routed_arguments {
	const IInspectableVtbl *lpVtbl;
	LONG refs;
};

static HRESULT WINAPI routed_query(IInspectable *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct routed_arguments *)iface)->refs);
	*out = iface;
	return S_OK;
}
static ULONG WINAPI routed_addref(IInspectable *iface)
{
	return (ULONG)InterlockedIncrement(&((struct routed_arguments *)iface)->refs);
}
static ULONG WINAPI routed_release(IInspectable *iface)
{
	struct routed_arguments *self = (struct routed_arguments *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI routed_iids(IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}
static HRESULT WINAPI routed_name(IInspectable *iface, HSTRING *name)
{
	static const WCHAR routed_class[] = L"Windows.UI.Xaml.RoutedEventArgs";
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(routed_class, (UINT32)lstrlenW(routed_class), name);
}
static HRESULT WINAPI routed_trust(IInspectable *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}
static const IInspectableVtbl routed_table = {
	routed_query, routed_addref, routed_release, routed_iids, routed_name, routed_trust
};

IInspectable *raven_xaml_routed_event_args_create(void)
{
	struct routed_arguments *args = ALLOC(sizeof *args);
	if (!args)
		return NULL;
	args->lpVtbl = &routed_table;
	args->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	return (IInspectable *)args;
}

static void element_loaded_raise(struct raven_event_list *events, IInspectable *sender)
{
	IUnknown **handlers = NULL;
	ULONG count = 0;
	if (FAILED(raven_event_snapshot(events, &handlers, &count)) || !count)
		return;
	char note[96];
	wsprintfA(note, "raven-xaml: element Loaded event dispatch handlers=%u\n", (unsigned)count);
	raven_trace_note(note);
	IInspectable *args = raven_xaml_routed_event_args_create();
	typedef HRESULT (STDMETHODCALLTYPE *loaded_invoke)(IUnknown *, IInspectable *, IInspectable *);
	for (ULONG index = 0; index < count; ++index) {
		if (args) {
			loaded_invoke invoke = (loaded_invoke)(*(void ***)handlers[index])[3];
			invoke(handlers[index], sender, args);
		}
		IUnknown_Release(handlers[index]);
	}
	if (args)
		IInspectable_Release(args);
	FREE(handlers);
}

static void element_loaded_walk(IInspectable *element, unsigned depth)
{
	if (!element || depth > 64)
		return;
	__x_ABI_CWindows_CUI_CXaml_CIUIElement *ui = NULL;
	if (SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CIUIElement,
		(void **)&ui)) && ui) {
		struct element_ui *part = (struct element_ui *)ui;
		if (part->class_name && lstrcmpW(part->class_name, button_class) == 0) {
			struct button *button = part->owner;
			if (!button->is_loaded) {
				button->is_loaded = TRUE;
				element_loaded_raise(&button->fw_loaded, (IInspectable *)&button->first);
			}
		} else if (part->class_name && (lstrcmpW(part->class_name, grid_class) == 0 ||
			lstrcmpW(part->class_name, stackpanel_class) == 0 || lstrcmpW(part->class_name, border_class) == 0)) {
			struct grid *grid = part->owner;
			if (!grid->is_loaded) {
				grid->is_loaded = TRUE;
				element_loaded_raise(&grid->framework_events[0], (IInspectable *)&grid->first);
			}
		}
		ui->lpVtbl->Release(ui);
	}
	enum element_render_kind kind = element_render_none;
	COLORREF color = 0;
	BYTE alpha = 0;
	float width = 0, height = 0;
	UINT32 child_count = 0;
	if (FAILED(raven_xaml_element_render_info(element, &kind, &color, &alpha, &width, &height, &child_count)))
		return;
	for (UINT32 index = 0; index < child_count; ++index) {
		IInspectable *child = NULL;
		HRESULT result = E_NOINTERFACE;
		if (kind == element_render_grid)
			result = raven_xaml_grid_render_child(element, index, &child);
		else if (kind == element_render_panel)
			result = raven_xaml_panel_render_child(element, index, &child);
		else if (kind == element_render_frame)
			result = raven_xaml_frame_render_child(element, &child);
		else if (kind == element_render_button && index == 0)
			result = raven_xaml_element_template_child(element, &child);
		if (SUCCEEDED(result) && child) {
			element_loaded_walk(child, depth + 1);
			IInspectable_Release(child);
		}
	}
}

void raven_xaml_element_loaded_tree(IInspectable *root)
{
	element_loaded_walk(root, 0);
}

static void button_raise_click(struct button *self)
{
	IUnknown **handlers = NULL;
	ULONG count = 0;
	if (FAILED(raven_event_snapshot(&self->click, &handlers, &count)))
		return;
	{
		UINT32 name_length = 0;
		const WCHAR *name_text = WindowsGetStringRawBuffer(self->name, &name_length);
		char name[64] = {0}, note[192];
		if (name_text && name_length)
			WideCharToMultiByte(CP_UTF8, 0, name_text, (int)name_length, name, sizeof(name) - 1, NULL, NULL);
		wsprintfA(note, "raven-xaml: Button Click target=%08lx%08lx name=%s handlers=%lu command=%08lx%08lx parameter=%08lx%08lx\n",
			(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self, name, (unsigned long)count,
			(unsigned long)((uintptr_t)self->command >> 32), (unsigned long)(uintptr_t)self->command,
			(unsigned long)((uintptr_t)self->command_parameter >> 32), (unsigned long)(uintptr_t)self->command_parameter);
		raven_trace_note(note);
		IUnknown *identity = NULL;
		HRESULT identity_hr = IInspectable_QueryInterface((IInspectable *)&self->first, &IID_IUnknown, (void **)&identity);
		wsprintfA(note, "raven-xaml: Button Click identity hr=0x%08lx identity=%08lx%08lx\n",
			(unsigned long)identity_hr, (unsigned long)((uintptr_t)identity >> 32), (unsigned long)(uintptr_t)identity);
		raven_trace_note(note);
		if (identity) IUnknown_Release(identity);
	}
	if (count) {
		IInspectable *args = raven_xaml_routed_event_args_create();
		if (args) {
			for (ULONG index = 0; index < count; ++index) {
				__FITypedEventHandler_2_Windows__CObject_Windows__CUI__CXaml__CRoutedEventArgs *handler =
					(void *)handlers[index];
				{
					char note[128];
					wsprintfA(note, "raven-xaml: Button Click Invoke target=%p handler=%p index=%lu\n",
						self, handler, (unsigned long)index);
					raven_trace_note(note);
				}
				const HRESULT invoked = handler->lpVtbl->Invoke(handler, (IInspectable *)&self->first,
					(__x_ABI_CWindows_CUI_CXaml_CRoutedEventArgs *)args);
				{
					char note[128];
					wsprintfA(note, "raven-xaml: Button Click Invoke result=0x%08lx\n", (unsigned long)invoked);
					raven_trace_note(note);
				}
				IUnknown_Release(handlers[index]);
			}
			args->lpVtbl->Release(args);
		} else {
			for (ULONG index = 0; index < count; ++index)
				IUnknown_Release(handlers[index]);
		}
	}
	FREE(handlers);
}

/* The automation raise: the peer's Invoke reaches the button's Click through the button's own raise, the way the pointer
 * behavior does, but independent of the click mode — the real ButtonAutomationPeer.Invoke calls OnClick directly, so a
 * Release-mode button still clicks. A non-button answers nothing. */
void raven_xaml_button_invoke(IInspectable *element)
{
	button1 *button = NULL;
	if (!element || FAILED(element->lpVtbl->QueryInterface(element,
		&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) || !button)
		return;
	button_raise_click(((struct button1_part *)button)->owner);
	button->lpVtbl->Release(button);
}

/* The internal pointer behavior of the button, run before the application's handlers: IsPressed follows the press, and Click
 * follows the click mode — ClickMode.Release raises on a release within the button's bounds (the press reached the button
 * because it was the hit target, so only the release position needs the bounds check), ClickMode.Press on the press,
 * ClickMode.Hover on the entry. */
static void button_pointer_behavior(void *owner, IInspectable *element, enum raven_element_pointer kind,
	__x_ABI_CWindows_CUI_CCore_CIPointerEventArgs *args)
{
	struct button *self = owner;
	switch (kind) {
	case RAVEN_ELEMENT_POINTER_ENTERED:
		self->is_pointer_over = TRUE;
		if (self->click_mode == raven_xaml_click_hover)
			button_raise_click(self);
		break;
	case RAVEN_ELEMENT_POINTER_EXITED:
		self->is_pointer_over = FALSE;
		break;
	case RAVEN_ELEMENT_POINTER_PRESSED:
		self->is_pressed = TRUE;
		if (self->click_mode == raven_xaml_click_press)
			button_raise_click(self);
		break;
	case RAVEN_ELEMENT_POINTER_RELEASED: {
		const boolean was_pressed = self->is_pressed;
		self->is_pressed = FALSE;
		if (self->click_mode == raven_xaml_click_release && was_pressed) {
			__x_ABI_CWindows_CUI_CInput_CIPointerPoint *point = NULL;
			__x_ABI_CWindows_CFoundation_CPoint position = {0, 0};
			if (__x_ABI_CWindows_CUI_CCore_CIPointerEventArgs_get_CurrentPoint(args, &point) == S_OK && point) {
				__x_ABI_CWindows_CUI_CInput_CIPointerPoint_get_Position(point, &position);
				point->lpVtbl->Release(point);
			}
			if (raven_input_element_contains(element, &position))
				button_raise_click(self);
		}
		break;
	}
	default:
		break;
	}
}

static HRESULT WINAPI base_get_click_mode(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t out)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(enum raven_xaml_click_mode *)(uintptr_t)out = (enum raven_xaml_click_mode)self->click_mode;
	return S_OK;
}
static HRESULT WINAPI base_put_click_mode(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t value)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (value > raven_xaml_click_hover)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:1551\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	self->click_mode = (UINT32)value;
	return S_OK;
}
static HRESULT WINAPI base_get_is_pointer_over(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t out)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(boolean *)(uintptr_t)out = self->is_pointer_over;
	return S_OK;
}
static HRESULT WINAPI base_get_is_pressed(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t out)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(boolean *)(uintptr_t)out = self->is_pressed;
	return S_OK;
}
static HRESULT WINAPI base_get_command(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t out)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->command;
	if (self->command)
		IInspectable_AddRef(self->command);
	return S_OK;
}
static HRESULT WINAPI base_put_command(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t value)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	IInspectable *command = (IInspectable *)(uintptr_t)value;
	char note[128];
	wsprintfA(note, "raven-xaml: Button put_Command value=%08lx\n", (unsigned long)(uintptr_t)command);
	raven_trace_note(note);
	if (command)
		IInspectable_AddRef(command);
	if (self->command)
		IInspectable_Release(self->command);
	self->command = command;
	return S_OK;
}
static HRESULT WINAPI base_get_command_parameter(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t out)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->command_parameter;
	if (self->command_parameter)
		IInspectable_AddRef(self->command_parameter);
	return S_OK;
}
static HRESULT WINAPI base_put_command_parameter(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t value)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	IInspectable *parameter = (IInspectable *)(uintptr_t)value;
	if (parameter)
		IInspectable_AddRef(parameter);
	if (self->command_parameter)
		IInspectable_Release(self->command_parameter);
	self->command_parameter = parameter;
	return S_OK;
}
static HRESULT WINAPI base_add_click(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t handler, uint64_t token)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	char note[128];
	wsprintfA(note, "raven-xaml: Button add_Click target=%08lx%08lx handler=%08lx%08lx\n",
		(unsigned long)((uintptr_t)self >> 32), (unsigned long)(uintptr_t)self,
		(unsigned long)((uintptr_t)handler >> 32), (unsigned long)(uintptr_t)handler);
	raven_trace_note(note);
	return raven_event_add(&self->click, (IUnknown *)(uintptr_t)handler, (EventRegistrationToken *)(uintptr_t)token);
}
static HRESULT WINAPI base_remove_click(__x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBase *This, uint64_t token)
{
	struct button *self = ((struct buttonbase_part *)This)->owner;
	EventRegistrationToken value;
	value.value = (INT64)token;
	return raven_event_remove(&self->click, value);
}

static HRESULT WINAPI button_content(content_control *iface, uint64_t out)
{
	struct button *self = ((struct content_part *)iface)->owner;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->content_value;
	if (self->content_value)
		IInspectable_AddRef(self->content_value);
	return S_OK;
}

static HRESULT WINAPI button_put_content(content_control *iface, uint64_t value)
{
	struct button *self = ((struct content_part *)iface)->owner;
	IInspectable *object = (IInspectable *)(uintptr_t)value;
	if (object)
		IInspectable_AddRef(object);
	if (self->content_value)
		IInspectable_Release(self->content_value);
	self->content_value = object;
	return S_OK;
}

STUB1(content_control, content_template)
STUB1(content_control, content_put_template)
STUB1(content_control, content_selector)
STUB1(content_control, content_put_selector)
STUB1(content_control, content_transitions)
STUB1(content_control, content_put_transitions)

/* The Template property of IControl: the put owns the reference and validates the kind — a value that is no engine
 * ControlTemplate answers E_INVALIDARG and the previous template stays, the wrong-kind convention the style application
 * rides. Re-put replaces, a NULL put clears; the render follows through the visual-child hook without a re-apply of
 * anything else. */
/* The template-root presenter walk is defined with the ContentPresenter element below; the store runs it in both
 * directions — unbind the replaced root, bind the new one. */
static void presenter_bind_walk(IInspectable *element, IInspectable *owner, int clear, int depth);

/* The element-agnostic template store: every engine element that carries a template slot stores through here, so the
 * presenter binding rides the store and not the button — the loader's deferred template-scope application, the style
 * applier and the direct put all land on the same walk. The store takes the OWNER element (the IInspectable the
 * presenters' non-owning back-pointer answers) and the slot; today the button is the only engine element with a
 * template slot (raven_xaml_element_put_template dispatches to it), and a kind that gains one rides this store
 * unchanged. The presenters inside the replaced root lose their back-pointer first: the old template releases with the
 * swap, and a binding that outlived the owning element would dangle. The bindings of the new root follow the store —
 * the loader defers the apply until the template's root is attached, so every store sees the final tree. */
static void element_store_template(IInspectable *owner, IInspectable **slot, IInspectable *template_object)
{
	IInspectable *old_root = NULL;
	if (*slot && raven_xaml_control_template_root(*slot, &old_root) == S_OK && old_root) {
		presenter_bind_walk(old_root, NULL, 1, 0);
		old_root->lpVtbl->Release(old_root);
	}
	if (template_object)
		template_object->lpVtbl->AddRef(template_object);
	if (*slot)
		(*slot)->lpVtbl->Release(*slot);
	*slot = template_object;
	if (template_object) {
		IInspectable *new_root = NULL;
		if (raven_xaml_control_template_root(template_object, &new_root) == S_OK && new_root) {
			presenter_bind_walk(new_root, owner, 0, 0);
			new_root->lpVtbl->Release(new_root);
		}
	}
	raven_render_changed();
}

static void button_store_template(struct button *self, IInspectable *template_object)
{
	element_store_template((IInspectable *)&self->first, &self->template_value, template_object);
}

static HRESULT button_put_template(struct button *self, IInspectable *template_object)
{
	IInspectable *root = NULL;
	HRESULT kind;
	if (!template_object) {
		button_store_template(self, NULL);
		return S_OK;
	}
	kind = raven_xaml_control_template_root(template_object, &root);
	if (kind != S_OK)
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:1709\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	if (root)
		root->lpVtbl->Release(root);
	button_store_template(self, template_object);
	return S_OK;
}

static HRESULT WINAPI control_get_template(control1 *This, uint64_t out)
{
	struct button *self = ((struct control_part *)This)->owner;
	if (!out)
		return E_POINTER;
	*(void **)(uintptr_t)out = self->template_value;
	if (self->template_value)
		self->template_value->lpVtbl->AddRef(self->template_value);
	return S_OK;
}

static HRESULT WINAPI control_put_template(control1 *This, uint64_t value)
{
	return button_put_template(((struct control_part *)This)->owner, (IInspectable *)(uintptr_t)value);
}

/* The IControl members the engine does not store answer E_NOTIMPL: the slots carry the exact interface order, the values
 * wait for the stages that will read them. */
#define CONTROL_STUB(name) static HRESULT WINAPI name(control1 *This, uint64_t a1) \
	{ (void)This; (void)a1; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }
#define CONTROL_STUB2(name) static HRESULT WINAPI name(control1 *This, uint64_t a1, uint64_t a2) \
	{ (void)This; (void)a1; (void)a2; { raven_trace_not_implemented(__func__); return E_NOTIMPL; } }

CONTROL_STUB(control_font_size_get)
CONTROL_STUB(control_font_size_put)
CONTROL_STUB(control_font_family_get)
CONTROL_STUB(control_font_family_put)
CONTROL_STUB(control_font_weight_get)
CONTROL_STUB(control_font_weight_put)
CONTROL_STUB(control_font_style_get)
CONTROL_STUB(control_font_style_put)
CONTROL_STUB(control_font_stretch_get)
CONTROL_STUB(control_font_stretch_put)
CONTROL_STUB(control_character_spacing_get)
CONTROL_STUB(control_character_spacing_put)
CONTROL_STUB(control_foreground_get)
CONTROL_STUB(control_foreground_put)
CONTROL_STUB(control_is_tab_stop_get)
CONTROL_STUB(control_is_tab_stop_put)
CONTROL_STUB(control_is_enabled_get)
CONTROL_STUB(control_is_enabled_put)
CONTROL_STUB(control_tab_index_get)
CONTROL_STUB(control_tab_index_put)
CONTROL_STUB(control_tab_navigation_get)
CONTROL_STUB(control_tab_navigation_put)
CONTROL_STUB(control_padding_get)
CONTROL_STUB(control_padding_put)
CONTROL_STUB(control_horizontal_alignment_get)
CONTROL_STUB(control_horizontal_alignment_put)
CONTROL_STUB(control_vertical_alignment_get)
CONTROL_STUB(control_vertical_alignment_put)
static HRESULT WINAPI control_background_get(control1 *iface, IInspectable **value)
{ (void)iface; (void)value; return E_NOTIMPL; }
static HRESULT WINAPI control_background_put(control1 *iface, IInspectable *value)
{ (void)iface; (void)value; return E_NOTIMPL; }
CONTROL_STUB(control_border_thickness_get)
CONTROL_STUB(control_border_thickness_put)
CONTROL_STUB(control_border_brush_get)
CONTROL_STUB(control_border_brush_put)
CONTROL_STUB(control_focus_state_get)
/* IsEnabledChanged rides the shared event machinery: the stub's flattened slot 43 (the six IInspectable
 * methods plus this interface's own thirty-seventh member, the winmd's declaration order — the interface
 * does not flatten its ancestors' members) lands here with the handler as the marshal's CCW and the token
 * out-pointer packed the way the Click pair packs it. */
static HRESULT WINAPI control_is_enabled_changed_add(control1 *This, uint64_t handler, uint64_t token)
{
	return raven_event_add(&((struct control_part *)This)->owner->is_enabled_changed,
		(IUnknown *)(uintptr_t)handler, (EventRegistrationToken *)(uintptr_t)token);
}
static HRESULT WINAPI control_is_enabled_changed_remove(control1 *This, uint64_t token)
{
	EventRegistrationToken value;
	value.value = (INT64)token;
	return raven_event_remove(&((struct control_part *)This)->owner->is_enabled_changed, value);
}
CONTROL_STUB(control_apply_template)
CONTROL_STUB2(control_focus)

static const control1_vtbl control_table = {
	.QueryInterface = controlp_query,
	.AddRef = controlp_addref,
	.Release = controlp_release,
	.GetIids = controlp_iids,
	.GetRuntimeClassName = controlp_name,
	.GetTrustLevel = controlp_trust,
	.get_FontSize = control_font_size_get,
	.put_FontSize = control_font_size_put,
	.get_FontFamily = control_font_family_get,
	.put_FontFamily = control_font_family_put,
	.get_FontWeight = control_font_weight_get,
	.put_FontWeight = control_font_weight_put,
	.get_FontStyle = control_font_style_get,
	.put_FontStyle = control_font_style_put,
	.get_FontStretch = control_font_stretch_get,
	.put_FontStretch = control_font_stretch_put,
	.get_CharacterSpacing = control_character_spacing_get,
	.put_CharacterSpacing = control_character_spacing_put,
	.get_Foreground = control_foreground_get,
	.put_Foreground = control_foreground_put,
	.get_IsTabStop = control_is_tab_stop_get,
	.put_IsTabStop = control_is_tab_stop_put,
	.get_IsEnabled = control_is_enabled_get,
	.put_IsEnabled = control_is_enabled_put,
	.get_TabIndex = control_tab_index_get,
	.put_TabIndex = control_tab_index_put,
	.get_TabNavigation = control_tab_navigation_get,
	.put_TabNavigation = control_tab_navigation_put,
	.get_Template = control_get_template,
	.put_Template = control_put_template,
	.get_Padding = control_padding_get,
	.put_Padding = control_padding_put,
	.get_HorizontalContentAlignment = control_horizontal_alignment_get,
	.put_HorizontalContentAlignment = control_horizontal_alignment_put,
	.get_VerticalContentAlignment = control_vertical_alignment_get,
	.put_VerticalContentAlignment = control_vertical_alignment_put,
	.get_Background = control_background_get,
	.put_Background = control_background_put,
	.get_BorderThickness = control_border_thickness_get,
	.put_BorderThickness = control_border_thickness_put,
	.get_BorderBrush = control_border_brush_get,
	.put_BorderBrush = control_border_brush_put,
	.get_FocusState = control_focus_state_get,
	.add_IsEnabledChanged = control_is_enabled_changed_add,
	.remove_IsEnabledChanged = control_is_enabled_changed_remove,
	.ApplyTemplate = control_apply_template,
	.Focus = control_focus,
};

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIButtonVtbl button1_table = {
	.QueryInterface = buttonp_query,
	.AddRef = buttonp_addref,
	.Release = buttonp_release,
	.GetIids = buttonp_iids,
	.GetRuntimeClassName = buttonp_name,
	.GetTrustLevel = buttonp_trust,
};

/* IButtonBase, generated from the Primitives namespace of the same winmd: the click mode, the press and hover state, the
 * command plumbing and the Click handlers. */
static const __x_ABI_CWindows_CUI_CXaml_CControls_CPrimitives_CIButtonBaseVtbl buttonbase_table = {
	.QueryInterface = basep_query,
	.AddRef = basep_addref,
	.Release = basep_release,
	.GetIids = basep_iids,
	.GetRuntimeClassName = basep_name,
	.GetTrustLevel = basep_trust,
	.get_ClickMode = base_get_click_mode,
	.put_ClickMode = base_put_click_mode,
	.get_IsPointerOver = base_get_is_pointer_over,
	.get_IsPressed = base_get_is_pressed,
	.get_Command = base_get_command,
	.put_Command = base_put_command,
	.get_CommandParameter = base_get_command_parameter,
	.put_CommandParameter = base_put_command_parameter,
	.add_Click = base_add_click,
	.remove_Click = base_remove_click,
};

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIContentControlVtbl button_content_table = {
	.QueryInterface = contentp_query,
	.AddRef = contentp_addref,
	.Release = contentp_release,
	.GetIids = contentp_iids,
	.GetRuntimeClassName = contentp_name,
	.GetTrustLevel = contentp_trust,
	.get_Content = button_content,
	.put_Content = button_put_content,
	.get_ContentTemplate = content_template,
	.put_ContentTemplate = content_put_template,
	.get_ContentTemplateSelector = content_selector,
	.put_ContentTemplateSelector = content_put_selector,
	.get_ContentTransitions = content_transitions,
	.put_ContentTransitions = content_put_transitions,
};

static struct button *create_button(void)
{
	struct button *button = ALLOC(sizeof *button);
	if (!button)
		return NULL;
	button->first.lpVtbl = &button1_table;
	button->first.owner = button;
	button->base.lpVtbl = &buttonbase_table;
	button->base.owner = button;
	button->content.lpVtbl = &button_content_table;
	button->content.owner = button;
	button->control.lpVtbl = &control_table;
	button->control.owner = button;
	button->fe2.lpVtbl = &button_fe2_table;
	button->fe2.owner = button;
	button->fe3.lpVtbl = &button_fe3_table;
	button->fe3.owner = button;
	button->fe4.lpVtbl = &button_fe4_table;
	button->fe4.owner = button;
	button->theme.lpVtbl = &button_theme_table;
	button->theme.owner = button;
	button->fw.lpVtbl = &button_framework_table;
	button->fw.owner = button;
	element_ui_init(&button->ui, button, (element_query_function)button_query_any, (element_reference_function)button_addref,
		(element_reference_function)button_release, button_class);
	raven_tracker_part_init(&button->tracker, button, &button->refs,
		(raven_weak_query_fn)button_query_any);
	button->ui.behavior = button_pointer_behavior;
	InitializeCriticalSection(&button->click.lock);
	InitializeCriticalSection(&button->is_enabled_changed.lock);
	InitializeCriticalSection(&button->data_context_changed.lock);
	InitializeCriticalSection(&button->loading.lock);
	InitializeCriticalSection(&button->actual_theme_changed.lock);
	InitializeCriticalSection(&button->fw_loaded.lock);
	InitializeCriticalSection(&button->fw_unloaded.lock);
	InitializeCriticalSection(&button->fw_size_changed.lock);
	InitializeCriticalSection(&button->fw_layout_updated.lock);
	/* The metadata defaults the frame's constructor sets: the app theme (the launch runs dark) and
	 * AllowFocusOnInteraction true; the thicknesses and brushes carry the zero/null defaults. The
	 * IFrameworkElement extents take the real defaults: Width/Height NaN (auto), Min 0, Max PositiveInfinity,
	 * the alignments Stretch, FlowDirection LeftToRight. */
	button->requested_theme = 1;
	button->allow_focus_on_interaction = 1;
	button->fw_width = button->fw_height = __builtin_nan("");
	button->fw_max_width = button->fw_max_height = __builtin_inf();
	/* DefaultButtonStyle's UWP control chrome supplies these content-independent hit extents. Keeping them
	 * on the button makes Auto grid tracks and hit testing agree even when the button's bound content is empty. */
	button->fw_min_width = 120.0;
	button->fw_min_height = 32.0;
	button->fw_horizontal_alignment = button->fw_vertical_alignment = 3; /* Stretch */
	button->refs = 1;
	InterlockedIncrement(&raven_xaml_objects);
	return button;
}

/* RowDefinition and ColumnDefinition: the tracks a grid lays its children into. The engine supports the fixed pixel lengths
 * only; an Auto or Star length is stored and reported with its unit and lays out as zero until the measure stage distributes
 * the free space. The Height and Width slots are the hand declarations in windows_ui_xaml_layout.h, since a GridLength crosses
 * the ABI as a 16-byte struct the compiler passes per architecture. */

struct row_definition {
	const __x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinitionVtbl *lpVtbl;
	LONG refs;
	double height;
	UINT32 unit;
	/* The extent bounds the projected face reports; MinHeight starts at 0, MaxHeight at PositiveInfinity
	 * (the real WinRT metadata defaults) and ActualHeight at 0 until a measure pass exists. */
	double min_height, max_height, actual_height;
};

struct column_definition {
	const __x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinitionVtbl *lpVtbl;
	LONG refs;
	double width;
	UINT32 unit;
	double min_width, max_width, actual_width;
};

static HRESULT WINAPI row_definition_query(row_definition1 *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinition))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct row_definition *)iface)->refs);
	*out = iface;
	return S_OK;
}

static ULONG WINAPI row_definition_addref(row_definition1 *iface)
{
	return (ULONG)InterlockedIncrement(&((struct row_definition *)iface)->refs);
}

static ULONG WINAPI row_definition_release(row_definition1 *iface)
{
	struct row_definition *self = (struct row_definition *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI row_definition_iids(row_definition1 *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI row_definition_name(row_definition1 *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(row_definition_class, (UINT32)lstrlenW(row_definition_class), name);
}

static HRESULT WINAPI row_definition_trust(row_definition1 *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI row_height(row_definition1 *iface, __x_ABI_CWindows_CUI_CXaml_CGridLength *value)
{
	struct row_definition *self = (struct row_definition *)iface;
	if (!value)
		return E_POINTER;
	value->Value = self->height;
	value->GridUnitType = (__x_ABI_CWindows_CUI_CXaml_CGridUnitType)self->unit;
	return S_OK;
}

static HRESULT WINAPI row_put_height(row_definition1 *iface, __x_ABI_CWindows_CUI_CXaml_CGridLength value)
{
	struct row_definition *self = (struct row_definition *)iface;
	self->height = value.Value;
	self->unit = (UINT32)value.GridUnitType;
	raven_render_changed();
	return S_OK;
}

/* The bound getters answer the stored extents (the defaults the real metadata carries: MinHeight 0,
 * MaxHeight PositiveInfinity, ActualHeight 0 until a measure pass exists). The application's generated
 * getters unbox the returned double directly, so a refusal here derefs null (the traced TitleBarControl
 * c0000005 reading SystemButtonsColumn's bounds). */
static HRESULT WINAPI row_max_height(row_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct row_definition *)iface)->max_height;
	return S_OK;
}
static HRESULT WINAPI row_put_max_height(row_definition1 *iface, double value)
{
	((struct row_definition *)iface)->max_height = value;
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI row_min_height(row_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct row_definition *)iface)->min_height;
	return S_OK;
}
static HRESULT WINAPI row_put_min_height(row_definition1 *iface, double value)
{
	((struct row_definition *)iface)->min_height = value;
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI row_actual_height(row_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct row_definition *)iface)->actual_height;
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinitionVtbl row_definition_table = {
	.QueryInterface = row_definition_query,
	.AddRef = row_definition_addref,
	.Release = row_definition_release,
	.GetIids = row_definition_iids,
	.GetRuntimeClassName = row_definition_name,
	.GetTrustLevel = row_definition_trust,
	.get_Height = row_height,
	.put_Height = row_put_height,
	.get_MaxHeight = row_max_height,
	.put_MaxHeight = row_put_max_height,
	.get_MinHeight = row_min_height,
	.put_MinHeight = row_put_min_height,
	.get_ActualHeight = row_actual_height,
};

static HRESULT WINAPI column_definition_query(column_definition1 *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) &&
		!equal_iid(iid, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinition))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct column_definition *)iface)->refs);
	*out = iface;
	return S_OK;
}

static ULONG WINAPI column_definition_addref(column_definition1 *iface)
{
	return (ULONG)InterlockedIncrement(&((struct column_definition *)iface)->refs);
}

static ULONG WINAPI column_definition_release(column_definition1 *iface)
{
	struct column_definition *self = (struct column_definition *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI column_definition_iids(column_definition1 *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI column_definition_name(column_definition1 *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(column_definition_class, (UINT32)lstrlenW(column_definition_class), name);
}

static HRESULT WINAPI column_definition_trust(column_definition1 *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI column_width(column_definition1 *iface, __x_ABI_CWindows_CUI_CXaml_CGridLength *value)
{
	struct column_definition *self = (struct column_definition *)iface;
	if (!value)
		return E_POINTER;
	value->Value = self->width;
	value->GridUnitType = (__x_ABI_CWindows_CUI_CXaml_CGridUnitType)self->unit;
	return S_OK;
}

static HRESULT WINAPI column_put_width(column_definition1 *iface, __x_ABI_CWindows_CUI_CXaml_CGridLength value)
{
	struct column_definition *self = (struct column_definition *)iface;
	self->width = value.Value;
	self->unit = (UINT32)value.GridUnitType;
	raven_render_changed();
	return S_OK;
}

/* The bound getters answer the stored extents (the defaults the real metadata carries: MinWidth 0,
 * MaxWidth PositiveInfinity, ActualWidth 0 until a measure pass exists). The application's generated
 * getters unbox the returned double directly, so a refusal here derefs null (the traced TitleBarControl
 * c0000005 reading SystemButtonsColumn's bounds). */
static HRESULT WINAPI column_max_width(column_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct column_definition *)iface)->max_width;
	return S_OK;
}
static HRESULT WINAPI column_put_max_width(column_definition1 *iface, double value)
{
	((struct column_definition *)iface)->max_width = value;
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI column_min_width(column_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct column_definition *)iface)->min_width;
	return S_OK;
}
static HRESULT WINAPI column_put_min_width(column_definition1 *iface, double value)
{
	((struct column_definition *)iface)->min_width = value;
	raven_render_changed();
	return S_OK;
}
static HRESULT WINAPI column_actual_width(column_definition1 *iface, uint64_t out)
{
	if (!out)
		return E_POINTER;
	*(double *)(uintptr_t)out = ((struct column_definition *)iface)->actual_width;
	return S_OK;
}

static const __x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinitionVtbl column_definition_table = {
	.QueryInterface = column_definition_query,
	.AddRef = column_definition_addref,
	.Release = column_definition_release,
	.GetIids = column_definition_iids,
	.GetRuntimeClassName = column_definition_name,
	.GetTrustLevel = column_definition_trust,
	.get_Width = column_width,
	.put_Width = column_put_width,
	.get_MaxWidth = column_max_width,
	.put_MaxWidth = column_put_max_width,
	.get_MinWidth = column_min_width,
	.put_MinWidth = column_put_min_width,
	.get_ActualWidth = column_actual_width,
};

static struct row_definition *create_row_definition(void)
{
	struct row_definition *definition = ALLOC(sizeof *definition);
	if (!definition)
		return NULL;
	definition->lpVtbl = &row_definition_table;
	definition->refs = 1;
	definition->max_height = 1.7976931348623157e+308; /* PositiveInfinity, the real metadata default */
	InterlockedIncrement(&raven_xaml_objects);
	return definition;
}

static struct column_definition *create_column_definition(void)
{
	struct column_definition *definition = ALLOC(sizeof *definition);
	if (!definition)
		return NULL;
	definition->lpVtbl = &column_definition_table;
	definition->refs = 1;
	definition->max_width = 1.7976931348623157e+308; /* PositiveInfinity, the real metadata default */
	InterlockedIncrement(&raven_xaml_objects);
	return definition;
}

/* ContentPresenter: the element a control template places to show the templated control's logical Content. The engine
 * scope is deliberately narrow — the presenter carries no chrome, no IContentPresenter surface and no framework-element
 * properties; it answers IInspectable with the class name and resolves its templated parent's Content through the same
 * raven_xaml_element_template_child hook the render walk already consults first for a templated control, so both the
 * measure and the paint pick the content up through the existing single-child path with no render-pass change.
 *
 * The templated parent is a NON-OWNING back-pointer bound when an element stores a template (element_store_template
 * walks the template root and marks every presenter inside it — the button is today the only engine element with a
 * template slot). The bound element owns the template, the template owns the root, and the root is the only thing that
 * can hold this presenter, so the pointer cannot outlive the element that owns it; the store clears the bindings of the
 * replaced root first, which covers the replace and the clear, and a presenter the application retained across a clear
 * answers no content (the pointer reads NULL) rather than a dangling one. Presenters are created through the
 * engine-internal elements factory (the loader's known-class path and the raven_xaml_content_presenter_factory seam);
 * the runtime catalog in xaml.c does not list the class yet. */
static const WCHAR presenter_class[] = L"Windows.UI.Xaml.Controls.ContentPresenter";

struct content_presenter {
	const IInspectableVtbl *lpVtbl;
	LONG refs;
	/* VisualStateManager.VisualStateGroups is attached to all UIElements, including a presenter that is not
	 * backed by the grid-shaped controls. */
	struct children_vector *groups;
	/* Non-owning; see the constraint comment above. */
	IInspectable *templated_parent;
	/* The ContentPresenter.ContentTemplate the loader stores (an owned reference; stable property 525). Applied at the
	 * template-child hook: when the presenter answers its render child and both the templated parent and its Content
	 * resolve, the content template's root is the child and its own presenters bind to the Content object (not the
	 * templated control) through the same walk element_store_template runs. NULL clears, a non-template value answers
	 * E_INVALIDARG. */
	IInspectable *content_template;
};

static HRESULT WINAPI presenter_query(IInspectable *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct content_presenter *)iface)->refs);
	*out = iface;
	return S_OK;
}

static ULONG WINAPI presenter_addref(IInspectable *iface)
{
	return (ULONG)InterlockedIncrement(&((struct content_presenter *)iface)->refs);
}

static ULONG WINAPI presenter_release(IInspectable *iface)
{
	struct content_presenter *self = (struct content_presenter *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->groups)
			vector_release(self->groups);
		if (self->content_template)
			self->content_template->lpVtbl->Release(self->content_template);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI presenter_iids(IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI presenter_name(IInspectable *iface, HSTRING *name)
{
	(void)iface;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(presenter_class, (UINT32)lstrlenW(presenter_class), name);
}

static HRESULT WINAPI presenter_trust(IInspectable *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static const IInspectableVtbl presenter_table = {
	.QueryInterface = presenter_query,
	.AddRef = presenter_addref,
	.Release = presenter_release,
	.GetIids = presenter_iids,
	.GetRuntimeClassName = presenter_name,
	.GetTrustLevel = presenter_trust,
};

static struct content_presenter *create_content_presenter(void)
{
	struct content_presenter *presenter = ALLOC(sizeof *presenter);
	if (!presenter)
		return NULL;
	presenter->lpVtbl = &presenter_table;
	presenter->refs = 1;
	presenter->groups = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	if (!presenter->groups) {
		FREE(presenter);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return presenter;
}

/* The engine presenter behind an IInspectable, or NULL: the vtable is the engine's own, the way the template and the
 * button kind checks work — a foreign IInspectable answers nothing here. The caller owns its reference to object. */
static struct content_presenter *presenter_from_object(IInspectable *object)
{
	IInspectable *inspectable = NULL;
	if (!object)
		return NULL;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID_IInspectable, (void **)&inspectable)) || !inspectable)
		return NULL;
	struct content_presenter *presenter = inspectable->lpVtbl == &presenter_table ?
		(struct content_presenter *)inspectable : NULL;
	inspectable->lpVtbl->Release(inspectable);
	return presenter;
}

/* The ContentPresenter.ContentTemplate store (the loader's "ContentTemplate" object property, stable 525): an engine
 * ControlTemplate only, the same wrong-kind answer put_Template gives; re-put replaces, NULL clears. The stored
 * template applies at the template-child hook — the presenter's render child becomes the content template's root once
 * the templated parent's Content resolves, and the content template's own presenters bind to that Content object
 * lazily there (the content is unknown at store time, and it can change). Replacing or clearing the store unbinds the
 * replaced root's presenters first, the same direction element_store_template runs. S_FALSE for an object that is not
 * an engine presenter, the skip convention. */
static HRESULT presenter_store_content_template(IInspectable *object, IInspectable *value)
{
	struct content_presenter *presenter = presenter_from_object(object);
	if (!presenter)
		return S_FALSE;
	if (presenter->content_template) {
		IInspectable *old_root = NULL;
		if (raven_xaml_control_template_root(presenter->content_template, &old_root) == S_OK && old_root) {
			presenter_bind_walk(old_root, NULL, 1, 0);
			old_root->lpVtbl->Release(old_root);
		}
	}
	if (value) {
		IInspectable *root = NULL;
		const HRESULT kind = raven_xaml_control_template_root(value, &root);
		if (root)
			root->lpVtbl->Release(root);
		if (kind != S_OK)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2258\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (value)
		value->lpVtbl->AddRef(value);
	if (presenter->content_template)
		presenter->content_template->lpVtbl->Release(presenter->content_template);
	presenter->content_template = value;
	/* The store changes what the presenter's template-child hook answers once the content resolves, so the projection
	 * follows it the way it follows every other stored value — the same raise element_store_template runs. */
	raven_render_changed();
	return S_OK;
}

/* The fixture-facing readback of the stored ContentTemplate: S_OK with the reference (or NULL — a cleared presenter is
 * a valid answer) for an engine presenter, S_FALSE otherwise. The export only exists because the presenter carries no
 * public property surface yet; the fixture reaches it through GetProcAddress like the other engine seams. */
__declspec(dllexport) HRESULT raven_xaml_element_get_content_template(IInspectable *object, IInspectable **out)
{
	struct content_presenter *presenter = presenter_from_object(object);
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!presenter)
		return S_FALSE;
	if (presenter->content_template) {
		*out = presenter->content_template;
		(*out)->lpVtbl->AddRef(*out);
	}
	return S_OK;
}

/* The fixture-facing store behind the get above, the same store the loader's "ContentTemplate" property and the
 * elements dispatch serve: an engine ControlTemplate only (E_INVALIDARG otherwise), re-put replaces, NULL clears, and
 * the replaced root's presenters unbind first. S_FALSE for an object that is not an engine presenter, the skip
 * convention. Lives beside the get because the presenter has no public property surface — the fixtures reach both
 * through GetProcAddress like the other engine seams. */
__declspec(dllexport) HRESULT raven_xaml_element_put_content_template(IInspectable *object, IInspectable *value)
{
	if (!object)
		return E_POINTER;
	return presenter_store_content_template(object, value);
}

/* The template-root walk binds presenters through the same Grid, Panel, Frame and Button children the renderer follows.
 * A presenter marks itself and contributes nothing; its content is resolved lazily by the template-child hook. The depth
 * cap mirrors the style chain's guard against a cycle. */
#define TEMPLATE_WALK_DEPTH 32

static void presenter_bind_walk(IInspectable *element, IInspectable *owner, int clear, int depth)
{
	if (!element || depth >= TEMPLATE_WALK_DEPTH)
		return;
	struct content_presenter *presenter = presenter_from_object(element);
	if (presenter) {
		presenter->templated_parent = clear ? NULL : owner;
		/* The clear cascades into a stored content template: when the outer tree unbinds this presenter (a replaced
		 * or cleared control template, a replaced or cleared content template), the presenters inside the content
		 * template's root must lose their back-pointer too — they answer the content only while the presenter that
		 * owns the content template is itself bound. Binding does not cascade: the content resolves at the
		 * template-child hook, so the inner presenters bind lazily there against the current Content object. */
		if (clear && presenter->content_template) {
			IInspectable *inner_root = NULL;
			if (raven_xaml_control_template_root(presenter->content_template, &inner_root) == S_OK && inner_root) {
				presenter_bind_walk(inner_root, NULL, 1, depth + 1);
				inner_root->lpVtbl->Release(inner_root);
			}
		}
		return;
	}
	enum element_render_kind kind = element_render_none;
	COLORREF color = 0;
	BYTE alpha = 0;
	float width = 0, height = 0;
	UINT32 child_count = 0;
	if (FAILED(raven_xaml_element_render_info(element, &kind, &color, &alpha, &width, &height, &child_count)))
		return;
	if (kind == element_render_button) {
		IInspectable *child = NULL;
		if (raven_xaml_element_template_child(element, &child) == S_OK && child) {
			presenter_bind_walk(child, owner, clear, depth + 1);
			child->lpVtbl->Release(child);
		}
		return;
	}
	for (UINT32 index = 0; index < child_count; ++index) {
		IInspectable *child = NULL;
		HRESULT result = E_NOINTERFACE;
		if (kind == element_render_grid)
			result = raven_xaml_grid_render_child(element, index, &child);
		else if (kind == element_render_panel)
			result = raven_xaml_panel_render_child(element, index, &child);
		else if (kind == element_render_frame || kind == element_render_page)
			result = raven_xaml_frame_render_child(element, &child);
		if (SUCCEEDED(result) && child) {
			presenter_bind_walk(child, owner, clear, depth + 1);
			child->lpVtbl->Release(child);
		}
	}
}

/* The visual-state tree the compiled control templates carry (ThemedImage.xbf's VisualStateManager.VisualStateGroups):
 * VisualStateGroup holds named states, VisualState holds a Setter collection. The engine stores the tree so the
 * documents load; nothing drives the states yet — GoToState arrives with the control surfaces that raise it. */
static const WCHAR visual_state_group_class[] = L"Windows.UI.Xaml.VisualStateGroup";
static const WCHAR visual_state_class[] = L"Windows.UI.Xaml.VisualState";

struct visual_state_group {
	const IInspectableVtbl *lpVtbl;
	LONG refs;
	HSTRING name;
	struct children_vector *states;
};

struct visual_state {
	const IInspectableVtbl *lpVtbl;
	LONG refs;
	HSTRING name;
	struct children_vector *setters;
};

static HRESULT WINAPI visual_state_group_query(IInspectable *iface, REFIID iid, void **out)
{
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&((struct visual_state_group *)iface)->refs);
	*out = iface;
	return S_OK;
}

static HRESULT WINAPI visual_state_query(IInspectable *iface, REFIID iid, void **out)
{
	return visual_state_group_query(iface, iid, out);
}

static ULONG WINAPI visual_state_group_addref(IInspectable *iface)
{
	return (ULONG)InterlockedIncrement(&((struct visual_state_group *)iface)->refs);
}

static ULONG WINAPI visual_state_group_release(IInspectable *iface)
{
	struct visual_state_group *self = (struct visual_state_group *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name)
			WindowsDeleteString(self->name);
		if (self->states)
			vector_release(self->states);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static ULONG WINAPI visual_state_release(IInspectable *iface)
{
	struct visual_state *self = (struct visual_state *)iface;
	const LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		if (self->name)
			WindowsDeleteString(self->name);
		if (self->setters)
			vector_release(self->setters);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}

static HRESULT WINAPI group_name_get(IInspectable *iface, HSTRING *out)
{
	if (!out)
		return E_POINTER;
	return WindowsDuplicateString(((struct visual_state_group *)iface)->name, out);
}

static HRESULT WINAPI state_name_get(IInspectable *iface, HSTRING *out)
{
	if (!out)
		return E_POINTER;
	return WindowsDuplicateString(((struct visual_state *)iface)->name, out);
}

static HRESULT WINAPI group_iids(IInspectable *iface, ULONG *count, IID **iids)
{ (void)iface; return inspectable_iids(count, iids); }

static HRESULT WINAPI group_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }

static const IInspectableVtbl visual_state_group_table = {
	visual_state_group_query, visual_state_group_addref, visual_state_group_release,
	group_iids, group_name_get, group_trust
};

static const IInspectableVtbl visual_state_table = {
	visual_state_query, visual_state_group_addref, visual_state_release,
	group_iids, state_name_get, group_trust
};

static struct visual_state_group *create_visual_state_group(void)
{
	struct visual_state_group *group = ALLOC(sizeof *group);
	if (!group)
		return NULL;
	group->lpVtbl = &visual_state_group_table;
	group->refs = 1;
	group->name = NULL;
	group->states = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	if (!group->states) {
		FREE(group);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return group;
}

static struct visual_state *create_visual_state(void)
{
	struct visual_state *state = ALLOC(sizeof *state);
	if (!state)
		return NULL;
	state->lpVtbl = &visual_state_table;
	state->refs = 1;
	state->name = NULL;
	state->setters = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
	if (!state->setters) {
		FREE(state);
		return NULL;
	}
	InterlockedIncrement(&raven_xaml_objects);
	return state;
}

/* The named collections the visual-state tree and the shape elements carry: VisualStateGroups on the grid-shaped
 * elements, States on a group, Setters on a state. The loader's collection pushes reach here before the panel and
 * grid faces; S_FALSE means the object has no such collection. */
HRESULT __declspec(dllexport) raven_xaml_elements_named_collection(IInspectable *object, const WCHAR *name,
	UINT32 length, IInspectable **out)
{
	if (!object || !name || !out)
		return E_POINTER;
	*out = NULL;
	if (same_text(name, length, L"Items")) {
		HSTRING runtime_name = NULL;
		if (SUCCEEDED(IInspectable_GetRuntimeClassName(object, &runtime_name)) && runtime_name) {
			UINT32 name_length = 0;
			const WCHAR *runtime_text = WindowsGetStringRawBuffer(runtime_name, &name_length);
			const BOOL menu_flyout = same_text(runtime_text, name_length, menu_flyout_class);
			WindowsDeleteString(runtime_name);
			if (menu_flyout) {
			struct menu_flyout_part *flyout = NULL;
			HRESULT hr = object->lpVtbl->QueryInterface(object, &iid_menu_flyout, (void **)&flyout);
			if (FAILED(hr) || !flyout) return FAILED(hr) ? hr : E_NOINTERFACE;
			struct textblock *self = flyout->owner;
			if (!self->menu_items) {
				struct children_vector *items = create_children(&IID___FIVector_1_UIElement, vector_class_name, FALSE);
				if (!items) {
					flyout->lpVtbl->Release(flyout);
					return E_OUTOFMEMORY;
				}
				self->menu_items = (IInspectable *)items;
			}
			IInspectable_AddRef(self->menu_items);
			*out = self->menu_items;
			flyout->lpVtbl->Release(flyout);
			return S_OK;
			}
		}
	}
	if (same_text(name, length, L"VisualStateGroups")) {
		struct content_presenter *presenter = presenter_from_object(object);
		if (presenter) {
			if (!presenter->groups)
				return S_FALSE;
			InterlockedIncrement(&presenter->groups->refs);
			*out = (IInspectable *)presenter->groups;
			return S_OK;
		}
		grid1 *grid = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)))
			return S_FALSE;
		struct grid *self = NULL;
		if (grid->lpVtbl == &grid1_table)
			self = ((struct grid1_part *)grid)->owner;
		grid->lpVtbl->Release(grid);
		if (!self || !self->groups)
			return S_FALSE;
		InterlockedIncrement(&self->groups->refs);
		*out = (IInspectable *)self->groups;
		return S_OK;
	}
	{
		IInspectable *inspectable = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID_IInspectable, (void **)&inspectable)))
			return S_FALSE;
		if (inspectable->lpVtbl == &visual_state_group_table && same_text(name, length, L"States")) {
			struct visual_state_group *self = (struct visual_state_group *)inspectable;
			InterlockedIncrement(&self->states->refs);
			*out = (IInspectable *)self->states;
			inspectable->lpVtbl->Release(inspectable);
			return S_OK;
		}
		if (inspectable->lpVtbl == &visual_state_table && same_text(name, length, L"Setters")) {
			struct visual_state *self = (struct visual_state *)inspectable;
			InterlockedIncrement(&self->setters->refs);
			*out = (IInspectable *)self->setters;
			inspectable->lpVtbl->Release(inspectable);
			return S_OK;
		}
		inspectable->lpVtbl->Release(inspectable);
	}
	return S_FALSE;
}

/* Loader application: names, text and object properties on the three classes. */

static int elements_name(IInspectable *object, const WCHAR *text, UINT32 length)
{
	grid1 *grid = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table)
			store_name(&((struct grid1_part *)grid)->owner->name, text, length);
		grid->lpVtbl->Release(grid);
		return 1;
	}
	/* The shape elements (Border, StackPanel, Image) ride the panel face: same owner machinery, their own class. */
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table)
			store_name(&((struct panel_part *)panel)->owner->name, text, length);
		panel->lpVtbl->Release(panel);
		return 1;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock)) && textblock) {
		if (textblock->lpVtbl == &textblock_table)
			store_name(&((struct textblock *)textblock)->name, text, length);
		textblock->lpVtbl->Release(textblock);
		return 1;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl == &button1_table)
			store_name(&((struct button1_part *)button)->owner->name, text, length);
		button->lpVtbl->Release(button);
		return 1;
	}
	return 0;
}

HRESULT raven_xaml_elements_set_name(IInspectable *object, const WCHAR *text, UINT32 length)
{
	if (!object)
		return E_POINTER;
	return elements_name(object, text, length) ? S_OK : S_FALSE;
}

/* The colour names the compiled-markup path accepts for Background until the media brushes and resource dictionaries arrive.
 * The spellings follow the XAML Colors class. */
static int named_color(const WCHAR *text, UINT32 length, COLORREF *color, BYTE *alpha)
{
	static const struct { const WCHAR *name; COLORREF color; } table[] = {
		{L"Black", RGB(0, 0, 0)}, {L"Gray", RGB(128, 128, 128)}, {L"White", RGB(255, 255, 255)},
		{L"Red", RGB(255, 0, 0)}, {L"Green", RGB(0, 128, 0)}, {L"Lime", RGB(0, 255, 0)},
		{L"Blue", RGB(0, 0, 255)}, {L"Yellow", RGB(255, 255, 0)}, {L"Cyan", RGB(0, 255, 255)},
		{L"Magenta", RGB(255, 0, 255)}, {L"Brown", RGB(165, 42, 42)}, {L"Orange", RGB(255, 165, 0)},
	};
	if (!text)
		return 0;
	for (size_t index = 0; index < ARRAYSIZE(table); ++index)
		if (same_text(text, length, table[index].name)) {
			*color = table[index].color;
			*alpha = 255;
			return 1;
		}
	if (same_text(text, length, L"Transparent")) {
		*color = 0;
		*alpha = 0;
		return 1;
	}
	return 0;
}

/* The colour store takes an owned brush reference the caller hands it (a colour NAME passes NULL, the way the compiled
 * colour constants always did), so a value that was a real brush keeps answering the getter. */
static void grid_store_color(struct grid *self, COLORREF color, BYTE alpha, IInspectable *brush)
{
	self->color = color;
	self->alpha = alpha;
	if (self->background)
		self->background->lpVtbl->Release(self->background);
	self->background = brush;
	raven_render_changed();
}

/* The Rectangle's outline store: the same shape as the fill store, into the stroke fields the rectangle carries.
 * Stored without rendering yet — the fields hold what the document gave until the shape-painting stage. */
static void grid_store_stroke(struct grid *self, COLORREF color, BYTE alpha, IInspectable *brush)
{
	self->stroke_color = color;
	self->stroke_alpha = alpha;
	if (self->stroke)
		self->stroke->lpVtbl->Release(self->stroke);
	self->stroke = brush;
	raven_render_changed();
}

/* The Fill application note: the engine's fill store is not a traced API call, so a launch that passes the former
 * Rectangle frontier carries its evidence only through this note — scoped to the one property, the way the frame
 * creation note above the factories is. */
static void rectangle_fill_note(COLORREF color, BYTE alpha)
{
	char note[64];
	wsprintfA(note, "raven-xaml: Rectangle fill stored %02x%02x%02x alpha %u\n",
		(unsigned)GetRValue(color), (unsigned)GetGValue(color), (unsigned)GetBValue(color), (unsigned)alpha);
	raven_trace_note(note);
}

/* The compiled colour-name path of the TextBlock foreground: the named colour replaces the brush reference, the way the
 * grid's Background constant does. */
static void textblock_store_color(struct textblock *self, COLORREF color, BYTE alpha, IInspectable *brush)
{
	self->foreground = color;
	self->foreground_alpha = alpha;
	if (self->foreground_brush)
		self->foreground_brush->lpVtbl->Release(self->foreground_brush);
	self->foreground_brush = brush;
	raven_render_changed();
}

/* The attached Grid.Row, Grid.Column, Grid.RowSpan and Grid.ColumnSpan of an element: stored on the element classes the engine
 * implements, read back by the layout pass, which lays out an element kind that does not store them at cell (0, 0) with a
 * one-track span. The store keeps the value as given; a stored span below one reads back as one track. */
enum grid_slot { grid_slot_row, grid_slot_column, grid_slot_row_span, grid_slot_column_span };

static HRESULT store_slot(IInspectable *object, enum grid_slot slot, UINT32 value)
{
	grid1 *grid = NULL;
	panel1 *panel = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			/* The four attached fields sit together in the class layout, in selector order. */
			UINT32 *fields[] = {&self->row, &self->column, &self->row_span, &self->column_span};
			*fields[slot] = value;
		}
		grid->lpVtbl->Release(grid);
		raven_render_changed();
		return S_OK;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			UINT32 *fields[] = {&self->row, &self->column, &self->row_span, &self->column_span};
			*fields[slot] = value;
		}
		panel->lpVtbl->Release(panel);
		raven_render_changed();
		return S_OK;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock)) && textblock) {
		if (textblock->lpVtbl == &textblock_table) {
			struct textblock *self = (struct textblock *)textblock;
			/* The four attached fields sit together in the class layout, in selector order. */
			UINT32 *fields[] = {&self->row, &self->column, &self->row_span, &self->column_span};
			*fields[slot] = value;
		}
		textblock->lpVtbl->Release(textblock);
		raven_render_changed();
		return S_OK;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl == &button1_table) {
			struct button *self = ((struct button1_part *)button)->owner;
			/* The four attached fields sit together in the class layout, in selector order. */
			UINT32 *fields[] = {&self->row, &self->column, &self->row_span, &self->column_span};
			*fields[slot] = value;
		}
		button->lpVtbl->Release(button);
		raven_render_changed();
		return S_OK;
	}
	return S_FALSE;
}

/* The integer constants a forwarded Grid.Row, Grid.Column, Grid.RowSpan and Grid.ColumnSpan reach: the loader's integer
 * dispatch lives in xaml_controls.c, which forwards the names it does not take itself to the element layer, so the
 * compiled-markup constants arrive here (the fixture's constants arrive as float nodes through
 * raven_xaml_elements_set_float below). */
HRESULT raven_xaml_elements_set_integer(IInspectable *object, const WCHAR *name, UINT32 length, int64_t value)
{
	if (!object)
		return E_POINTER;
	if (same_text(name, length, L"Orientation") || same_text(name, length, L"HorizontalAlignment") ||
		same_text(name, length, L"VerticalAlignment")) {
		const int orientation = same_text(name, length, L"Orientation");
		if (value < 0 || value > (orientation ? 1 : 3))
			return (RAVEN_XAML_INVALIDARG(), E_INVALIDARG);
		grid1 *grid = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			if (orientation && self->shape != grid_shape_stackpanel) { grid->lpVtbl->Release(grid); return S_FALSE; }
			if (orientation) self->orientation = (UINT32)value;
			else if (same_text(name, length, L"HorizontalAlignment")) self->horizontal_alignment = (UINT32)value;
			else self->vertical_alignment = (UINT32)value;
			grid->lpVtbl->Release(grid);
			raven_render_changed();
			return S_OK;
		}
		panel1 *panel = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
			if (panel->lpVtbl == &panel_table) {
				struct grid *self = ((struct panel_part *)panel)->owner;
				if (orientation && self->shape != grid_shape_stackpanel) {
					panel->lpVtbl->Release(panel);
					return S_FALSE;
				}
				if (orientation) self->orientation = (UINT32)value;
				else if (same_text(name, length, L"HorizontalAlignment")) self->horizontal_alignment = (UINT32)value;
				else self->vertical_alignment = (UINT32)value;
			}
			panel->lpVtbl->Release(panel);
			raven_render_changed();
			return S_OK;
		}
		textblock1 *textblock = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
			(void **)&textblock)) && textblock) {
			struct textblock *self = (struct textblock *)textblock;
			if (orientation) { textblock->lpVtbl->Release(textblock); return S_FALSE; }
			if (same_text(name, length, L"HorizontalAlignment")) self->horizontal_alignment = (UINT32)value;
			else self->vertical_alignment = (UINT32)value;
			textblock->lpVtbl->Release(textblock);
			raven_render_changed();
			return S_OK;
		}
		button1 *button = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
			struct button *self = ((struct button1_part *)button)->owner;
			if (orientation) { button->lpVtbl->Release(button); return S_FALSE; }
			if (same_text(name, length, L"HorizontalAlignment")) self->fw_horizontal_alignment = (INT32)value;
			else self->fw_vertical_alignment = (INT32)value;
			button->lpVtbl->Release(button);
			raven_render_changed();
			return S_OK;
		}
		return S_FALSE;
	}
	if (same_text(name, length, L"Row"))
		return value < 0 || value > 0xffff ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : store_slot(object, grid_slot_row, (UINT32)value);
	if (same_text(name, length, L"Column"))
		return value < 0 || value > 0xffff ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : store_slot(object, grid_slot_column, (UINT32)value);
	if (same_text(name, length, L"RowSpan"))
		return value < 0 || value > 0xffff ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : store_slot(object, grid_slot_row_span, (UINT32)value);
	if (same_text(name, length, L"ColumnSpan"))
		return value < 0 || value > 0xffff ? (RAVEN_XAML_INVALIDARG(), E_INVALIDARG) : store_slot(object, grid_slot_column_span, (UINT32)value);
	return S_FALSE;
}

HRESULT raven_xaml_elements_set_float(IInspectable *object, const WCHAR *name, UINT32 length, float value)
{
	grid1 *grid = NULL;
	if (!object)
		return E_POINTER;
	if (same_text(name, length, L"Spacing")) {
		struct grid *self = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
			if (grid->lpVtbl == &grid1_table)
				self = ((struct grid1_part *)grid)->owner;
			grid->lpVtbl->Release(grid);
		}
		if (!self) {
			panel1 *panel = NULL;
			if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
				if (panel->lpVtbl == &panel_table)
					self = ((struct panel_part *)panel)->owner;
				panel->lpVtbl->Release(panel);
			}
		}
		if (!self || self->shape != grid_shape_stackpanel) return S_FALSE;
		self->spacing = value;
		raven_render_changed();
		return S_OK;
	}
	if (same_text(name, length, L"Row") || same_text(name, length, L"Column") ||
		same_text(name, length, L"RowSpan") || same_text(name, length, L"ColumnSpan")) {
		if (value < 0.0f || value > 65535.0f)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2503\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		return store_slot(object,
			same_text(name, length, L"Row") ? grid_slot_row :
			same_text(name, length, L"Column") ? grid_slot_column :
			same_text(name, length, L"RowSpan") ? grid_slot_row_span : grid_slot_column_span,
			(UINT32)value);
	}
	if (same_text(name, length, L"FontSize")) {
		/* The text size in DIPs; the real property rejects non-positive sizes and so does this. */
		textblock1 *textblock = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
			(void **)&textblock)) || !textblock)
			return S_FALSE;
		if (textblock->lpVtbl == &textblock_table) {
			struct textblock *self = (struct textblock *)textblock;
			if (value <= 0.0f) {
				textblock->lpVtbl->Release(textblock);
				{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2520\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
			}
			self->font_size = value;
			raven_render_changed();
		}
		textblock->lpVtbl->Release(textblock);
		return S_OK;
	}
	if (!same_text(name, length, L"Width") && !same_text(name, length, L"Height") &&
		!same_text(name, length, L"StrokeThickness") && !same_text(name, length, L"RadiusX") &&
		!same_text(name, length, L"RadiusY"))
		return S_FALSE;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			if (same_text(name, length, L"Width"))
				self->width = value;
			else if (same_text(name, length, L"Height"))
				self->height = value;
			else if (self->shape == grid_shape_rectangle && same_text(name, length, L"StrokeThickness"))
				self->stroke_thickness = value;
			else if (self->shape == grid_shape_rectangle && same_text(name, length, L"RadiusX"))
				self->radius_x = value;
			else if (self->shape == grid_shape_rectangle && same_text(name, length, L"RadiusY"))
				self->radius_y = value;
			raven_render_changed();
		}
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			if (same_text(name, length, L"Width")) self->width = value;
			else self->height = value;
			raven_render_changed();
		}
		panel->lpVtbl->Release(panel);
		return S_OK;
	}
	/* The button carries its own size too: the fixture positions it with Width and Height, and the render pass reads both back
	 * for the rectangle the hit test works from. */
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl == &button1_table) {
			struct button *self = ((struct button1_part *)button)->owner;
			if (same_text(name, length, L"Width"))
				self->width = value;
			else
				self->height = value;
			raven_render_changed();
		}
		button->lpVtbl->Release(button);
		return S_OK;
	}
	return S_FALSE;
}

HRESULT raven_xaml_elements_set_thickness(IInspectable *object, const WCHAR *name, UINT32 length,
	double left, double top, double right, double bottom)
{
	if (!object || !same_text(name, length, L"Margin")) return S_FALSE;
	grid1 *grid = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		struct grid *self = ((struct grid1_part *)grid)->owner;
		self->margin = (struct element_thickness){left, top, right, bottom};
		grid->lpVtbl->Release(grid); raven_render_changed(); return S_OK;
	}
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel,
		(void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			self->margin = (struct element_thickness){left, top, right, bottom};
		}
		panel->lpVtbl->Release(panel); raven_render_changed(); return S_OK;
	}
	textblock1 *textblock = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock)) && textblock) {
		struct textblock *self = (struct textblock *)textblock;
		self->margin = (struct element_thickness){left, top, right, bottom};
		textblock->lpVtbl->Release(textblock); raven_render_changed(); return S_OK;
	}
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		struct button *self = ((struct button1_part *)button)->owner;
		self->fw_margin = (struct button_framework_thickness){left, top, right, bottom};
		button->lpVtbl->Release(button); raven_render_changed(); return S_OK;
	}
	return S_FALSE;
}

HRESULT raven_xaml_elements_set_gridlength(IInspectable *object, const WCHAR *name, UINT32 length, UINT32 unit, double value)
{
	if (!object || unit > GridUnitType_Star || value < 0.0) return (RAVEN_XAML_INVALIDARG(), E_INVALIDARG);
	if (same_text(name, length, L"Height")) {
		row_definition1 *row = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinition,
			(void **)&row)) || !row) return S_FALSE;
		struct row_definition *self = (struct row_definition *)row;
		self->height = value; self->unit = unit;
		row->lpVtbl->Release(row); raven_render_changed(); return S_OK;
	}
	if (same_text(name, length, L"Width")) {
		column_definition1 *column = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinition,
			(void **)&column)) || !column) return S_FALSE;
		struct column_definition *self = (struct column_definition *)column;
		self->width = value; self->unit = unit;
		column->lpVtbl->Release(column); raven_render_changed(); return S_OK;
	}
	return S_FALSE;
}

HRESULT raven_xaml_elements_set_text(IInspectable *object, const WCHAR *name, UINT32 length, const WCHAR *text, UINT32 text_length)
{
	grid1 *grid = NULL;
	panel1 *panel = NULL;
	textblock1 *textblock = NULL;
	HRESULT result;
	if (!object)
		return E_POINTER;
	if (same_text(name, length, L"Source") || same_text(name, length, L"Image_Source")) {
		struct grid *self = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
			if (grid->lpVtbl == &grid1_table)
				self = ((struct grid1_part *)grid)->owner;
			grid->lpVtbl->Release(grid);
		}
		if (!self && SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
			if (panel->lpVtbl == &panel_table)
				self = ((struct panel_part *)panel)->owner;
			panel->lpVtbl->Release(panel);
		}
		if (self && self->shape == grid_shape_image) {
					HSTRING source = NULL;
					result = WindowsCreateString(text, text_length, &source);
					if (SUCCEEDED(result)) {
						BYTE *pixels = NULL;
						UINT32 pixel_width = 0, pixel_height = 0, pixel_stride = 0;
						const HRESULT decoded = raven_xaml_image_decode_uri(text, text_length, &pixels,
							&pixel_width, &pixel_height, &pixel_stride);
						if (self->image_uri)
							WindowsDeleteString(self->image_uri);
						if (self->image_pixels)
							HeapFree(GetProcessHeap(), 0, self->image_pixels);
						self->image_uri = source;
						self->image_pixels = SUCCEEDED(decoded) ? pixels : NULL;
						self->image_pixel_width = SUCCEEDED(decoded) ? pixel_width : 0;
						self->image_pixel_height = SUCCEEDED(decoded) ? pixel_height : 0;
						self->image_pixel_stride = SUCCEEDED(decoded) ? pixel_stride : 0;
						if (FAILED(decoded))
							raven_trace_note("raven-xaml: Image_Source decode unavailable\n");
					}
					if (SUCCEEDED(result))
						raven_render_changed();
					return result;
		}
		return S_FALSE;
	}
	if (same_text(name, length, L"Background")) {
		COLORREF color = 0;
		BYTE alpha = 0;
		const int named = named_color(text, text_length, &color, &alpha);
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) || !grid)
			return S_FALSE;
		if (grid->lpVtbl == &grid1_table && named)
			grid_store_color(((struct grid1_part *)grid)->owner, color, alpha, NULL);
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	if (same_text(name, length, L"Foreground")) {
		COLORREF color = 0;
		BYTE alpha = 0;
		textblock1 *textblock = NULL;
		const int named = named_color(text, text_length, &color, &alpha);
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
			(void **)&textblock)) || !textblock)
			return S_FALSE;
		if (textblock->lpVtbl == &textblock_table && named)
			textblock_store_color((struct textblock *)textblock, color, alpha, NULL);
		textblock->lpVtbl->Release(textblock);
		return S_OK;
	}
	if (!same_text(name, length, L"Text"))
		return S_FALSE;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock)) || !textblock)
		return S_FALSE;
	HSTRING value = NULL;
	result = WindowsCreateString(text, text_length, &value);
	if (SUCCEEDED(result)) {
		result = textblock->lpVtbl->put_Text(textblock, (uint64_t)(uintptr_t)value);
		WindowsDeleteString(value);
	}
	textblock->lpVtbl->Release(textblock);
	return result;
}

/* The "Template" object property (the loader path) routes to the fixture-facing export defined later in this file: the
 * same store put_Template serves, so a compiled document that declares a ControlTemplate under a button reaches the
 * engine state the style route and the direct put share. An element without control storage answers S_FALSE through
 * the export's own dispatch — the skip convention every property the engine does not store follows. */
HRESULT raven_xaml_element_put_template(IInspectable *object, IInspectable *template_object);

/* Native storage for the element classes whose layout structs are owned here. Other FrameworkElements (notably Page and
 * the composed frame) expose Resources through their IFrameworkElement face below. */
static IInspectable **element_resources_slot(IInspectable *object)
{
	IInspectable **slot = NULL;
	grid1 *grid = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table)
			slot = &((struct grid1_part *)grid)->owner->resources;
		grid->lpVtbl->Release(grid);
	} else if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		if (textblock->lpVtbl == &textblock_table)
			slot = &((struct textblock *)textblock)->resources;
		textblock->lpVtbl->Release(textblock);
	} else if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) && button) {
		if (button->lpVtbl == &button1_table)
			slot = &((struct button1_part *)button)->owner->resources;
		button->lpVtbl->Release(button);
	}
	return slot;
}

/* Managed Page subclasses arrive as projected inspectables and do not always expose the concrete framework face our
 * native controls use. The XAML loader still assigns FrameworkElement.Resources on them; retain that property here when
 * neither native element storage nor the projected IFrameworkElement setter accepts it. Keeping an owner reference makes
 * the pointer key stable for later resource-scope walks, and keeping the value reference matches the WinRT property. */
struct projected_resources_entry {
	IUnknown *identity;
	IInspectable *dictionary;
	struct projected_resources_entry *next;
};

static SRWLOCK projected_resources_lock = SRWLOCK_INIT;
static struct projected_resources_entry *projected_resources;

static HRESULT projected_resources_identity(IInspectable *owner, IUnknown **identity)
{
	if (!owner || !identity)
		return E_POINTER;
	*identity = NULL;
	return owner->lpVtbl->QueryInterface(owner, &IID_IUnknown, (void **)identity);
}

static HRESULT projected_resources_put(IInspectable *owner, IInspectable *dictionary)
{
	struct projected_resources_entry *entry;
	IUnknown *identity = NULL;
	HRESULT result;
	if (!owner)
		return E_POINTER;
	result = projected_resources_identity(owner, &identity);
	if (FAILED(result) || !identity)
		return FAILED(result) ? result : E_NOINTERFACE;
	AcquireSRWLockExclusive(&projected_resources_lock);
	for (entry = projected_resources; entry; entry = entry->next)
		if (entry->identity == identity)
			break;
	if (!entry) {
		entry = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *entry);
		if (!entry) {
			ReleaseSRWLockExclusive(&projected_resources_lock);
			identity->lpVtbl->Release(identity);
			return E_OUTOFMEMORY;
		}
		entry->identity = identity;
		identity = NULL;
		entry->next = projected_resources;
		projected_resources = entry;
	}
	if (dictionary)
		IInspectable_AddRef(dictionary);
	if (entry->dictionary)
		IInspectable_Release(entry->dictionary);
	entry->dictionary = dictionary;
	ReleaseSRWLockExclusive(&projected_resources_lock);
	if (identity)
		identity->lpVtbl->Release(identity);
	return S_OK;
}

static HRESULT projected_resources_get(IInspectable *owner, IInspectable **out)
{
	struct projected_resources_entry *entry;
	IUnknown *identity = NULL;
	HRESULT result;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!owner)
		return E_POINTER;
	result = projected_resources_identity(owner, &identity);
	if (FAILED(result) || !identity)
		return FAILED(result) ? result : E_NOINTERFACE;
	AcquireSRWLockShared(&projected_resources_lock);
	for (entry = projected_resources; entry; entry = entry->next)
		if (entry->identity == identity)
			break;
	if (entry && entry->dictionary) {
		IInspectable_AddRef(entry->dictionary);
		*out = entry->dictionary;
	}
	ReleaseSRWLockShared(&projected_resources_lock);
	identity->lpVtbl->Release(identity);
	return *out ? S_OK : S_FALSE;
}

static HRESULT framework_resources_put(IInspectable *object, IInspectable *dictionary)
{
	IInspectable *framework = NULL;
	void **vtable;
	HRESULT (WINAPI *put_resources)(IInspectable *, uint64_t);
	HRESULT result = object->lpVtbl->QueryInterface(object, &IID_frame_framework, (void **)&framework);
	if (FAILED(result) || !framework)
		return S_FALSE;
	vtable = *(void ***)framework;
	put_resources = (HRESULT (WINAPI *)(IInspectable *, uint64_t))vtable[8];
	result = put_resources(framework, (uint64_t)(uintptr_t)dictionary);
	framework->lpVtbl->Release(framework);
	return result == E_NOTIMPL || result == E_NOINTERFACE ? S_FALSE : result;
}

static HRESULT framework_resources_get(IInspectable *object, IInspectable **out)
{
	IInspectable *framework = NULL;
	void **vtable;
	HRESULT (WINAPI *get_resources)(IInspectable *, uint64_t);
	HRESULT result = object->lpVtbl->QueryInterface(object, &IID_frame_framework, (void **)&framework);
	if (FAILED(result) || !framework)
		return S_FALSE;
	vtable = *(void ***)framework;
	get_resources = (HRESULT (WINAPI *)(IInspectable *, uint64_t))vtable[7];
	result = get_resources(framework, (uint64_t)(uintptr_t)out);
	framework->lpVtbl->Release(framework);
	if (result == E_NOTIMPL || result == E_NOINTERFACE) {
		*out = NULL;
		return S_FALSE;
	}
	return result;
}

/* FrameworkElement.Resources: the dictionary a compiled page fills with SetValue before adding its keys, and reads back
 * through the property. The element keeps an owned reference; a second assignment replaces the first. Resource lookup does
 * not consult the dictionary yet, so nothing consumes the stored reference. */
HRESULT __declspec(dllexport) raven_xaml_element_put_resources(IInspectable *object, IInspectable *dictionary)
{
	IInspectable **slot;
	if (!object)
		return E_POINTER;
	slot = element_resources_slot(object);
	if (!slot) {
		/* A projected Page may accept the native FrameworkElement setter while exposing no matching getter. Store the
		 * assignment by COM identity as well, so resource-scope lookup can retrieve the exact dictionary the XBF assigned. */
		const HRESULT stored = projected_resources_put(object, dictionary);
		HRESULT result;
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0)) {
			char note[192];
			wsprintfA(note, "element put resources object=%08lx%08lx dictionary=%08lx%08lx stored=0x%08lx\r\n",
				(unsigned long)((uint64_t)(uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
				(unsigned long)((uint64_t)(uintptr_t)dictionary >> 32), (unsigned long)(uintptr_t)dictionary,
				(unsigned long)stored);
			raven_trace_resource_note(note);
		}
		if (FAILED(stored))
			return stored;
		result = framework_resources_put(object, dictionary);
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0)) {
			char note[128];
			wsprintfA(note, "element framework resources put object=%08lx%08lx hr=0x%08lx\r\n",
				(unsigned long)((uint64_t)(uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
				(unsigned long)result);
			raven_trace_resource_note(note);
		}
		return FAILED(result) && result != E_NOTIMPL && result != E_NOINTERFACE ? result : S_OK;
	}
	if (dictionary)
		IInspectable_AddRef(dictionary);
	if (*slot)
		IInspectable_Release(*slot);
	*slot = dictionary;
	return S_OK;
}

/* The dictionary the element holds, borrowed and not created: resource lookup walks the scope stack and must not turn
 * every element it passes into one that owns an empty dictionary. */
HRESULT raven_xaml_element_resources_existing(IInspectable *object, IInspectable **out)
{
	IInspectable **slot;
	HRESULT result;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!object)
		return S_FALSE;
	slot = element_resources_slot(object);
	if (slot && *slot) {
		IInspectable_AddRef(*slot);
		*out = *slot;
		return S_OK;
	}
	result = projected_resources_get(object, out);
	if (result == S_OK) {
		if (GetEnvironmentVariableA("RAVEN_TRACE_FRAMEWORK_RESOURCES", NULL, 0)) {
			char note[192];
			wsprintfA(note, "element get resources projected object=%08lx%08lx dictionary=%08lx%08lx\r\n",
				(unsigned long)((uint64_t)(uintptr_t)object >> 32), (unsigned long)(uintptr_t)object,
				(unsigned long)((uint64_t)(uintptr_t)*out >> 32), (unsigned long)(uintptr_t)*out);
			raven_trace_resource_note(note);
		}
		return S_OK;
	}
	/* The FrameworkElement getter creates its Resources dictionary on first access, as it does on Windows. The owned
	 * result lets lookup release it after probing without retaining every scope object. */
	return framework_resources_get(object, out);
}

HRESULT __declspec(dllexport) raven_xaml_element_get_resources(IInspectable *object, IInspectable **out)
{
	IInspectable **slot;
	if (!object || !out)
		return E_POINTER;
	*out = NULL;
	slot = element_resources_slot(object);
	if (!slot) {
		HRESULT existing = projected_resources_get(object, out);
		return existing == S_OK ? S_OK : framework_resources_get(object, out);
	}
	if (!*slot) {
		/* Created on first read, so an element that never uses Resources carries no dictionary. */
		IInspectable *created = NULL;
		const HRESULT made = raven_xaml_create_stable(371, &created);
		if (FAILED(made) || !created)
			return FAILED(made) ? made : E_OUTOFMEMORY;
		*slot = created;
	}
	IInspectable_AddRef(*slot);
	*out = *slot;
	return S_OK;
}

HRESULT raven_xaml_elements_set_object(IInspectable *object, const WCHAR *name, UINT32 length, IInspectable *value)
{
	panel1 *panel = NULL;
	content_control *content = NULL;
	HRESULT result;
	if (!object)
		return E_POINTER;
	if (same_text(name, length, L"Source") || same_text(name, length, L"Image_Source")) {
		grid1 *grid = NULL;
		struct grid *self = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
			if (grid->lpVtbl == &grid1_table)
				self = ((struct grid1_part *)grid)->owner;
			grid->lpVtbl->Release(grid);
		}
		if (!self && SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
			if (panel->lpVtbl == &panel_table)
				self = ((struct panel_part *)panel)->owner;
			panel->lpVtbl->Release(panel);
		}
		if (self && self->shape == grid_shape_image) {
			if (value)
				IInspectable_AddRef(value);
			if (self->image_source)
				IInspectable_Release(self->image_source);
			self->image_source = value;
			raven_render_changed();
			return S_OK;
		}
		return S_FALSE;
	}
	if (same_text(name, length, L"Children")) {
		void *children = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) || !panel)
			return S_FALSE;
		result = panel->lpVtbl->get_Children(panel, (uint64_t)(uintptr_t)&children);
		panel->lpVtbl->Release(panel);
		if (FAILED(result) || !children)
			return FAILED(result) ? result : S_FALSE;
		/* The vector is whatever IVector<UIElement> the panel handed out; the vtable layout is the parameterized ABI, so
		 * Append reaches the panel's own collection. */
		result = ((struct children_vector *)children)->lpVtbl->Append((struct children_vector *)children, (ui_element *)value);
		((IInspectable *)children)->lpVtbl->Release((IInspectable *)children);
		if (SUCCEEDED(result))
			raven_render_changed();
		return result;
	}
	/* Border has a single Child property rather than Panel.Children. Dashboard templates put whole
	 * sections under Borders, so keep that object and let the renderer walk it like the other
	 * single-child containers. */
	if (same_text(name, length, L"Child")) {
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel,
			(void **)&panel)) || !panel)
			return S_FALSE;
		if (panel->lpVtbl != &panel_table || ((struct panel_part *)panel)->owner->shape != grid_shape_border) {
			panel->lpVtbl->Release(panel);
			return S_FALSE;
		}
		struct grid *self = ((struct panel_part *)panel)->owner;
		if (value)
			IInspectable_AddRef(value);
		if (self->border_child)
			IInspectable_Release(self->border_child);
		self->border_child = value;
		panel->lpVtbl->Release(panel);
		raven_render_changed();
		return S_OK;
	}
	if (same_text(name, length, L"RowDefinitions") || same_text(name, length, L"ColumnDefinitions")) {
		grid1 *grid = NULL;
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) || !grid)
			return S_FALSE;
		if (grid->lpVtbl != &grid1_table) {
			grid->lpVtbl->Release(grid);
			return S_FALSE;
		}
		struct grid *self = ((struct grid1_part *)grid)->owner;
		struct children_vector *vector = same_text(name, length, L"RowDefinitions") ? self->rows : self->columns;
		grid->lpVtbl->Release(grid);
		result = vector->lpVtbl->Append(vector, (ui_element *)value);
		if (SUCCEEDED(result))
			raven_render_changed();
		return result;
	}
	/* SplitView does not implement IContentControl, but its Content and Pane are ordinary object-valued XAML
	 * properties. Route them to their dedicated storage before the generic ContentControl path; otherwise the XBF
	 * property assignment is treated as unsupported and a Dashboard's SplitView remains visually empty. */
	if (same_text(name, length, L"Content") || same_text(name, length, L"Pane")) {
		struct splitview_part *splitview = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object,
			&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, (void **)&splitview)) && splitview) {
			if (splitview->lpVtbl == &splitview_table && splitview->owner->shape == grid_shape_splitview) {
				struct grid *self = splitview->owner;
				if (GetEnvironmentVariableA("RAVEN_TRACE_FRAME_CONTENT", NULL, 0)) {
					char note[192];
					wsprintfA(note, "raven-xaml: SplitView object property %s owner=%p value=%p\n",
						same_text(name, length, L"Content") ? "Content" : "Pane", self, value);
					raven_trace_note(note);
				}
				IInspectable **slot = same_text(name, length, L"Content") ?
					&self->splitview_content : &self->splitview_pane;
				if (value)
					IInspectable_AddRef(value);
				if (*slot)
					IInspectable_Release(*slot);
				*slot = value;
				raven_render_changed();
				IInspectable_Release((IInspectable *)splitview);
				return S_OK;
			}
			IInspectable_Release((IInspectable *)splitview);
		}
	}
	if (same_text(name, length, L"Content")) {
		struct flyout_part *flyout = NULL;
		if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &iid_flyout, (void **)&flyout)) && flyout) {
			result = flyout->lpVtbl->put_Content(flyout, value);
			flyout->lpVtbl->Release(flyout);
			return result;
		}
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl, (void **)&content)) || !content)
			return S_FALSE;
		result = content->lpVtbl->put_Content(content, (uint64_t)(uintptr_t)value);
		content->lpVtbl->Release(content);
		return result;
	}
	if (same_text(name, length, L"Template")) {
		/* The value must be an engine ControlTemplate and the target must carry control storage; put_Template answers
		 * E_INVALIDARG for the wrong kind and S_FALSE for an element without it, which the caller reads as the skip. */
		return raven_xaml_element_put_template(object, value);
	}
	if (same_text(name, length, L"ContentTemplate")) {
		/* The presenter's own content template (stable 525): an engine ControlTemplate stored on the presenter, S_FALSE
		 * for any other element — the skip convention. */
		return presenter_store_content_template(object, value);
	}
	if (same_text(name, length, L"Resources"))
		return raven_xaml_element_put_resources(object, value);
	return S_FALSE;
}

/* The per-element Style property and the application of a style's setters.
 *
 * put_Style is the application point: storing the style runs its Setters against the element's OWN storage — the BasedOn
 * chain's setters first, the style's own after (raven_style_apply in xaml_styles.c), so a property the derived style sets
 * lands after what the base applied and wins, the real XAML precedence. Each setter goes through the same stores the
 * loader and the direct property puts use, so the pixel follows a styled value the way it follows a direct put: a colour
 * through the named-colour path the compiled Background uses (the value an IInspectable HSTRING of the colour name) or a
 * composition colour brush, a number into the font size or the extent. The application is validated before it mutates: a
 * setter whose property the element stores but whose value is of the wrong kind fails the whole put with E_INVALIDARG —
 * chosen over S_FALSE because S_FALSE reads as "succeeded with no effect" and would hide the bad setter — and the
 * element keeps its previous state. A property the element has no storage for is skipped: without DependencyProperty the
 * engine cannot tell a name it does not store from one it will, so only a wrong KIND on a stored property fails. A NULL
 * put clears the reference and applies nothing: the engine RE-APPLIES on put and does not revert, so a property an old
 * style set and the new one does not stays where the old one left it — the honest approximation until the engine tracks
 * which values a style application owns. A setter appended to an already-applied style does not re-apply; put_Style is
 * the application point. */

/* The BasedOn-chain application xaml_styles.c provides for put_Style: it walks the style and its bases (base setters
 * first, a depth cap guarding a cycle) and hands every stored setter pair to the callback. Declared here rather than in
 * xaml_styles.h because the shared style header carries only the surface the previous stage needed. */
HRESULT raven_style_apply(IInspectable *style,
	HRESULT (*apply)(void *context, const WCHAR *name, UINT32 length, IInspectable *value, int check_only),
	void *context, int check_only);

/* A boxed string value: IReference`1<HSTRING>, what a WinRT caller passes for a string setter value. */
static int style_boxed_text(IInspectable *value, HSTRING *out)
{
	__FIReference_1_HSTRING *box = NULL;
	HSTRING string = NULL;
	if (FAILED(value->lpVtbl->QueryInterface(value, &IID___FIReference_1_HSTRING, (void **)&box)) || !box)
		return 0;
	const int boxed = box->lpVtbl->get_Value(box, &string) == S_OK && string;
	box->lpVtbl->Release(box);
	*out = string;
	return boxed;
}

/* A boxed number value: IReference`1<double>, the boxing a WinRT caller uses for the numeric properties. */
static int style_boxed_number(IInspectable *value, float *number)
{
	__FIReference_1_DOUBLE *box = NULL;
	double read = 0;
	if (FAILED(value->lpVtbl->QueryInterface(value, &IID___FIReference_1_DOUBLE, (void **)&box)) || !box)
		return 0;
	const int boxed = box->lpVtbl->get_Value(box, &read) == S_OK;
	box->lpVtbl->Release(box);
	*number = (float)read;
	return boxed;
}

/* A brush value: the composition colour brush is the brush the engine can read a colour from, the way Panel.Background
 * treats one; the engine SolidColorBrush the theme dictionaries build reads through the same reader, so a dictionary
 * brush lands where a composition colour brush would. */
static int style_brush_color(IInspectable *value, COLORREF *color, BYTE *alpha)
{
	__x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush *brush = NULL;
	if (SUCCEEDED(value->lpVtbl->QueryInterface(value, &IID___x_ABI_CWindows_CUI_CComposition_CICompositionColorBrush,
		(void **)&brush)) && brush) {
		__x_ABI_CWindows_CUI_CColor read;
		int matched = 0;
		if (brush->lpVtbl->get_Color(brush, &read) == S_OK) {
			*color = RGB(read.R, read.G, read.B);
			*alpha = read.A;
			matched = 1;
		}
		brush->lpVtbl->Release(brush);
		return matched;
	}
	{
		__x_ABI_CWindows_CUI_CColor read;
		if (raven_solid_brush_get_color(value, &read) != S_OK)
			return 0;
		*color = RGB(read.R, read.G, read.B);
		*alpha = read.A;
	}
	return 1;
}

/* The application of one setter value to the grid's own storage. check_only validates the value kind without mutating:
 * put_Style runs the whole chain through it before it stores anything, so a wrong-kind value fails the application with
 * E_INVALIDARG and leaves the element exactly as it was. */
static volatile LONG splitview_trace_lock;

static void trace_splitview_file(const char *path, const char *line)
{
	DWORD written;
	HANDLE file;
	while (InterlockedCompareExchange(&splitview_trace_lock, 1, 0) != 0)
		Sleep(0);
	file = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
		OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file != INVALID_HANDLE_VALUE) {
		WriteFile(file, line, (DWORD)lstrlenA(line), &written, NULL);
		CloseHandle(file);
	}
	InterlockedExchange(&splitview_trace_lock, 0);
}

static HRESULT grid_apply_setter(void *state, const WCHAR *name, UINT32 length, IInspectable *value, int check_only)
{
	struct grid *self = state;
	if (same_text(name, length, L"Template") && self->shape == grid_shape_splitview) {
		IInspectable *root = NULL;
		HRESULT template_result = value ? raven_xaml_control_template_root(value, &root) : E_INVALIDARG;
		if (GetEnvironmentVariableA("RAVEN_TRACE_NAVIGATION_VIEW_STYLE", NULL, 0)) {
			char note[160];
			wsprintfA(note, "SplitView style Template value=%d root=%d hr=0x%08lx check=%d\n",
				value != NULL, root != NULL, (unsigned long)template_result, check_only);
			raven_trace_note(note);
			trace_splitview_file("C:\\Windows\\Temp\\RavenSplitViewStyle.txt", note);
		}
		if (!value || template_result != S_OK)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:Template\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (root)
			IInspectable_Release(root);
		if (!check_only)
			element_store_template((IInspectable *)&self->first, &self->template_value, value);
		return S_OK;
	}
	if (same_text(name, length, L"Background")) {
		COLORREF color = 0;
		BYTE alpha = 0;
		if (value && style_brush_color(value, &color, &alpha)) {
			if (!check_only) {
				value->lpVtbl->AddRef(value);
				grid_store_color(self, color, alpha, value);
			}
			return S_OK;
		}
		HSTRING string = NULL;
		if (value && style_boxed_text(value, &string)) {
			UINT32 text_length = 0;
			const WCHAR *text = WindowsGetStringRawBuffer(string, &text_length);
			const int named = named_color(text, text_length, &color, &alpha);
			WindowsDeleteString(string);
			if (named) {
				if (!check_only)
					grid_store_color(self, color, alpha, NULL);
				return S_OK;
			}
		}
		/* A value that is neither a colour brush nor a colour name — a number where a colour is wanted, or a spelling
		 * the engine does not know — fails the application; put_Style answers E_INVALIDARG and stores nothing. */
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2859\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	/* The Rectangle's own shape properties. The fill rides the brush slot the Background store keeps (a rectangle has
	 * no Background); a colour brush lands there the way a Background does, and so does the boxed colour a compiled
	 * theme dictionary hands a ThemeResource lookup and the named-colour constant. A value the engine cannot read
	 * fails the application the way the Background setter does — the trace then names the runtime class the resource
	 * resolved to. Stroke stores beside it; the thickness and the corner radii are numbers. The outline and radii are
	 * stored without rendering yet, the way the Border stores what it cannot paint. */
	if (self->shape == grid_shape_rectangle &&
		(same_text(name, length, L"Fill") || same_text(name, length, L"Stroke"))) {
		const int fill = same_text(name, length, L"Fill");
		COLORREF color = 0;
		BYTE alpha = 0;
		if (value && style_brush_color(value, &color, &alpha)) {
			if (!check_only) {
				value->lpVtbl->AddRef(value);
				if (fill) {
					grid_store_color(self, color, alpha, value);
					rectangle_fill_note(color, alpha);
				} else
					grid_store_stroke(self, color, alpha, value);
			}
			return S_OK;
		}
		__x_ABI_CWindows_CUI_CColor boxed;
		if (value && raven_color_value_of(value, &boxed) == S_OK) {
			if (!check_only) {
				color = RGB(boxed.R, boxed.G, boxed.B);
				alpha = boxed.A;
				if (fill) {
					grid_store_color(self, color, alpha, NULL);
					rectangle_fill_note(color, alpha);
				} else
					grid_store_stroke(self, color, alpha, NULL);
			}
			return S_OK;
		}
		HSTRING string = NULL;
		if (value && style_boxed_text(value, &string)) {
			UINT32 text_length = 0;
			const WCHAR *text = WindowsGetStringRawBuffer(string, &text_length);
			const int named = named_color(text, text_length, &color, &alpha);
			WindowsDeleteString(string);
			if (named) {
				if (!check_only) {
					if (fill) {
						grid_store_color(self, color, alpha, NULL);
						rectangle_fill_note(color, alpha);
					} else
						grid_store_stroke(self, color, alpha, NULL);
				}
				return S_OK;
			}
		}
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:3212\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (self->shape == grid_shape_rectangle &&
		(same_text(name, length, L"StrokeThickness") || same_text(name, length, L"RadiusX") ||
			same_text(name, length, L"RadiusY"))) {
		float number = 0;
		if (!value || !style_boxed_number(value, &number))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:3222\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (!check_only) {
			if (same_text(name, length, L"StrokeThickness"))
				self->stroke_thickness = number;
			else if (same_text(name, length, L"RadiusX"))
				self->radius_x = number;
			else
				self->radius_y = number;
			raven_render_changed();
		}
		return S_OK;
	}
	if (same_text(name, length, L"Width") || same_text(name, length, L"Height")) {
		float number = 0;
		if (!value || !style_boxed_number(value, &number))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2864\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (!check_only) {
			if (same_text(name, length, L"Width"))
				self->width = number;
			else
				self->height = number;
			raven_render_changed();
		}
		return S_OK;
	}
	/* A property the grid does not store is skipped: without DependencyProperty the engine cannot tell a name it has no
	 * storage for from one it will, so only a wrong kind on a stored property fails. */
	return S_OK;
}

/* The same application for a TextBlock: the Foreground colour, the font size (the real property rejects a non-positive
 * size and so does the application) and the text. */
static HRESULT textblock_apply_setter(void *state, const WCHAR *name, UINT32 length, IInspectable *value, int check_only)
{
	struct textblock *self = state;
	if (same_text(name, length, L"Foreground")) {
		COLORREF color = 0;
		BYTE alpha = 0;
		if (value && style_brush_color(value, &color, &alpha)) {
			if (!check_only) {
				value->lpVtbl->AddRef(value);
				textblock_store_color(self, color, alpha, value);
			}
			return S_OK;
		}
		HSTRING string = NULL;
		if (value && style_boxed_text(value, &string)) {
			UINT32 text_length = 0;
			const WCHAR *text = WindowsGetStringRawBuffer(string, &text_length);
			const int named = named_color(text, text_length, &color, &alpha);
			WindowsDeleteString(string);
			if (named) {
				if (!check_only)
					textblock_store_color(self, color, alpha, NULL);
				return S_OK;
			}
		}
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2906\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (same_text(name, length, L"FontSize")) {
		float number = 0;
		if (!value || !style_boxed_number(value, &number))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2911\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (number <= 0.0f)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2913\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (!check_only) {
			self->font_size = number;
			raven_render_changed();
		}
		return S_OK;
	}
	if (same_text(name, length, L"Text") ||
		(self->runtime_class_name == fonticon_class && same_text(name, length, L"Glyph"))) {
		HSTRING string = NULL;
		if (!value || !style_boxed_text(value, &string))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2923\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (!check_only) {
			UINT32 text_length = 0;
			const WCHAR *text = WindowsGetStringRawBuffer(string, &text_length);
			store_name(&self->text, text, text_length);
			raven_render_changed();
		}
		WindowsDeleteString(string);
		return S_OK;
	}
	return S_OK;
}

/* The same application for a Button: the extent (the render pass reads both fields for the rectangle the hit test works
 * from) and the Background colour, which the control chrome does not render yet — the fields store it until that stage,
 * the way the style reference itself was stored before this one. */
static HRESULT button_apply_setter(void *state, const WCHAR *name, UINT32 length, IInspectable *value, int check_only)
{
	struct button *self = state;
	if (same_text(name, length, L"Background")) {
		COLORREF color = 0;
		BYTE alpha = 0;
		if (value && style_brush_color(value, &color, &alpha)) {
			if (!check_only) {
				self->color = color;
				self->alpha = alpha;
			}
			return S_OK;
		}
		HSTRING string = NULL;
		if (value && style_boxed_text(value, &string)) {
			UINT32 text_length = 0;
			const WCHAR *text = WindowsGetStringRawBuffer(string, &text_length);
			const int named = named_color(text, text_length, &color, &alpha);
			WindowsDeleteString(string);
			if (named) {
				if (!check_only) {
					self->color = color;
					self->alpha = alpha;
				}
				return S_OK;
			}
		}
		{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2966\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
	}
	if (same_text(name, length, L"Width") || same_text(name, length, L"Height") ||
		same_text(name, length, L"MinWidth") || same_text(name, length, L"MaxWidth") ||
		same_text(name, length, L"MinHeight") || same_text(name, length, L"MaxHeight")) {
		float number = 0;
		if (!value || !style_boxed_number(value, &number))
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2971\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (!check_only) {
			if (same_text(name, length, L"Width"))
				self->width = number;
			else if (same_text(name, length, L"Height"))
				self->height = number;
			else if (same_text(name, length, L"MinWidth"))
				self->fw_min_width = number;
			else if (same_text(name, length, L"MaxWidth"))
				self->fw_max_width = number;
			else if (same_text(name, length, L"MinHeight"))
				self->fw_min_height = number;
			else
				self->fw_max_height = number;
			raven_render_changed();
		}
		return S_OK;
	}
	if (same_text(name, length, L"Template")) {
		/* The value must be an engine ControlTemplate: the wrong kind — a string box, a number, a Style — fails the
		 * application with E_INVALIDARG the way the colour setters do, and the check-only pass leaves the previous
		 * template untouched. A NULL value clears. */
		IInspectable *root = NULL;
		if (value && raven_xaml_control_template_root(value, &root) != S_OK)
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:2987\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		if (root)
			root->lpVtbl->Release(root);
		if (!check_only)
			button_store_template(self, value);
		return S_OK;
	}
	return S_OK;
}

/* The adapter raven_style_apply calls: the context carries the element's state, the per-kind setter application and the
 * slot the owned style reference is stored in (the same field in every element class this handles). */
struct style_target {
	IInspectable **slot;
	void *state;
	HRESULT (*apply)(void *state, const WCHAR *name, UINT32 length, IInspectable *value, int check_only);
};

static HRESULT style_apply_dispatch(void *context, const WCHAR *name, UINT32 length, IInspectable *value, int check_only)
{
	const struct style_target *target = context;
	return target->apply(target->state, name, length, value, check_only);
}

/* The element's setter application: which class it is, its state, and the slot its owned style reference lives in. Both the
 * Style put and a resource value resolved by the loader go through it. */
static int element_style_target(IInspectable *object, struct style_target *target)
{
	grid1 *grid = NULL;
	struct splitview_part *splitview = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	if (!object || !target)
		return 0;
	target->slot = NULL;
	target->state = NULL;
	target->apply = NULL;
	/* SplitView shares the grid storage and setter handler, but exposes its own interface vtable rather
	 * than IGrid. Its implicit NavigationView style must still be able to set the ControlTemplate. */
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object,
		&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, (void **)&splitview)) && splitview) {
		if (splitview->lpVtbl == &splitview_table && splitview->owner->shape == grid_shape_splitview) {
			struct grid *self = splitview->owner;
			target->slot = &self->style;
			target->state = self;
			target->apply = grid_apply_setter;
			IInspectable_Release((IInspectable *)splitview);
			return 1;
		}
		IInspectable_Release((IInspectable *)splitview);
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl != &grid1_table) {
			grid->lpVtbl->Release(grid);
			return 0;
		}
		struct grid *self = ((struct grid1_part *)grid)->owner;
		target->slot = &self->style;
		target->state = self;
		target->apply = grid_apply_setter;
		grid->lpVtbl->Release(grid);
		return 1;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		if (textblock->lpVtbl != &textblock_table) {
			textblock->lpVtbl->Release(textblock);
			return 0;
		}
		struct textblock *self = (struct textblock *)textblock;
		target->slot = &self->style;
		target->state = self;
		target->apply = textblock_apply_setter;
		textblock->lpVtbl->Release(textblock);
		return 1;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) && button) {
		if (button->lpVtbl != &button1_table) {
			button->lpVtbl->Release(button);
			return 0;
		}
		struct button *self = ((struct button1_part *)button)->owner;
		target->slot = &self->style;
		target->state = self;
		target->apply = button_apply_setter;
		button->lpVtbl->Release(button);
		return 1;
	}
	return 0;
}

/* A value the loader resolved from a resource dictionary: object properties first (Style, Resources, Template, Content),
 * then the per-kind setter stores, so a resource holding a brush, a colour name or a number lands where a style setter
 * would put it. S_FALSE is the skip convention for a name and element the engine stores nowhere. */
HRESULT __declspec(dllexport) raven_xaml_element_apply_value(IInspectable *object, const WCHAR *name, UINT32 length,
	IInspectable *value)
{
	struct style_target target;
	HRESULT result;
	INT32 enum_value;
	__x_ABI_CWindows_CUI_CColor color;
	double left, top, right, bottom;
	if (!object)
		return E_POINTER;
	if (raven_xaml_thickness_value_get(value, &left, &top, &right, &bottom))
		return raven_xaml_elements_set_thickness(object, name, length, left, top, right, bottom);
	if (raven_enum_value_of(value, &enum_value)) {
		result = raven_xaml_element_set_integer(object, name, length, enum_value);
		if (result != S_FALSE)
			return result;
	}
	if (raven_color_value_of(value, &color) == S_OK) {
		result = raven_acrylic_brush_set_color(object, name, length, &color);
		if (result != S_FALSE)
			return result;
	}
	if (((length == 21 && CompareStringOrdinal(name, (int)length, L"SolidColorBrush_Color", -1, FALSE) == CSTR_EQUAL) ||
		(length == 5 && CompareStringOrdinal(name, (int)length, L"Color", -1, FALSE) == CSTR_EQUAL)) &&
		raven_color_value_of(value, &color) == S_OK) {
		result = raven_solid_brush_put_color(object, &color);
		if (result != S_FALSE)
			return result;
	}
	/* A Style's own object properties: the compiled App.xaml's styles take their BasedOn through a resource reference
	 * (SetValueFromStaticResource Style_BasedOn), which lands here with the resolved base style. */
	if (length == 7 && CompareStringOrdinal(name, 7, L"BasedOn", -1, FALSE) == CSTR_EQUAL) {
		__x_ABI_CWindows_CUI_CXaml_CIStyle *style = NULL, *base = NULL;
		{
			char note[96];
			wsprintfA(note, "raven-xaml: BasedOn apply on object %p value %p\n", (void *)object, (void *)value);
			raven_trace_note(note);
		}
		if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle, (void **)&style)) || !style)
			return S_FALSE;
		if (FAILED(value->lpVtbl->QueryInterface(value, &IID__x_ABI_CWindows_CUI_CXaml_CIStyle, (void **)&base)) || !base) {
			style->lpVtbl->Release(style);
			{ raven_trace_note("raven-xaml: E_INVALIDARG at xaml_elements.c:3101\n"); { RAVEN_XAML_INVALIDARG(); return E_INVALIDARG; } }
		}
		base->lpVtbl->Release(base);
		result = style->lpVtbl->put_BasedOn(style, (uint64_t)(uintptr_t)value);
		style->lpVtbl->Release(style);
		return result;
	}
	result = raven_xaml_elements_set_object(object, name, length, value);
	if (result != S_FALSE || !element_style_target(object, &target))
		return result;
	return target.apply(target.state, name, length, value, FALSE);
}

/* The fixture-facing exports of the style property; the component exports only what it marks, so the style fixture reaches
 * these through GetProcAddress the way it reaches RavenXamlLoad. */
__declspec(dllexport) HRESULT raven_xaml_element_put_style(IInspectable *object, IInspectable *style)
{
	struct style_target target;
	HRESULT result;
	if (!object)
		return E_POINTER;
	if (!element_style_target(object, &target))
		return S_FALSE;
	/* Validate the whole chain before anything lands: a wrong-kind setter fails the put with E_INVALIDARG and the element
	 * keeps its previous state, including the style it already had. */
	if (style) {
		result = raven_style_apply(style, style_apply_dispatch, &target, TRUE);
		if (FAILED(result))
			return result;
	}
	/* Store the owned reference; a NULL put clears it. The engine re-applies on put and does not revert: a property an
	 * old style set and the new one does not stays where the old one left it. */
	if (style)
		style->lpVtbl->AddRef(style);
	if (*target.slot)
		(*target.slot)->lpVtbl->Release(*target.slot);
	*target.slot = style;
	/* Apply for real: the base setters first, the style's own after. Each store re-renders the way the direct put does;
	 * the final changed call covers the NULL put and a style with no setter the element stores. */
	if (style)
		raven_style_apply(style, style_apply_dispatch, &target, FALSE);
	raven_render_changed();
	return S_OK;
}

__declspec(dllexport) HRESULT raven_xaml_element_get_style(IInspectable *object, IInspectable **out)
{
	grid1 *grid = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!object)
		return S_FALSE;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl != &grid1_table) {
			grid->lpVtbl->Release(grid);
			return S_FALSE;
		}
		struct grid *self = ((struct grid1_part *)grid)->owner;
		*out = self->style;
		grid->lpVtbl->Release(grid);
	} else if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		if (textblock->lpVtbl != &textblock_table) {
			textblock->lpVtbl->Release(textblock);
			return S_FALSE;
		}
		*out = ((struct textblock *)textblock)->style;
		textblock->lpVtbl->Release(textblock);
	} else if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl != &button1_table) {
			button->lpVtbl->Release(button);
			return S_FALSE;
		}
		*out = ((struct button1_part *)button)->owner->style;
		button->lpVtbl->Release(button);
	} else {
		return S_FALSE;
	}
	if (*out)
		(*out)->lpVtbl->AddRef(*out);
	return S_OK;
}

/* The fixture-facing exports of the Template property (the button the only element class with control storage so far):
 * the same put the IControl part serves, so a fixture can drive clear/replace through GetProcAddress without declaring
 * the 41-slot IControl vtable. Other classes answer S_FALSE. */
__declspec(dllexport) HRESULT raven_xaml_element_put_template(IInspectable *object, IInspectable *template_object)
{
	button1 *button = NULL;
	if (!object)
		return E_POINTER;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) || !button)
		return S_FALSE;
	if (button->lpVtbl != &button1_table) {
		button->lpVtbl->Release(button);
		return S_FALSE;
	}
	const HRESULT result = button_put_template(((struct button1_part *)button)->owner, template_object);
	button->lpVtbl->Release(button);
	return result;
}

__declspec(dllexport) HRESULT raven_xaml_element_get_template(IInspectable *object, IInspectable **out)
{
	button1 *button = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!object)
		return S_FALSE;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) || !button)
		return S_FALSE;
	if (button->lpVtbl != &button1_table) {
		button->lpVtbl->Release(button);
		return S_FALSE;
	}
	struct button *self = ((struct button1_part *)button)->owner;
	if (self->template_value) {
		*out = self->template_value;
		(*out)->lpVtbl->AddRef(*out);
	}
	button->lpVtbl->Release(button);
	return S_OK;
}

/* The templated control's single visual child, what the render walk's raven_xaml_frame_render_child hook consults first:
 * the root of the applied ControlTemplate, so a templated control renders its template tree in place of its content slot
 * and the walk needs no template-aware step of its own. An engine ContentPresenter answers the templated parent's
 * Content here — the same hook the walk reads, so a presenter inside a template shows the control's logical content in
 * both the measure and the paint without a render-path change. A presenter with a stored ContentTemplate applies it on
 * this same hook: the answer becomes the content template's root and the content template's own presenters bind to the
 * resolved Content object (not the templated control) through the walk element_store_template runs — the content is
 * unknown at store time and can change, so the bind is lazy and re-runs per resolution, idempotent for unchanged
 * content. S_FALSE for an object that is neither an engine button nor an engine presenter; S_OK with a NULL out for a
 * button without a template, a presenter with no binding, or a content template whose content did not resolve. */
HRESULT __declspec(dllexport) raven_xaml_element_template_child(IInspectable *object, IInspectable **out)
{
	button1 *button = NULL;
	struct splitview_part *splitview = NULL;
	IInspectable *root = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!object)
		return S_FALSE;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object,
		&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, (void **)&splitview)) && splitview) {
		if (splitview->lpVtbl == &splitview_table && splitview->owner->shape == grid_shape_splitview &&
			splitview->owner->template_value &&
			raven_xaml_control_template_root(splitview->owner->template_value, &root) == S_OK && root)
			*out = root;
		IInspectable_Release((IInspectable *)splitview);
		return S_OK;
	}
	{
		struct content_presenter *presenter = presenter_from_object(object);
		if (presenter) {
			/* The non-owning back-pointer: NULL after a clear, so a retained presenter answers no content rather than
			 * a dangling one. */
			if (!presenter->templated_parent)
				return S_OK;
			__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl *content = NULL;
			IInspectable *content_value = NULL;
			if (SUCCEEDED(presenter->templated_parent->lpVtbl->QueryInterface(presenter->templated_parent,
				&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIContentControl, (void **)&content)) && content) {
				content->lpVtbl->get_Content(content, (uint64_t)(uintptr_t)&content_value);
				content->lpVtbl->Release(content);
			} else {
				/* WinUI's NavigationView template places a ContentPresenter under SplitView. SplitView exposes
				 * Content through ISplitView rather than IContentControl, so resolve that surface as well. */
				struct splitview_part *splitview = NULL;
				if (SUCCEEDED(presenter->templated_parent->lpVtbl->QueryInterface(presenter->templated_parent,
					&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, (void **)&splitview)) && splitview) {
					if (splitview->lpVtbl == &splitview_table && splitview->owner->shape == grid_shape_splitview) {
						content_value = splitview->owner->splitview_content;
						if (content_value)
							IInspectable_AddRef(content_value);
					}
					IInspectable_Release((IInspectable *)splitview);
				}
			}
			if (!content_value)
				return S_OK;
			if (presenter->content_template) {
				/* The content template: the Content must resolve to flow through the template — no content renders
				 * nothing, the real ContentTemplate answer. The content object the walk binds to must itself carry
				 * the content the inner presenters resolve: an element that is no ContentControl (a TextBlock, a
				 * Grid) or a non-element value (a string) leaves the inner presenters unbound — the walk stops at
				 * it — and they answer nothing rather than something invented. */
				IInspectable *template_root = NULL;
				if (raven_xaml_control_template_root(presenter->content_template, &template_root) == S_OK &&
					template_root) {
					presenter_bind_walk(template_root, content_value, 0, 0);
					*out = template_root;
				}
				content_value->lpVtbl->Release(content_value);
				return S_OK;
			}
			/* The content getter's AddRef is the answer's own reference. */
			*out = content_value;
			return S_OK;
		}
	}
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
		(void **)&button)) || !button)
		return S_FALSE;
	if (button->lpVtbl != &button1_table) {
		button->lpVtbl->Release(button);
		return S_FALSE;
	}
	struct button *self = ((struct button1_part *)button)->owner;
	if (self->template_value &&
		raven_xaml_control_template_root(self->template_value, &root) == S_OK && root)
		*out = root;
	button->lpVtbl->Release(button);
	return S_OK;
}

/* The information the rendering pass reads back from an element: what it is, the colour it fills, the size it was given and
 * how many visual children it has. */

HRESULT raven_xaml_element_render_info(IInspectable *object, enum element_render_kind *kind, COLORREF *color, BYTE *alpha,
	float *width, float *height, UINT32 *child_count)
{
	grid1 *grid = NULL;
	if (!kind || !color || !alpha || !width || !height || !child_count)
		return E_POINTER;
	*kind = element_render_none;
	*color = 0;
	*alpha = 0;
	*width = 0;
	*height = 0;
	*child_count = 0;
	if (!object)
		return S_OK;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			*kind = self->shape == grid_shape_rectangle ? element_render_rectangle :
				self->shape == grid_shape_image ? element_render_image : element_render_grid;
			*color = self->color;
			*alpha = self->alpha;
			*width = self->width > 0 ? self->width : (float)self->image_pixel_width;
			*height = self->height > 0 ? self->height : (float)self->image_pixel_height;
			*child_count = self->shape == grid_shape_splitview ?
				(self->template_value || self->splitview_content ? 1 : 0) :
				self->shape == grid_shape_border ? (self->border_child ? 1 : 0) :
				(self->children ? self->children->count : 0);
			/* A stored style contributed at put time: its setters landed in the fields above, so the pass reads the
			 * own state untouched, the way it reads every directly-set value. */
		}
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			*kind = self->shape == grid_shape_image ? element_render_image : element_render_panel;
			*color = self->color;
			*alpha = self->alpha;
			*width = self->width > 0 ? self->width : (float)self->image_pixel_width;
			*height = self->height > 0 ? self->height : (float)self->image_pixel_height;
			*child_count = self->shape == grid_shape_splitview ? (self->template_value || self->splitview_content ? 1 : 0) :
				self->shape == grid_shape_border ? (self->border_child ? 1 : 0) :
				(self->children ? self->children->count : 0);
		}
		panel->lpVtbl->Release(panel);
		return S_OK;
	}
	/* A button paints no chrome yet, but its size drives the rectangle the layout gives it and the hit test works from. */
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl == &button1_table) {
			struct button *self = ((struct button1_part *)button)->owner;
			const double requested_width = self->fw_width == self->fw_width ? self->fw_width : self->width;
			const double requested_height = self->fw_height == self->fw_height ? self->fw_height : self->height;
			double resolved_width = requested_width > 0.0 ? requested_width : self->fw_min_width;
		double resolved_height = requested_height > 0.0 ? requested_height : self->fw_min_height;
			if (resolved_width < self->fw_min_width) resolved_width = self->fw_min_width;
			if (resolved_height < self->fw_min_height) resolved_height = self->fw_min_height;
			if (resolved_width > self->fw_max_width) resolved_width = self->fw_max_width;
			if (resolved_height > self->fw_max_height) resolved_height = self->fw_max_height;
			*kind = element_render_button;
			*color = self->color;
			*alpha = self->alpha;
			*width = (float)resolved_width;
			*height = (float)resolved_height;
		}
		button->lpVtbl->Release(button);
	}
	return S_OK;
}

HRESULT raven_xaml_element_render_image(IInspectable *object, const BYTE **pixels, UINT32 *width, UINT32 *height,
	UINT32 *stride)
{
	grid1 *grid = NULL;
	panel1 *panel = NULL;
	struct grid *self = NULL;
	if (!object || !pixels || !width || !height || !stride)
		return E_POINTER;
	*pixels = NULL;
	*width = *height = *stride = 0;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table)
			self = ((struct grid1_part *)grid)->owner;
		grid->lpVtbl->Release(grid);
	}
	if (!self && SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table)
			self = ((struct panel_part *)panel)->owner;
		panel->lpVtbl->Release(panel);
	}
	if (self && self->shape == grid_shape_image && self->image_pixels) {
		*pixels = self->image_pixels;
		*width = self->image_pixel_width;
		*height = self->image_pixel_height;
		*stride = self->image_pixel_stride;
	}
	return *pixels ? S_OK : S_FALSE;
}

HRESULT raven_xaml_element_render_layout(IInspectable *object, struct raven_xaml_element_layout *layout)
{
	if (!layout) return E_POINTER;
	memset(layout, 0, sizeof *layout);
	layout->horizontal_alignment = layout->vertical_alignment = 3; /* Stretch */
	if (!object) return E_POINTER;
	grid1 *grid = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		struct grid *self = ((struct grid1_part *)grid)->owner;
		layout->horizontal_alignment = self->horizontal_alignment;
		layout->vertical_alignment = self->vertical_alignment;
		layout->orientation = self->orientation;
		layout->spacing = self->spacing;
		layout->margin_left = (float)self->margin.left; layout->margin_top = (float)self->margin.top;
		layout->margin_right = (float)self->margin.right; layout->margin_bottom = (float)self->margin.bottom;
		grid->lpVtbl->Release(grid); return S_OK;
	}
	/* StackPanel, Border and Image share the panel-backed element state with Grid, but their default interface is
	 * IPanel rather than IGrid. Read their FrameworkElement layout fields through that face too: otherwise a centered
	 * panel silently falls back to Stretch and its content is placed at the window origin. */
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel,
		(void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			layout->horizontal_alignment = self->horizontal_alignment;
			layout->vertical_alignment = self->vertical_alignment;
			layout->orientation = self->orientation;
			layout->spacing = self->spacing;
			layout->margin_left = (float)self->margin.left; layout->margin_top = (float)self->margin.top;
			layout->margin_right = (float)self->margin.right; layout->margin_bottom = (float)self->margin.bottom;
		}
		panel->lpVtbl->Release(panel);
		return S_OK;
	}
	textblock1 *textblock = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		struct textblock *self = (struct textblock *)textblock;
		layout->horizontal_alignment = self->horizontal_alignment; layout->vertical_alignment = self->vertical_alignment;
		layout->margin_left = (float)self->margin.left; layout->margin_top = (float)self->margin.top;
		layout->margin_right = (float)self->margin.right; layout->margin_bottom = (float)self->margin.bottom;
		textblock->lpVtbl->Release(textblock); return S_OK;
	}
	button1 *button = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		struct button *self = ((struct button1_part *)button)->owner;
		layout->horizontal_alignment = (UINT32)self->fw_horizontal_alignment;
		layout->vertical_alignment = (UINT32)self->fw_vertical_alignment;
		layout->margin_left = (float)self->fw_margin.left; layout->margin_top = (float)self->fw_margin.top;
		layout->margin_right = (float)self->fw_margin.right; layout->margin_bottom = (float)self->fw_margin.bottom;
		button->lpVtbl->Release(button); return S_OK;
	}
	return S_FALSE;
}

/* The text payload the rendering pass draws for a TextBlock: the text, the font size in DIPs and the foreground colour.
 * S_FALSE for every element that is not a TextBlock; a TextBlock without text reports a zero length and paints nothing.
 * The text stays owned by the element — the caller copies it synchronously, while the reference here is alive. */
HRESULT raven_xaml_element_render_text(IInspectable *object, const WCHAR **text, UINT32 *length, float *font_size,
	COLORREF *color, BYTE *alpha)
{
	textblock1 *textblock = NULL;
	if (!text || !length || !font_size || !color || !alpha)
		return E_POINTER;
	*text = NULL;
	*length = 0;
	*font_size = 0;
	*color = 0;
	*alpha = 0;
	if (!object)
		return S_FALSE;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) || !textblock)
		return S_FALSE;
	HRESULT result = S_FALSE;
	if (textblock->lpVtbl == &textblock_table) {
		struct textblock *self = (struct textblock *)textblock;
		if (self->inlines && self->inlines->count && self->inline_text_cache)
			*text = WindowsGetStringRawBuffer(self->inline_text_cache, length);
		else if (self->text)
			*text = WindowsGetStringRawBuffer(self->text, length);
		if (!*text)
			*length = 0;
		*font_size = self->font_size;
		*color = self->foreground;
		*alpha = self->foreground_alpha;
		/* A stored style contributed at put time: its setters landed in the fields above, so the pass reads the own
		 * state untouched. */
		result = S_OK;
	}
	textblock->lpVtbl->Release(textblock);
	return result;
}

/* The automation name the peers report for an element, the xaml_automation.h precedence: the stored Name first, a TextBlock
 * without one falls back to its Text, everything else to the runtime class name. An element of one of the classes here reads
 * its own storage and falls back to the class constant; any other IInspectable falls back to the runtime class name its
 * GetRuntimeClassName reports, so a peer of an element the engine grows later still answers a name. */
HRESULT raven_xaml_element_automation_name(IInspectable *element, HSTRING *out)
{
	textblock1 *textblock = NULL;
	grid1 *grid = NULL;
	button1 *button = NULL;
	HSTRING source = NULL;
	const WCHAR *fallback = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!element)
		return E_POINTER;
	if (SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock,
		(void **)&textblock)) && textblock) {
		if (textblock->lpVtbl == &textblock_table) {
			struct textblock *self = (struct textblock *)textblock;
			source = self->name ? self->name : self->text;
			fallback = self->ui.class_name;
		}
		textblock->lpVtbl->Release(textblock);
	}
	if (!source && !fallback &&
		SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid,
			(void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			source = self->name;
			fallback = self->ui.class_name;
		}
		grid->lpVtbl->Release(grid);
	}
	if (!source && !fallback &&
		SUCCEEDED(element->lpVtbl->QueryInterface(element, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton,
			(void **)&button)) && button) {
		if (button->lpVtbl == &button1_table) {
			struct button *self = ((struct button1_part *)button)->owner;
			source = self->name;
			fallback = self->ui.class_name;
		}
		button->lpVtbl->Release(button);
	}
	if (source)
		return WindowsDuplicateString(source, out);
	if (fallback)
		return WindowsCreateString(fallback, (UINT32)lstrlenW(fallback), out);
	/* An element of a class this file does not implement answers its own runtime class name. */
	if (element->lpVtbl->GetRuntimeClassName(element, out) == S_OK && *out)
		return S_OK;
	return *out ? S_OK : E_FAIL;
}

HRESULT raven_xaml_element_render_child(IInspectable *object, UINT32 index, IInspectable **out);

HRESULT raven_xaml_grid_render_child(IInspectable *object, UINT32 index, IInspectable **out)
{
	grid1 *grid = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) || !grid)
		return S_FALSE;
	if (grid->lpVtbl != &grid1_table) {
		grid->lpVtbl->Release(grid);
		return S_FALSE;
	}
	struct grid *self = ((struct grid1_part *)grid)->owner;
	if (self->shape == grid_shape_splitview) {
		if (index == 0 && self->template_value) {
			const HRESULT templated = raven_xaml_element_template_child(object, out);
			if (templated == S_OK && *out) {
				grid->lpVtbl->Release(grid);
				return S_OK;
			}
		}
		if (index == 0 && self->splitview_content) {
			*out = self->splitview_content;
			(*out)->lpVtbl->AddRef(*out);
		}
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	struct children_vector *children = self->children;
	if (!children || index >= children->count) {
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	*out = (IInspectable *)children->items[index];
	(*out)->lpVtbl->AddRef(*out);
	grid->lpVtbl->Release(grid);
	return S_OK;
}

/* SplitView is a Control, not a Panel or ContentControl. Its main visual child is stored on the ISplitView.Content
 * property, so the generic single-child render walk must ask this face directly or the dashboard stays blank. */
HRESULT raven_xaml_splitview_render_child(IInspectable *object, IInspectable **out)
{
	struct splitview_part *splitview = NULL;
	HRESULT template_result = S_FALSE;
	HRESULT root_result = S_FALSE;
	IInspectable *template_root = NULL;
	BOOL template_root_present = FALSE;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!object || FAILED(object->lpVtbl->QueryInterface(object,
		&IID___x_ABI_CWindows_CUI_CXaml_CControls_CISplitView, (void **)&splitview)) || !splitview)
		return S_FALSE;
	if (splitview->lpVtbl == &splitview_table && splitview->owner->shape == grid_shape_splitview) {
		if (splitview->owner->template_value) {
			root_result = raven_xaml_control_template_root(splitview->owner->template_value, &template_root);
			template_root_present = template_root != NULL;
			if (template_root)
				IInspectable_Release(template_root);
			template_result = raven_xaml_element_template_child(object, out);
		}
		if (template_result == S_OK && *out) {
			/* The NavigationView ControlTemplate is its visual tree; its ContentPresenter supplies
			 * the content through the templated-parent hook. */
		} else if (splitview->owner->splitview_content) {
			*out = splitview->owner->splitview_content;
			(*out)->lpVtbl->AddRef(*out);
		}
	}
	if (GetEnvironmentVariableA("RAVEN_TRACE_FRAME_CONTENT", NULL, 0)) {
		char note[192];
		wsprintfA(note, "SplitView render template=%d root=%d rootHr=0x%08lx content=%d child=%d childHr=0x%08lx\n",
			splitview->owner->template_value != NULL, template_root_present,
			(unsigned long)root_result, splitview->owner->splitview_content != NULL,
			*out != NULL, (unsigned long)template_result);
		trace_splitview_file("C:\\Windows\\Temp\\RavenSplitViewRender.txt", note);
	}
	IInspectable_Release((IInspectable *)splitview);
	return S_OK;
}

HRESULT raven_xaml_panel_render_child(IInspectable *object, UINT32 index, IInspectable **out)
{
	panel1 *panel = NULL;
	if (!out)
		return E_POINTER;
	*out = NULL;
	/* SplitView implements the panel face used by this renderer, but its main visual child lives in
	 * ISplitView.Content rather than the panel's Children collection. */
	if (index == 0) {
		const HRESULT splitview_result = raven_xaml_splitview_render_child(object, out);
		if (splitview_result == S_OK && *out)
			return S_OK;
	}
	if (FAILED(object->lpVtbl->QueryInterface(object,
		&IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) || !panel)
		return S_FALSE;
	if (panel->lpVtbl != &panel_table) {
		panel->lpVtbl->Release(panel);
		return S_FALSE;
	}
	struct grid *owner = ((struct panel_part *)panel)->owner;
	if (owner->shape == grid_shape_border) {
		if (index == 0 && owner->border_child) {
			*out = owner->border_child;
			(*out)->lpVtbl->AddRef(*out);
		}
		panel->lpVtbl->Release(panel);
		return S_OK;
	}
	struct children_vector *children = owner->children;
	if (children && index < children->count) {
		*out = (IInspectable *)children->items[index];
		(*out)->lpVtbl->AddRef(*out);
	}
	panel->lpVtbl->Release(panel);
	return S_OK;
}

/* The layout pass reads back what the grid lays its children into: the fixed lengths of its definitions and the attached
 * row/column of each child. */

static int definition_value(IInspectable *item, double *value, UINT32 *unit)
{
	row_definition1 *row = NULL;
	column_definition1 *column = NULL;
	if (SUCCEEDED(item->lpVtbl->QueryInterface(item, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIRowDefinition, (void **)&row)) && row) {
		if (row->lpVtbl == &row_definition_table) {
			struct row_definition *self = (struct row_definition *)row;
			*value = self->height;
			*unit = self->unit;
		}
		row->lpVtbl->Release(row);
		return 1;
	}
	if (SUCCEEDED(item->lpVtbl->QueryInterface(item, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIColumnDefinition, (void **)&column)) && column) {
		if (column->lpVtbl == &column_definition_table) {
			struct column_definition *self = (struct column_definition *)column;
			*value = self->width;
			*unit = self->unit;
		}
		column->lpVtbl->Release(column);
		return 1;
	}
	return 0;
}

static void tracks_of(struct children_vector *vector, struct raven_xaml_grid_track *tracks, UINT32 capacity, UINT32 *count)
{
	UINT32 filled = 0;
	if (!vector)
		return;
	for (UINT32 index = 0; index < vector->count && filled < capacity; ++index) {
		double value = 0;
		UINT32 unit = 0;
		if (definition_value((IInspectable *)vector->items[index], &value, &unit)) {
			tracks[filled].value = value;
			tracks[filled].unit = unit;
			++filled;
		}
	}
	*count = filled;
}

HRESULT raven_xaml_grid_render_rows(IInspectable *object, struct raven_xaml_grid_track *tracks, UINT32 capacity, UINT32 *count)
{
	grid1 *grid = NULL;
	if (!tracks || !count)
		return E_POINTER;
	*count = 0;
	if (!object)
		return E_POINTER;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) || !grid)
		return S_FALSE;
	if (grid->lpVtbl != &grid1_table) {
		grid->lpVtbl->Release(grid);
		return S_FALSE;
	}
	tracks_of(((struct grid1_part *)grid)->owner->rows, tracks, capacity, count);
	grid->lpVtbl->Release(grid);
	return S_OK;
}

HRESULT raven_xaml_grid_render_columns(IInspectable *object, struct raven_xaml_grid_track *tracks, UINT32 capacity, UINT32 *count)
{
	grid1 *grid = NULL;
	if (!tracks || !count)
		return E_POINTER;
	*count = 0;
	if (!object)
		return E_POINTER;
	if (FAILED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) || !grid)
		return S_FALSE;
	if (grid->lpVtbl != &grid1_table) {
		grid->lpVtbl->Release(grid);
		return S_FALSE;
	}
	tracks_of(((struct grid1_part *)grid)->owner->columns, tracks, capacity, count);
	grid->lpVtbl->Release(grid);
	return S_OK;
}

/* The attached cell and spans the layout pass reads back: the row and column the child was given (children without them land
 * at cell (0, 0)) plus the row and column spans. The span out-parameters are optional; the default is one track, and a stored
 * span below one reads back as one, so the pass never sees an empty span — a span of zero or negative occupies the child's own
 * track only, and the pass clamps a span reaching past the last track. */
HRESULT raven_xaml_element_render_slot(IInspectable *object, UINT32 *row, UINT32 *column, UINT32 *row_span, UINT32 *column_span)
{
	grid1 *grid = NULL;
	textblock1 *textblock = NULL;
	button1 *button = NULL;
	if (!row || !column)
		return E_POINTER;
	*row = 0;
	*column = 0;
	if (row_span)
		*row_span = 1;
	if (column_span)
		*column_span = 1;
	if (!object)
		return S_OK;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIGrid, (void **)&grid)) && grid) {
		if (grid->lpVtbl == &grid1_table) {
			struct grid *self = ((struct grid1_part *)grid)->owner;
			*row = self->row;
			*column = self->column;
			if (row_span)
				*row_span = self->row_span > 1 ? self->row_span : 1;
			if (column_span)
				*column_span = self->column_span > 1 ? self->column_span : 1;
		}
		grid->lpVtbl->Release(grid);
		return S_OK;
	}
	panel1 *panel = NULL;
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIPanel, (void **)&panel)) && panel) {
		if (panel->lpVtbl == &panel_table) {
			struct grid *self = ((struct panel_part *)panel)->owner;
			*row = self->row;
			*column = self->column;
			if (row_span) *row_span = self->row_span > 1 ? self->row_span : 1;
			if (column_span) *column_span = self->column_span > 1 ? self->column_span : 1;
		}
		panel->lpVtbl->Release(panel);
		return S_OK;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CITextBlock, (void **)&textblock)) && textblock) {
		if (textblock->lpVtbl == &textblock_table) {
			struct textblock *self = (struct textblock *)textblock;
			*row = self->row;
			*column = self->column;
			if (row_span)
				*row_span = self->row_span > 1 ? self->row_span : 1;
			if (column_span)
				*column_span = self->column_span > 1 ? self->column_span : 1;
		}
		textblock->lpVtbl->Release(textblock);
		return S_OK;
	}
	if (SUCCEEDED(object->lpVtbl->QueryInterface(object, &IID__x_ABI_CWindows_CUI_CXaml_CControls_CIButton, (void **)&button)) && button) {
		if (button->lpVtbl == &button1_table) {
			struct button *self = ((struct button1_part *)button)->owner;
			*row = self->row;
			*column = self->column;
			if (row_span)
				*row_span = self->row_span > 1 ? self->row_span : 1;
			if (column_span)
				*column_span = self->column_span > 1 ? self->column_span : 1;
		}
		button->lpVtbl->Release(button);
	}
	return S_OK;
}

/* Factories */

enum element_kind { element_grid, element_splitview, element_textblock, element_fonticon, element_flyout, element_menu_flyout, element_menu_flyout_separator, element_menu_flyout_subitem, element_items_repeater, element_menu_flyout_item, element_toggle_menu_flyout_item, element_autosuggestbox, element_listview, element_gridview, element_button, element_contentcontrol, element_run, element_hyperlink, element_combobox, element_row_definition, element_column_definition, element_panel,
	element_presenter, element_border, element_stackpanel, element_image, element_media_player, element_rectangle, element_ellipse, element_navigationview, element_navigationview_item_separator };

struct element_factory {
	const IActivationFactoryVtbl *lpVtbl;
	LONG refs;
	enum element_kind kind;
};

/* The IButtonFactory face's part: a standalone object the factory hands out (its own refcount, the factory's
 * lifetime stays independent). Defined after the element factories; the query forward-references it. */
struct button_factory_create_part;
static struct button_factory_create_part button_create_part;
struct menu_flyout_item_factory_part;
static struct menu_flyout_item_factory_part menu_flyout_item_create_part;
struct menu_flyout_separator_factory_part;
static struct menu_flyout_separator_factory_part menu_flyout_separator_create_part;
struct toggle_menu_flyout_item_factory_part;
static struct toggle_menu_flyout_item_factory_part toggle_menu_flyout_item_create_part;
struct content_control_factory_create_part;
static struct content_control_factory_create_part content_control_create_part;

/* Windows.UI.Xaml.Controls.IMenuFlyoutItemFactory, from the Windows Runtime metadata. */
DEFINE_GUID(IID_menu_flyout_item_factory, 0xc5aa39e2, 0x44f3, 0x455e, 0x9c, 0x5b, 0x62, 0xbb, 0x6a, 0xfc, 0xe3, 0xad);
DEFINE_GUID(IID_menu_flyout_separator_factory, 0xc159dcc8, 0xb437, 0x44e0, 0xb2, 0x4b, 0x57, 0x20, 0xae, 0xa1, 0xdb, 0xac);

static HRESULT WINAPI element_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	struct element_factory *self = (struct element_factory *)iface;
	if (self->kind == element_menu_flyout_separator && iid) {
		char line[192];
		wsprintfA(line, "raven-xaml: MenuFlyoutSeparator activation factory QueryInterface iid=%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x outnull=%u match=%u\n",
			(unsigned long)iid->Data1, (unsigned)iid->Data2, (unsigned)iid->Data3,
			iid->Data4[0], iid->Data4[1], iid->Data4[2], iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7],
			(unsigned)(out == NULL), (unsigned)equal_iid(iid, &IID_menu_flyout_separator_factory));
		raven_trace_note(line);
	}
	if (self->kind == element_menu_flyout_item && iid && equal_iid(iid, &IID_menu_flyout_item_factory))
		raven_trace_note("raven-xaml: MenuFlyoutItem factory QI IMenuFlyoutItemFactory\n");
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable) && !equal_iid(iid, &IID_IActivationFactory)) {
		/* The IButtonFactory face the .NET Native projection's `new Button()` drives: Windows serves its factory
		 * interface on the same factory object, so the refusal the projection fail-fasts on is served here. */
		if (self->kind == element_button && equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactory)) {
			InterlockedIncrement(&self->refs);
			*out = &button_create_part;
			return S_OK;
		}
		if (self->kind == element_contentcontrol && equal_iid(iid, &IID_IContentControlFactory)) {
			InterlockedIncrement(&self->refs);
			*out = &content_control_create_part;
			return S_OK;
		}
		if (self->kind == element_menu_flyout_item && equal_iid(iid, &IID_menu_flyout_item_factory)) {
			InterlockedIncrement(&self->refs);
			*out = &menu_flyout_item_create_part;
			return S_OK;
		}
		if (self->kind == element_toggle_menu_flyout_item && equal_iid(iid, &iid_toggle_menu_flyout_item_factory)) {
			InterlockedIncrement(&self->refs);
			*out = &toggle_menu_flyout_item_create_part;
			return S_OK;
		}
		if (self->kind == element_menu_flyout_separator && equal_iid(iid, &IID_menu_flyout_separator_factory)) {
			raven_trace_note("raven-xaml: MenuFlyoutSeparator factory QI IMenuFlyoutSeparatorFactory\n");
			InterlockedIncrement(&self->refs);
			*out = &menu_flyout_separator_create_part;
			return S_OK;
		}
		if (self->kind == element_media_player && equal_iid(iid, &iid_media_player_element_factory)) {
			*out = (void *)&media_player_element_factory;
			return S_OK;
		}
		return E_NOINTERFACE;
	}
	InterlockedIncrement(&self->refs);
	*out = iface;
	return S_OK;
}

static ULONG WINAPI element_factory_addref(IActivationFactory *iface)
{
	return (ULONG)InterlockedIncrement(&((struct element_factory *)iface)->refs);
}

static ULONG WINAPI element_factory_release(IActivationFactory *iface)
{
	return (ULONG)InterlockedDecrement(&((struct element_factory *)iface)->refs);
}

static HRESULT WINAPI element_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
	(void)iface;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI element_factory_name(IActivationFactory *iface, HSTRING *name)
{
	struct element_factory *self = (struct element_factory *)iface;
	const WCHAR *text = self->kind == element_grid ? grid_class :
		self->kind == element_splitview ? splitview_class :
		self->kind == element_navigationview ? navigation_view_class :
		self->kind == element_navigationview_item_separator ? navigation_view_item_separator_class :
		self->kind == element_textblock ? textblock_class :
		self->kind == element_fonticon ? fonticon_class :
		self->kind == element_flyout ? flyout_class :
		self->kind == element_menu_flyout ? menu_flyout_class :
		self->kind == element_menu_flyout_separator ? menu_flyout_separator_class :
		self->kind == element_menu_flyout_subitem ? menu_flyout_subitem_class :
		self->kind == element_items_repeater ? items_repeater_class :
		self->kind == element_menu_flyout_item ? menu_flyout_item_class :
		self->kind == element_toggle_menu_flyout_item ? toggle_menu_flyout_item_class :
		self->kind == element_autosuggestbox ? autosuggestbox_class :
		self->kind == element_listview ? listview_class :
		self->kind == element_gridview ? gridview_class :
		self->kind == element_button ? button_class :
		self->kind == element_contentcontrol ? content_control_class :
		self->kind == element_run ? run_class :
		self->kind == element_hyperlink ? hyperlink_class :
		self->kind == element_combobox ? combobox_class :
		self->kind == element_row_definition ? row_definition_class :
		self->kind == element_presenter ? presenter_class :
		self->kind == element_border ? border_class :
		self->kind == element_panel ? panel_class :
		self->kind == element_stackpanel ? stackpanel_class :
		self->kind == element_image ? image_class :
		self->kind == element_media_player ? media_player_element_class :
		self->kind == element_rectangle ? rectangle_class :
		self->kind == element_ellipse ? ellipse_class : column_definition_class;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(text, (UINT32)lstrlenW(text), name);
}

static HRESULT WINAPI element_factory_trust(IActivationFactory *iface, TrustLevel *level)
{
	(void)iface;
	return inspectable_trust(level);
}

static HRESULT WINAPI element_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	struct element_factory *self = (struct element_factory *)iface;
	if (self->kind == element_panel)
		raven_trace_note("raven-xaml: Panel factory ActivateInstance entered\n");
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (self->kind == element_run) {
		struct inline_run *run = create_inline_run();
		if (!run) return E_OUTOFMEMORY;
		*out = (IInspectable *)run;
	} else if (self->kind == element_hyperlink) {
		struct textblock *hyperlink = create_textblock();
		if (!hyperlink) return E_OUTOFMEMORY;
		hyperlink->hyperlink = TRUE;
		*out = (IInspectable *)hyperlink;
	} else if (self->kind == element_combobox) {
		struct textblock *combobox = create_textblock();
		if (!combobox) return E_OUTOFMEMORY;
		combobox->combobox = TRUE;
		*out = (IInspectable *)combobox;
	} else if (self->kind == element_grid) {
		struct grid *grid = create_grid();
		if (!grid)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)&grid->first;
	} else if (self->kind == element_splitview || self->kind == element_navigationview) {
		struct grid *splitview = create_grid_shape(grid_shape_splitview);
		if (!splitview) return E_OUTOFMEMORY;
		if (self->kind == element_navigationview) {
			raven_trace_note("raven-xaml: NavigationView.ActivateInstance\n");
			splitview->class_name = navigation_view_class;
			splitview->ui.class_name = navigation_view_class;
		}
		*out = (IInspectable *)&splitview->first;
	} else if (self->kind == element_navigationview_item_separator) {
		struct grid *separator = create_grid_shape(grid_shape_border);
		if (!separator) return E_OUTOFMEMORY;
		separator->class_name = navigation_view_item_separator_class;
		separator->ui.class_name = navigation_view_item_separator_class;
		*out = (IInspectable *)&separator->first;
	} else if (self->kind == element_textblock) {
		struct textblock *textblock = create_textblock();
		if (!textblock)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)textblock;
		/* The constructor's initial style: the engine's authored default for the class. */
		if (raven_style_default_attach(*out) != S_OK)
			return E_OUTOFMEMORY;
	} else if (self->kind == element_fonticon) {
		struct textblock *fonticon = create_textblock_named(fonticon_class);
		if (!fonticon) return E_OUTOFMEMORY;
		*out = (IInspectable *)fonticon;
		if (raven_style_default_attach(*out) != S_OK)
			return E_OUTOFMEMORY;
	} else if (self->kind == element_flyout) {
		struct textblock *flyout = create_textblock_named(flyout_class);
		if (!flyout) return E_OUTOFMEMORY;
		*out = (IInspectable *)flyout;
	} else if (self->kind == element_menu_flyout) {
		struct textblock *flyout = create_textblock_named(menu_flyout_class);
		if (!flyout) return E_OUTOFMEMORY;
		*out = (IInspectable *)flyout;
	} else if (self->kind == element_menu_flyout_separator) {
		raven_trace_note("raven-xaml: MenuFlyoutSeparator activation factory ActivateInstance\n");
		struct textblock *separator = create_textblock_named(menu_flyout_separator_class);
		if (!separator) return E_OUTOFMEMORY;
		/* MenuFlyoutSeparator projects through IMenuFlyoutSeparator, not the
		 * backing TextBlock's ITextBlock face. The managed projection uses the
		 * default interface when it materializes the runtime class. */
		separator->menu_flyout_item_base.lpVtbl = &menu_flyout_item_base_table;
		separator->menu_flyout_item_base.owner = separator;
		*out = (IInspectable *)&separator->menu_flyout_item_base;
	} else if (self->kind == element_menu_flyout_subitem) {
		struct textblock *subitem = create_textblock_named(menu_flyout_subitem_class);
		if (!subitem) return E_OUTOFMEMORY;
		*out = (IInspectable *)&subitem->menu_flyout_subitem;
	} else if (self->kind == element_items_repeater) {
		struct grid *repeater = create_grid_shape(grid_shape_items_repeater);
		if (!repeater) return E_OUTOFMEMORY;
		*out = (IInspectable *)&repeater->first;
	} else if (self->kind == element_menu_flyout_item) {
		struct textblock *item = create_textblock_named(menu_flyout_item_class);
		if (!item) return E_OUTOFMEMORY;
		/* MenuFlyoutItem's default WinRT interface is IMenuFlyoutItem. Returning the
		 * backing TextBlock face makes .NET Native project the instance with the wrong
		 * default interface even though QueryInterface can later find the menu-item face. */
		*out = (IInspectable *)&item->menu_flyout_item;
	} else if (self->kind == element_toggle_menu_flyout_item) {
		struct textblock *item = create_textblock_named(toggle_menu_flyout_item_class);
		if (!item) return E_OUTOFMEMORY;
		item->toggle_menu_flyout_item.lpVtbl = (const IInspectableVtbl *)&toggle_menu_flyout_item_table;
		item->toggle_menu_flyout_item.owner = item;
		*out = (IInspectable *)&item->toggle_menu_flyout_item;
	} else if (self->kind == element_autosuggestbox) {
		struct textblock *box = create_textblock_named(autosuggestbox_class);
		if (!box) return E_OUTOFMEMORY;
		*out = (IInspectable *)box;
	} else if (self->kind == element_listview) {
		struct grid *list = create_grid_shape(grid_shape_listview);
		if (!list) return E_OUTOFMEMORY;
		*out = (IInspectable *)&list->first;
	} else if (self->kind == element_gridview) {
		struct grid *gridview = create_grid_shape(grid_shape_gridview);
		if (!gridview) return E_OUTOFMEMORY;
		*out = (IInspectable *)&gridview->first;
	} else if (self->kind == element_button) {
		struct button *button = create_button();
		if (!button)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)&button->first;
		if (raven_style_default_attach(*out) != S_OK)
			return E_OUTOFMEMORY;
	} else if (self->kind == element_contentcontrol) {
		struct button *control = create_button();
		if (!control)
			return E_OUTOFMEMORY;
		control->ui.class_name = content_control_class;
		*out = (IInspectable *)&control->first;
		if (raven_style_default_attach(*out) != S_OK)
			return E_OUTOFMEMORY;
	} else if (self->kind == element_row_definition) {
		struct row_definition *definition = create_row_definition();
		if (!definition)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)definition;
	} else if (self->kind == element_presenter) {
		struct content_presenter *presenter = create_content_presenter();
		if (!presenter)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)presenter;
	} else if (self->kind == element_media_player) {
		struct grid *element = create_grid_shape(grid_shape_media_player);
		if (!element) return E_OUTOFMEMORY;
		*out = (IInspectable *)&element->media_player;
	} else if (self->kind == element_border || self->kind == element_panel || self->kind == element_stackpanel || self->kind == element_image ||
		self->kind == element_rectangle || self->kind == element_ellipse) {
		/* The shape elements the compiled control XBFs declare build over the grid's machinery (children, the
		 * scalar sizes, the attached slots); they answer the Panel/UIElement faces and name themselves their
		 * own class — only the IGrid face stays the grid's, which the Rectangle answers too so the attached
		 * row it is given stores and the layout pass reads it back. */
		struct grid *shape = create_grid_shape(self->kind == element_border ? grid_shape_border :
			self->kind == element_panel ? grid_shape_panel :
			self->kind == element_stackpanel ? grid_shape_stackpanel :
			self->kind == element_image ? grid_shape_image :
			self->kind == element_ellipse ? grid_shape_ellipse : grid_shape_rectangle);
		if (!shape)
			return E_OUTOFMEMORY;
		/* Panel's projected default interface is IPanel. Returning the shared IGrid face here makes
		 * .NET Native reject Shapr's Panel-derived IndentPanel constructor with an invalid cast. */
		*out = self->kind == element_panel ? (IInspectable *)&shape->panel : (IInspectable *)&shape->first;
		if (self->kind == element_panel)
			raven_trace_note("raven-xaml: Panel factory returned IPanel face\n");
		if (self->kind == element_rectangle)
			raven_trace_note("raven-xaml: Rectangle activated\n");
	} else {
		struct column_definition *definition = create_column_definition();
		if (!definition)
			return E_OUTOFMEMORY;
		*out = (IInspectable *)definition;
	}
	return S_OK;
}

static const IActivationFactoryVtbl element_factory_table = {
	.QueryInterface = element_factory_query,
	.AddRef = element_factory_addref,
	.Release = element_factory_release,
	.GetIids = element_factory_iids,
	.GetRuntimeClassName = element_factory_name,
	.GetTrustLevel = element_factory_trust,
	.ActivateInstance = element_factory_activate,
};

static struct element_factory grid_factory = {&element_factory_table, 1, element_grid};
static struct element_factory splitview_factory = {&element_factory_table, 1, element_splitview};
static struct element_factory navigationview_factory = {&element_factory_table, 1, element_navigationview};
static struct element_factory navigationview_item_separator_factory = {&element_factory_table, 1, element_navigationview_item_separator};
static struct element_factory textblock_factory = {&element_factory_table, 1, element_textblock};
static struct element_factory fonticon_factory = {&element_factory_table, 1, element_fonticon};
static struct element_factory flyout_factory = {&element_factory_table, 1, element_flyout};
static struct element_factory menu_flyout_factory = {&element_factory_table, 1, element_menu_flyout};
static struct element_factory menu_flyout_separator_factory = {&element_factory_table, 1, element_menu_flyout_separator};
static struct element_factory menu_flyout_subitem_factory = {&element_factory_table, 1, element_menu_flyout_subitem};
static struct element_factory items_repeater_factory = {&element_factory_table, 1, element_items_repeater};
static struct element_factory menu_flyout_item_factory = {&element_factory_table, 1, element_menu_flyout_item};
static struct element_factory toggle_menu_flyout_item_factory = {&element_factory_table, 1, element_toggle_menu_flyout_item};
static struct element_factory autosuggestbox_factory = {&element_factory_table, 1, element_autosuggestbox};
static struct element_factory listview_factory = {&element_factory_table, 1, element_listview};
static struct element_factory gridview_factory = {&element_factory_table, 1, element_gridview};
static struct element_factory button_factory = {&element_factory_table, 1, element_button};
static struct element_factory content_control_factory = {&element_factory_table, 1, element_contentcontrol};
static struct element_factory run_factory = {&element_factory_table, 1, element_run};
static struct element_factory hyperlink_factory = {&element_factory_table, 1, element_hyperlink};
static struct element_factory combobox_factory = {&element_factory_table, 1, element_combobox};

/* The IButtonFactory.CreateInstance the projection constructor drives: the same creation ActivateInstance performs
 * (the element's engine default style included). The base controls compose over an outer the button object cannot
 * aggregate yet, so a non-null outer answers E_NOINTERFACE honestly rather than dropping the composed identity. */
struct button_factory_create_part {
	const button_factory_create_vtbl *lpVtbl;
	LONG refs;
};

static HRESULT WINAPI button_create_query(button_factory_create_i *This, REFIID iid, void **out)
{
	struct button_factory_create_part *self = (struct button_factory_create_part *)This;
	if (!out)
		return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CControls_CIButtonFactory) && !equal_iid(iid, &IID_IUnknown) &&
		!equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = This;
	return S_OK;
}

static ULONG WINAPI button_create_addref(button_factory_create_i *This)
{
	struct button_factory_create_part *self = (struct button_factory_create_part *)This;
	return (ULONG)InterlockedIncrement(&self->refs);
}

static ULONG WINAPI button_create_release(button_factory_create_i *This)
{
	struct button_factory_create_part *self = (struct button_factory_create_part *)This;
	return (ULONG)InterlockedDecrement(&self->refs);
}

static HRESULT WINAPI button_create_iids(button_factory_create_i *This, ULONG *count, IID **iids)
{
	(void)This;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI button_create_name(button_factory_create_i *This, HSTRING *name)
{
	(void)This;
	if (!name)
		return E_POINTER;
	return WindowsCreateString(button_class, (UINT32)lstrlenW(button_class), name);
}

static HRESULT WINAPI button_create_trust(button_factory_create_i *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

static HRESULT WINAPI button_create_instance(button_factory_create_i *This, uint64_t outer, uint64_t inner, uint64_t instance)
{
	struct button *button;
	(void)This;
	if (!instance || (outer && !inner))
		return E_POINTER;
	*(void **)(uintptr_t)instance = NULL;
	if (inner)
		*(void **)(uintptr_t)inner = NULL;
	if (outer)
		return E_NOINTERFACE;
	if (!(button = create_button()))
		return E_OUTOFMEMORY;
	*(void **)(uintptr_t)instance = &button->first;
	if (raven_style_default_attach(*(IInspectable **)(uintptr_t)instance) != S_OK)
		return E_OUTOFMEMORY;
	return S_OK;
}

static const button_factory_create_vtbl button_create_vtbl = {
	.QueryInterface = button_create_query,
	.AddRef = button_create_addref,
	.Release = button_create_release,
	.GetIids = button_create_iids,
	.GetRuntimeClassName = button_create_name,
	.GetTrustLevel = button_create_trust,
	.CreateInstance = button_create_instance,
};

static struct button_factory_create_part button_create_part = {&button_create_vtbl, 1};

/* ContentControl shares the engine's content-control storage with Button but has its own composable factory IID and
 * runtime class name, as required by the .NET Native `new ContentControl()` path. */
struct content_control_factory_create_part {
	const content_control_factory_create_vtbl *lpVtbl;
	LONG refs;
};

static HRESULT WINAPI content_control_create_query(content_control_factory_create_i *This, REFIID iid, void **out)
{
	struct content_control_factory_create_part *self = (struct content_control_factory_create_part *)This;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_IContentControlFactory) && !equal_iid(iid, &IID_IUnknown) && !equal_iid(iid, &IID_IInspectable))
		return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = This;
	return S_OK;
}
static ULONG WINAPI content_control_create_addref(content_control_factory_create_i *This)
{ return (ULONG)InterlockedIncrement(&((struct content_control_factory_create_part *)This)->refs); }
static ULONG WINAPI content_control_create_release(content_control_factory_create_i *This)
{ return (ULONG)InterlockedDecrement(&((struct content_control_factory_create_part *)This)->refs); }
static HRESULT WINAPI content_control_create_iids(content_control_factory_create_i *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI content_control_create_name(content_control_factory_create_i *This, HSTRING *name)
{ (void)This; return name ? WindowsCreateString(content_control_class, ARRAYSIZE(content_control_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI content_control_create_trust(content_control_factory_create_i *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI content_control_create_instance(content_control_factory_create_i *This, uint64_t outer, uint64_t inner,
	uint64_t instance)
{
	struct button *control;
	(void)This;
	if (!instance || (outer && !inner)) return E_POINTER;
	*(void **)(uintptr_t)instance = NULL;
	if (inner) *(void **)(uintptr_t)inner = NULL;
	if (outer) return E_NOINTERFACE;
	if (!(control = create_button())) return E_OUTOFMEMORY;
	control->ui.class_name = content_control_class;
	*(void **)(uintptr_t)instance = &control->content;
	if (raven_style_default_attach((IInspectable *)&control->first) != S_OK)
		return E_OUTOFMEMORY;
	return S_OK;
}
static const content_control_factory_create_vtbl content_control_create_vtbl = {
	.QueryInterface = content_control_create_query,
	.AddRef = content_control_create_addref,
	.Release = content_control_create_release,
	.GetIids = content_control_create_iids,
	.GetRuntimeClassName = content_control_create_name,
	.GetTrustLevel = content_control_create_trust,
	.CreateInstance = content_control_create_instance,
};
static struct content_control_factory_create_part content_control_create_part = {&content_control_create_vtbl, 1};

static struct element_factory row_definition_factory = {&element_factory_table, 1, element_row_definition};
static struct element_factory column_definition_factory = {&element_factory_table, 1, element_column_definition};
static struct element_factory panel_factory = {&element_factory_table, 1, element_panel};
static struct element_factory presenter_factory = {&element_factory_table, 1, element_presenter};
static struct element_factory border_factory = {&element_factory_table, 1, element_border};
static struct element_factory stackpanel_factory = {&element_factory_table, 1, element_stackpanel};
static struct element_factory image_factory = {&element_factory_table, 1, element_image};
static struct element_factory media_player_factory = {&element_factory_table, 1, element_media_player};
static struct element_factory rectangle_factory = {&element_factory_table, 1, element_rectangle};
static struct element_factory ellipse_factory = {&element_factory_table, 1, element_ellipse};

/* The generated projection asks the activation factory for IMenuFlyoutItemFactory and then invokes
 * CreateInstance(baseInterface, innerInterface, instance). The dashboard leaves these menu entries inert, so
 * the created object only needs the existing lightweight MenuFlyoutItem element surface. */
typedef struct menu_flyout_item_factory_i menu_flyout_item_factory_i;
typedef struct menu_flyout_item_factory_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(menu_flyout_item_factory_i *This, REFIID iid, void **out);
	ULONG (STDMETHODCALLTYPE *AddRef)(menu_flyout_item_factory_i *This);
	ULONG (STDMETHODCALLTYPE *Release)(menu_flyout_item_factory_i *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(menu_flyout_item_factory_i *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(menu_flyout_item_factory_i *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(menu_flyout_item_factory_i *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(menu_flyout_item_factory_i *This, uint64_t base_interface,
		uint64_t inner_interface, uint64_t instance);
} menu_flyout_item_factory_vtbl;
struct menu_flyout_item_factory_i { const menu_flyout_item_factory_vtbl *lpVtbl; };
struct menu_flyout_item_factory_part {
	const menu_flyout_item_factory_vtbl *lpVtbl;
	LONG refs;
};

static HRESULT WINAPI menu_flyout_item_create_query(menu_flyout_item_factory_i *This, REFIID iid, void **out)
{
	struct menu_flyout_item_factory_part *self = (struct menu_flyout_item_factory_part *)This;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_menu_flyout_item_factory) && !equal_iid(iid, &IID_IUnknown) &&
		!equal_iid(iid, &IID_IInspectable)) return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = This;
	return S_OK;
}

static ULONG WINAPI menu_flyout_item_create_addref(menu_flyout_item_factory_i *This)
{
	return (ULONG)InterlockedIncrement(&((struct menu_flyout_item_factory_part *)This)->refs);
}

static ULONG WINAPI menu_flyout_item_create_release(menu_flyout_item_factory_i *This)
{
	return (ULONG)InterlockedDecrement(&((struct menu_flyout_item_factory_part *)This)->refs);
}

static HRESULT WINAPI menu_flyout_item_create_iids(menu_flyout_item_factory_i *This, ULONG *count, IID **iids)
{
	(void)This;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI menu_flyout_item_create_name(menu_flyout_item_factory_i *This, HSTRING *name)
{
	(void)This;
	if (!name) return E_POINTER;
	return WindowsCreateString(menu_flyout_item_class, (UINT32)lstrlenW(menu_flyout_item_class), name);
}

static HRESULT WINAPI menu_flyout_item_create_trust(menu_flyout_item_factory_i *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

static HRESULT WINAPI menu_flyout_item_create_instance(menu_flyout_item_factory_i *This, uint64_t base_interface,
	uint64_t inner_interface, uint64_t instance)
{
	struct textblock *item;
	(void)This;
	{
		char line[160];
		wsprintfA(line, "raven-xaml: MenuFlyoutItem CreateInstance base=%p inner=%p instance=%p\n",
			(void *)(uintptr_t)base_interface, (void *)(uintptr_t)inner_interface, (void *)(uintptr_t)instance);
		raven_trace_note(line);
	}
	if (!instance || (base_interface && !inner_interface)) return E_POINTER;
	*(IInspectable **)(uintptr_t)instance = NULL;
	if (inner_interface) *(IInspectable **)(uintptr_t)inner_interface = NULL;
	if (base_interface) {
		raven_trace_note("raven-xaml: MenuFlyoutItem CreateInstance base composition refused\n");
		return E_NOINTERFACE;
	}
	item = create_textblock_named(menu_flyout_item_class);
	if (!item) return E_OUTOFMEMORY;
	*(IInspectable **)(uintptr_t)instance = (IInspectable *)&item->menu_flyout_item;
	raven_trace_note("raven-xaml: MenuFlyoutItem CreateInstance S_OK\n");
	return S_OK;
}

static const menu_flyout_item_factory_vtbl menu_flyout_item_create_vtbl = {
	.QueryInterface = menu_flyout_item_create_query,
	.AddRef = menu_flyout_item_create_addref,
	.Release = menu_flyout_item_create_release,
	.GetIids = menu_flyout_item_create_iids,
	.GetRuntimeClassName = menu_flyout_item_create_name,
	.GetTrustLevel = menu_flyout_item_create_trust,
	.CreateInstance = menu_flyout_item_create_instance,
};

static struct menu_flyout_item_factory_part menu_flyout_item_create_part = {&menu_flyout_item_create_vtbl, 1};

typedef struct toggle_menu_flyout_item_factory_i toggle_menu_flyout_item_factory_i;
typedef struct toggle_menu_flyout_item_factory_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(toggle_menu_flyout_item_factory_i *, REFIID, void **);
	ULONG (STDMETHODCALLTYPE *AddRef)(toggle_menu_flyout_item_factory_i *);
	ULONG (STDMETHODCALLTYPE *Release)(toggle_menu_flyout_item_factory_i *);
	HRESULT (STDMETHODCALLTYPE *GetIids)(toggle_menu_flyout_item_factory_i *, ULONG *, IID **);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(toggle_menu_flyout_item_factory_i *, HSTRING *);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(toggle_menu_flyout_item_factory_i *, TrustLevel *);
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(toggle_menu_flyout_item_factory_i *, uint64_t, uint64_t, uint64_t);
} toggle_menu_flyout_item_factory_vtbl;
struct toggle_menu_flyout_item_factory_i { const toggle_menu_flyout_item_factory_vtbl *lpVtbl; };
struct toggle_menu_flyout_item_factory_part { const toggle_menu_flyout_item_factory_vtbl *lpVtbl; LONG refs; };

static HRESULT WINAPI toggle_menu_flyout_item_create_query(toggle_menu_flyout_item_factory_i *This, REFIID iid, void **out)
{
	struct toggle_menu_flyout_item_factory_part *self = (struct toggle_menu_flyout_item_factory_part *)This;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &iid_toggle_menu_flyout_item_factory) && !equal_iid(iid, &IID_IUnknown) &&
		!equal_iid(iid, &IID_IInspectable)) return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = This;
	return S_OK;
}
static ULONG WINAPI toggle_menu_flyout_item_create_addref(toggle_menu_flyout_item_factory_i *This)
{ return (ULONG)InterlockedIncrement(&((struct toggle_menu_flyout_item_factory_part *)This)->refs); }
static ULONG WINAPI toggle_menu_flyout_item_create_release(toggle_menu_flyout_item_factory_i *This)
{ return (ULONG)InterlockedDecrement(&((struct toggle_menu_flyout_item_factory_part *)This)->refs); }
static HRESULT WINAPI toggle_menu_flyout_item_create_iids(toggle_menu_flyout_item_factory_i *This, ULONG *count, IID **iids)
{ (void)This; return inspectable_iids(count, iids); }
static HRESULT WINAPI toggle_menu_flyout_item_create_name(toggle_menu_flyout_item_factory_i *This, HSTRING *name)
{
	(void)This;
	if (!name) return E_POINTER;
	return WindowsCreateString(toggle_menu_flyout_item_class, (UINT32)lstrlenW(toggle_menu_flyout_item_class), name);
}
static HRESULT WINAPI toggle_menu_flyout_item_create_trust(toggle_menu_flyout_item_factory_i *This, TrustLevel *level)
{ (void)This; return inspectable_trust(level); }
static HRESULT WINAPI toggle_menu_flyout_item_create_instance(toggle_menu_flyout_item_factory_i *This,
	uint64_t base_interface, uint64_t inner_interface, uint64_t instance)
{
	struct textblock *item;
	(void)This;
	if (!instance || (base_interface && !inner_interface)) return E_POINTER;
	*(IInspectable **)(uintptr_t)instance = NULL;
	if (inner_interface) *(IInspectable **)(uintptr_t)inner_interface = NULL;
	if (base_interface) return E_NOINTERFACE;
	item = create_textblock_named(toggle_menu_flyout_item_class);
	if (!item) return E_OUTOFMEMORY;
	item->toggle_menu_flyout_item.lpVtbl = (const IInspectableVtbl *)&toggle_menu_flyout_item_table;
	item->toggle_menu_flyout_item.owner = item;
	*(IInspectable **)(uintptr_t)instance = (IInspectable *)&item->toggle_menu_flyout_item;
	return S_OK;
}
static const toggle_menu_flyout_item_factory_vtbl toggle_menu_flyout_item_create_vtbl = {
	toggle_menu_flyout_item_create_query, toggle_menu_flyout_item_create_addref,
	toggle_menu_flyout_item_create_release, toggle_menu_flyout_item_create_iids,
	toggle_menu_flyout_item_create_name, toggle_menu_flyout_item_create_trust,
	toggle_menu_flyout_item_create_instance,
};
static struct toggle_menu_flyout_item_factory_part toggle_menu_flyout_item_create_part = {
	&toggle_menu_flyout_item_create_vtbl, 1
};

/* MenuFlyoutSeparator is composable in WinRT metadata and its generated projection asks
 * the activation factory for IMenuFlyoutSeparatorFactory before calling CreateInstance. */
typedef struct menu_flyout_separator_factory_i menu_flyout_separator_factory_i;
typedef struct menu_flyout_separator_factory_vtbl {
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(menu_flyout_separator_factory_i *This, REFIID iid, void **out);
	ULONG (STDMETHODCALLTYPE *AddRef)(menu_flyout_separator_factory_i *This);
	ULONG (STDMETHODCALLTYPE *Release)(menu_flyout_separator_factory_i *This);
	HRESULT (STDMETHODCALLTYPE *GetIids)(menu_flyout_separator_factory_i *This, ULONG *count, IID **iids);
	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(menu_flyout_separator_factory_i *This, HSTRING *name);
	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(menu_flyout_separator_factory_i *This, TrustLevel *level);
	HRESULT (STDMETHODCALLTYPE *CreateInstance)(menu_flyout_separator_factory_i *This, uint64_t base_interface,
		uint64_t inner_interface, uint64_t instance);
} menu_flyout_separator_factory_vtbl;
struct menu_flyout_separator_factory_i { const menu_flyout_separator_factory_vtbl *lpVtbl; };
struct menu_flyout_separator_factory_part {
	const menu_flyout_separator_factory_vtbl *lpVtbl;
	LONG refs;
};

static HRESULT WINAPI menu_flyout_separator_create_query(menu_flyout_separator_factory_i *This, REFIID iid, void **out)
{
	struct menu_flyout_separator_factory_part *self = (struct menu_flyout_separator_factory_part *)This;
	if (!out) return E_POINTER;
	*out = NULL;
	if (!equal_iid(iid, &IID_menu_flyout_separator_factory) && !equal_iid(iid, &IID_IUnknown) &&
		!equal_iid(iid, &IID_IInspectable)) return E_NOINTERFACE;
	InterlockedIncrement(&self->refs);
	*out = This;
	return S_OK;
}

static ULONG WINAPI menu_flyout_separator_create_addref(menu_flyout_separator_factory_i *This)
{
	return (ULONG)InterlockedIncrement(&((struct menu_flyout_separator_factory_part *)This)->refs);
}

static ULONG WINAPI menu_flyout_separator_create_release(menu_flyout_separator_factory_i *This)
{
	return (ULONG)InterlockedDecrement(&((struct menu_flyout_separator_factory_part *)This)->refs);
}

static HRESULT WINAPI menu_flyout_separator_create_iids(menu_flyout_separator_factory_i *This, ULONG *count, IID **iids)
{
	(void)This;
	return inspectable_iids(count, iids);
}

static HRESULT WINAPI menu_flyout_separator_create_name(menu_flyout_separator_factory_i *This, HSTRING *name)
{
	(void)This;
	if (!name) return E_POINTER;
	return WindowsCreateString(menu_flyout_separator_class, (UINT32)lstrlenW(menu_flyout_separator_class), name);
}

static HRESULT WINAPI menu_flyout_separator_create_trust(menu_flyout_separator_factory_i *This, TrustLevel *level)
{
	(void)This;
	return inspectable_trust(level);
}

static HRESULT WINAPI menu_flyout_separator_create_instance(menu_flyout_separator_factory_i *This, uint64_t base_interface,
	uint64_t inner_interface, uint64_t instance)
{
	struct textblock *separator;
	(void)This;
	{
		char line[192];
		wsprintfA(line, "raven-xaml: MenuFlyoutSeparator CreateInstance base=%p inner=%p instance=%p\n",
			(void *)(uintptr_t)base_interface, (void *)(uintptr_t)inner_interface, (void *)(uintptr_t)instance);
		raven_trace_note(line);
	}
	if (!instance || (base_interface && !inner_interface)) return E_POINTER;
	*(IInspectable **)(uintptr_t)instance = NULL;
	if (inner_interface) *(IInspectable **)(uintptr_t)inner_interface = NULL;
	if (base_interface) {
		raven_trace_note("raven-xaml: MenuFlyoutSeparator CreateInstance base composition refused\n");
		return E_NOINTERFACE;
	}
	separator = create_textblock_named(menu_flyout_separator_class);
	if (!separator) return E_OUTOFMEMORY;
	separator->menu_flyout_item_base.lpVtbl = &menu_flyout_item_base_table;
	separator->menu_flyout_item_base.owner = separator;
	*(IInspectable **)(uintptr_t)instance = (IInspectable *)&separator->menu_flyout_item_base;
	raven_trace_note("raven-xaml: MenuFlyoutSeparator CreateInstance S_OK\n");
	return S_OK;
}

static const menu_flyout_separator_factory_vtbl menu_flyout_separator_create_vtbl = {
	.QueryInterface = menu_flyout_separator_create_query,
	.AddRef = menu_flyout_separator_create_addref,
	.Release = menu_flyout_separator_create_release,
	.GetIids = menu_flyout_separator_create_iids,
	.GetRuntimeClassName = menu_flyout_separator_create_name,
	.GetTrustLevel = menu_flyout_separator_create_trust,
	.CreateInstance = menu_flyout_separator_create_instance,
};

static struct menu_flyout_separator_factory_part menu_flyout_separator_create_part = {
	&menu_flyout_separator_create_vtbl, 1
};

/* UIElement statics expose stable RoutedEvent identities, in metadata slot order. */
DEFINE_GUID(IID_ui_statics, 0x58d3573b, 0xf52c, 0x45be, 0x98, 0x8b, 0xa5, 0x86, 0x95, 0x64, 0x87, 0x3c);
DEFINE_GUID(IID_routed_event, 0xa6b25818, 0x43c1, 0x4c70, 0x86, 0x5c, 0x7b, 0xdd, 0x5a, 0x32, 0xe3, 0x27);
static HRESULT WINAPI routed_event_query(IInspectable *iface, REFIID iid, void **out)
{
 if (!out) return E_POINTER;
 *out = NULL;
 if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IInspectable) && !IsEqualIID(iid, &IID_IAgileObject) && !IsEqualIID(iid, &IID_routed_event)) return E_NOINTERFACE;
 *out = iface; return S_OK;
}
static ULONG WINAPI routed_event_addref(IInspectable *iface) { (void)iface; return 2; }
static ULONG WINAPI routed_event_release(IInspectable *iface) { (void)iface; return 1; }
static HRESULT WINAPI routed_event_iids(IInspectable *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI routed_event_name(IInspectable *iface, HSTRING *name)
{ static const WCHAR text[] = L"Windows.UI.Xaml.RoutedEvent"; (void)iface; return name ? WindowsCreateString(text, ARRAYSIZE(text)-1, name) : E_POINTER; }
static HRESULT WINAPI routed_event_trust(IInspectable *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static const IInspectableVtbl routed_event_table = {routed_event_query, routed_event_addref, routed_event_release, routed_event_iids, routed_event_name, routed_event_trust};
static IInspectable routed_events[23] = {
{(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table}, {(IInspectableVtbl *)&routed_event_table} };
static int routed_pointer_kind(IInspectable *event)
{
 if (event == &routed_events[0]) return RAVEN_ELEMENT_KEY_DOWN;
 if (event == &routed_events[1]) return RAVEN_ELEMENT_KEY_UP;
 if (event == &routed_events[2]) return RAVEN_ELEMENT_POINTER_ENTERED;
 if (event == &routed_events[3]) return RAVEN_ELEMENT_POINTER_PRESSED;
 if (event == &routed_events[4]) return RAVEN_ELEMENT_POINTER_MOVED;
 if (event == &routed_events[5]) return RAVEN_ELEMENT_POINTER_RELEASED;
 if (event == &routed_events[6]) return RAVEN_ELEMENT_POINTER_EXITED;
 if (event == &routed_events[7]) return RAVEN_ELEMENT_POINTER_CAPTURE_LOST;
 if (event == &routed_events[9]) return RAVEN_ELEMENT_POINTER_WHEEL;
 if (event == &routed_events[10]) return RAVEN_ELEMENT_TAPPED;
 return -1;
}
static HRESULT routed_get(unsigned index, IInspectable **out)
{ if (!out) return E_POINTER; *out = &routed_events[index]; return S_OK; }
static HRESULT WINAPI routed_get_0(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(0, out); }
static HRESULT WINAPI routed_get_1(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(1, out); }
static HRESULT WINAPI routed_get_2(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(2, out); }
static HRESULT WINAPI routed_get_3(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(3, out); }
static HRESULT WINAPI routed_get_4(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(4, out); }
static HRESULT WINAPI routed_get_5(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(5, out); }
static HRESULT WINAPI routed_get_6(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(6, out); }
static HRESULT WINAPI routed_get_7(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(7, out); }
static HRESULT WINAPI routed_get_8(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(8, out); }
static HRESULT WINAPI routed_get_9(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(9, out); }
static HRESULT WINAPI routed_get_10(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(10, out); }
static HRESULT WINAPI routed_get_11(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(11, out); }
static HRESULT WINAPI routed_get_12(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(12, out); }
static HRESULT WINAPI routed_get_13(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(13, out); }
static HRESULT WINAPI routed_get_14(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(14, out); }
static HRESULT WINAPI routed_get_15(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(15, out); }
static HRESULT WINAPI routed_get_16(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(16, out); }
static HRESULT WINAPI routed_get_17(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(17, out); }
static HRESULT WINAPI routed_get_18(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(18, out); }
static HRESULT WINAPI routed_get_19(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(19, out); }
static HRESULT WINAPI routed_get_20(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(20, out); }
static HRESULT WINAPI routed_get_21(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(21, out); }
static HRESULT WINAPI routed_get_22(IInspectable *iface, IInspectable **out) { (void)iface; return routed_get(22, out); }
/* shortcut: dependency-property statics require real UIElement property registrations. */
static HRESULT WINAPI ui_property_unimplemented(IInspectable *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
struct ui_statics_table { IInspectableVtbl base; void *slots[40]; };
static IActivationFactory ui_activation;
static IInspectable ui_statics;
static HRESULT WINAPI ui_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
 (void)iface; if (!out) return E_POINTER; *out = NULL;
 if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IInspectable) || IsEqualIID(iid, &IID_IAgileObject) || IsEqualIID(iid, &IID_IActivationFactory)) *out = &ui_activation;
 else if (IsEqualIID(iid, &IID_ui_statics)) *out = &ui_statics;
 else return E_NOINTERFACE;
 return S_OK;
}
static ULONG WINAPI ui_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI ui_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI ui_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids) { (void)iface; return inspectable_iids(count, iids); }
static HRESULT WINAPI ui_factory_name(IActivationFactory *iface, HSTRING *out)
{ static const WCHAR text[] = L"Windows.UI.Xaml.UIElement"; (void)iface; return out ? WindowsCreateString(text, ARRAYSIZE(text)-1, out) : E_POINTER; }
static HRESULT WINAPI ui_factory_trust(IActivationFactory *iface, TrustLevel *level) { (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI ui_factory_activate(IActivationFactory *iface, IInspectable **out)
{ (void)iface; if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl ui_activation_table = {ui_factory_query,ui_factory_addref,ui_factory_release,ui_factory_iids,ui_factory_name,ui_factory_trust,ui_factory_activate};
static const struct ui_statics_table ui_statics_vtbl = {
 {(void *)ui_factory_query,(void *)ui_factory_addref,(void *)ui_factory_release,(void *)ui_factory_iids,(void *)ui_factory_name,(void *)ui_factory_trust},
 {(void *)routed_get_0, (void *)routed_get_1, (void *)routed_get_2, (void *)routed_get_3, (void *)routed_get_4, (void *)routed_get_5, (void *)routed_get_6, (void *)routed_get_7, (void *)routed_get_8, (void *)routed_get_9, (void *)routed_get_10, (void *)routed_get_11, (void *)routed_get_12, (void *)routed_get_13, (void *)routed_get_14, (void *)routed_get_15, (void *)routed_get_16, (void *)routed_get_17, (void *)routed_get_18, (void *)routed_get_19, (void *)routed_get_20, (void *)routed_get_21, (void *)routed_get_22, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented, (void *)ui_property_unimplemented }
};
static IActivationFactory ui_activation = {(IActivationFactoryVtbl *)&ui_activation_table};
static IInspectable ui_statics = {(IInspectableVtbl *)&ui_statics_vtbl};

/* ThemeShadow appears in the dashboard's compiled item templates. It is not rendered by the software surface,
 * but its real default interface and composable factory keep the XAML activation/type projection intact. */
static const IID iid_theme_shadow = {0x3eccad09, 0x7985, 0x5f39, {0x8b,0x62,0x6c,0x10,0x69,0x6d,0xca,0x6f}};
static const IID iid_shadow = {0x6813a583, 0xf3b4, 0x5fcf, {0x86,0x94,0x2c,0xd0,0xae,0xfc,0x2f,0xad}};
static const IID iid_dependency_object = {0x5c526665, 0xf60e, 0x4912, {0xaf,0x59,0x5f,0xe0,0x68,0x0f,0x08,0x9d}};
static const IID iid_theme_shadow_factory = {0x2e71465d, 0x0f67, 0x590e, {0x83,0x1b,0x7e,0x5e,0x2a,0x32,0xb7,0x78}};
static const WCHAR theme_shadow_class[] = L"Windows.UI.Xaml.Media.ThemeShadow";
struct theme_shadow {
	IInspectable iface;
	LONG refs;
	struct children_vector *receivers;
	struct raven_weak_source weak;
	struct raven_tracker_part tracker;
	struct { const void *lpVtbl; struct theme_shadow *owner; } dependency;
};
struct theme_shadow_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *get_Receivers)(IInspectable *, IInspectable **); };
struct theme_shadow_dependency_vtbl {
	IInspectableVtbl inspectable;
	HRESULT (WINAPI *GetValue)(IInspectable *, IInspectable *, IInspectable **);
	HRESULT (WINAPI *SetValue)(IInspectable *, IInspectable *, IInspectable *);
	HRESULT (WINAPI *ClearValue)(IInspectable *, IInspectable *);
	HRESULT (WINAPI *ReadLocalValue)(IInspectable *, IInspectable *, IInspectable **);
	HRESULT (WINAPI *GetAnimationBaseValue)(IInspectable *, IInspectable *, IInspectable **);
	HRESULT (WINAPI *get_Dispatcher)(IInspectable *, __x_ABI_CWindows_CUI_CCore_CICoreDispatcher **);
};
struct theme_shadow_factory_part { const void *lpVtbl; };
struct theme_shadow_factory_vtbl { IInspectableVtbl inspectable; HRESULT (WINAPI *CreateInstance)(IInspectable *, IInspectable *, IInspectable **, IInspectable **); };
struct theme_shadow_factory { IActivationFactory activation; struct theme_shadow_factory_part composable; };
static const struct theme_shadow_vtbl theme_shadow_table;
static const struct theme_shadow_factory factory_theme_shadow;

static HRESULT WINAPI theme_shadow_query(IInspectable *iface, REFIID iid, void **out);
static HRESULT WINAPI theme_shadow_query_owner(void *owner, REFIID iid, void **out)
{ return theme_shadow_query((IInspectable *)owner, iid, out); }

static HRESULT WINAPI theme_shadow_query(IInspectable *iface, REFIID iid, void **out)
{
	struct theme_shadow *self = (struct theme_shadow *)iface;
	char message[128];
	wsprintfA(message, "raven-xaml: ThemeShadow.QueryInterface %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x ",
		(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
		iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
	    equal_iid(iid, &IID_IAgileObject) || equal_iid(iid, &iid_shadow) ||
	    equal_iid(iid, &iid_theme_shadow)) {
		lstrcatA(message, "S_OK\n"); raven_trace_note(message);
		*out = iface;
		InterlockedIncrement(&self->refs);
		return S_OK;
	}
	if (equal_iid(iid, &iid_dependency_object)) {
		lstrcatA(message, "S_OK IDependencyObject\n"); raven_trace_note(message);
		*out = &self->dependency;
		InterlockedIncrement(&self->refs);
		return S_OK;
	}
	if (equal_iid(iid, &IID_IWeakReferenceSource)) {
		lstrcatA(message, "S_OK IWeakReferenceSource\n"); raven_trace_note(message);
		*out = &self->weak;
		InterlockedIncrement(&self->refs);
		return S_OK;
	}
	if (equal_iid(iid, &IID___x_ABI_CWindows_CUI_CXaml_CHosting_CIReferenceTracker)) {
		lstrcatA(message, "S_OK IReferenceTracker\n"); raven_trace_note(message);
		*out = &self->tracker;
		InterlockedIncrement(&self->refs);
		return S_OK;
	}
	lstrcatA(message, "E_NOINTERFACE\n"); raven_trace_note(message);
	return E_NOINTERFACE;
}
static ULONG WINAPI theme_shadow_addref(IInspectable *iface)
{ return (ULONG)InterlockedIncrement(&((struct theme_shadow *)iface)->refs); }
static ULONG WINAPI theme_shadow_release(IInspectable *iface)
{
	struct theme_shadow *self = (struct theme_shadow *)iface;
	LONG refs = InterlockedDecrement(&self->refs);
	if (!refs) {
		raven_weak_source_disconnect(&self->weak);
		if (self->receivers) vector_release(self->receivers);
		FREE(self);
		InterlockedDecrement(&raven_xaml_objects);
	}
	return (ULONG)refs;
}
static HRESULT WINAPI theme_shadow_iids(IInspectable *iface, ULONG *count, IID **iids)
{
	(void)iface;
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(3 * sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = iid_theme_shadow;
	(*iids)[1] = iid_shadow;
	(*iids)[2] = iid_dependency_object;
	*count = 3;
	return S_OK;
}
static HRESULT WINAPI theme_shadow_name(IInspectable *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(theme_shadow_class, ARRAYSIZE(theme_shadow_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI theme_shadow_trust(IInspectable *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI theme_shadow_get_receivers(IInspectable *iface, IInspectable **out)
{
	(void)iface;
	raven_trace_note("raven-xaml: ThemeShadow.get_Receivers\n");
	if (!out) return E_POINTER;
	if (!((struct theme_shadow *)iface)->receivers) { *out = NULL; return E_UNEXPECTED; }
	vector_addref(((struct theme_shadow *)iface)->receivers);
	*out = (IInspectable *)((struct theme_shadow *)iface)->receivers;
	return S_OK;
}

static struct theme_shadow *theme_shadow_dependency_owner(IInspectable *iface)
{ return ((typeof(((struct theme_shadow *)0)->dependency) *)iface)->owner; }
static HRESULT WINAPI theme_shadow_dependency_query(IInspectable *iface, REFIID iid, void **out)
{ return theme_shadow_query(&theme_shadow_dependency_owner(iface)->iface, iid, out); }
static ULONG WINAPI theme_shadow_dependency_addref(IInspectable *iface)
{ return (ULONG)InterlockedIncrement(&theme_shadow_dependency_owner(iface)->refs); }
static ULONG WINAPI theme_shadow_dependency_release(IInspectable *iface)
{ return theme_shadow_release(&theme_shadow_dependency_owner(iface)->iface); }
static HRESULT WINAPI theme_shadow_dependency_iids(IInspectable *iface, ULONG *count, IID **iids)
{ return theme_shadow_iids(&theme_shadow_dependency_owner(iface)->iface, count, iids); }
static HRESULT WINAPI theme_shadow_dependency_name(IInspectable *iface, HSTRING *name)
{ return theme_shadow_name(&theme_shadow_dependency_owner(iface)->iface, name); }
static HRESULT WINAPI theme_shadow_dependency_trust(IInspectable *iface, TrustLevel *level)
{ return theme_shadow_trust(&theme_shadow_dependency_owner(iface)->iface, level); }
static HRESULT WINAPI theme_shadow_dependency_get_value(IInspectable *iface, IInspectable *property, IInspectable **out)
{ (void)iface; (void)property; return raven_xaml_dependency_unset_value(out); }
static HRESULT WINAPI theme_shadow_dependency_set_value(IInspectable *iface, IInspectable *property, IInspectable *value)
{ (void)iface; (void)property; (void)value; return S_OK; }
static HRESULT WINAPI theme_shadow_dependency_clear_value(IInspectable *iface, IInspectable *property)
{ (void)iface; (void)property; return S_OK; }
static HRESULT WINAPI theme_shadow_dependency_read_local(IInspectable *iface, IInspectable *property, IInspectable **out)
{ (void)iface; (void)property; return raven_xaml_dependency_unset_value(out); }
static HRESULT WINAPI theme_shadow_dependency_animation_base(IInspectable *iface, IInspectable *property, IInspectable **out)
{ return theme_shadow_dependency_get_value(iface, property, out); }
static HRESULT WINAPI theme_shadow_dependency_dispatcher(IInspectable *iface, __x_ABI_CWindows_CUI_CCore_CICoreDispatcher **out)
{
	__x_ABI_CWindows_CUI_CCore_CICoreWindow *core = NULL;
	HRESULT hr;
	(void)iface;
	if (!out) return E_POINTER;
	*out = NULL;
	hr = raven_current_window(&core);
	if (SUCCEEDED(hr) && core) { hr = core->lpVtbl->get_Dispatcher(core, out); core->lpVtbl->Release(core); }
	return hr;
}
static const struct theme_shadow_dependency_vtbl theme_shadow_dependency_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))theme_shadow_dependency_query,
	  (ULONG (WINAPI *)(IInspectable *))theme_shadow_dependency_addref,
	  (ULONG (WINAPI *)(IInspectable *))theme_shadow_dependency_release,
	  theme_shadow_dependency_iids, theme_shadow_dependency_name, theme_shadow_dependency_trust },
	theme_shadow_dependency_get_value, theme_shadow_dependency_set_value, theme_shadow_dependency_clear_value,
	theme_shadow_dependency_read_local, theme_shadow_dependency_animation_base, theme_shadow_dependency_dispatcher
};
static const struct theme_shadow_vtbl theme_shadow_table = {
	{ theme_shadow_query, theme_shadow_addref, theme_shadow_release, theme_shadow_iids, theme_shadow_name, theme_shadow_trust },
	theme_shadow_get_receivers
};
static HRESULT theme_shadow_create(IInspectable **out)
{
	struct theme_shadow *self;
	if (!out) return E_POINTER;
	*out = NULL;
	self = ALLOC(sizeof *self);
	if (!self) return E_OUTOFMEMORY;
	self->receivers = create_children(&IID___FIVector_1_UIElement, theme_shadow_receivers_class, FALSE);
	if (!self->receivers) { FREE(self); return E_OUTOFMEMORY; }
	self->iface.lpVtbl = (const IInspectableVtbl *)&theme_shadow_table;
	self->refs = 1;
	self->dependency.lpVtbl = &theme_shadow_dependency_table;
	self->dependency.owner = self;
	raven_weak_source_init(&self->weak, self, &self->refs, theme_shadow_query_owner);
	raven_tracker_part_init(&self->tracker, self, &self->refs, theme_shadow_query_owner);
	InterlockedIncrement(&raven_xaml_objects);
	*out = &self->iface;
	return S_OK;
}
static HRESULT WINAPI theme_shadow_factory_query(IActivationFactory *iface, REFIID iid, void **out)
{
	char message[192];
	(void)iface;
	wsprintfA(message, "raven-xaml: ThemeShadow.FactoryQueryInterface %08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x ",
		(unsigned long)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2],
		iid->Data4[3], iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
	if (!out) return E_POINTER;
	*out = NULL;
	if (equal_iid(iid, &IID_IUnknown) || equal_iid(iid, &IID_IInspectable) ||
	    equal_iid(iid, &IID_IAgileObject) || equal_iid(iid, &IID_IActivationFactory))
		*out = (void *)&factory_theme_shadow.activation;
	else if (equal_iid(iid, &iid_theme_shadow_factory))
		*out = (void *)&factory_theme_shadow.composable;
	else { lstrcatA(message, "E_NOINTERFACE\n"); raven_trace_note(message); return E_NOINTERFACE; }
	wsprintfA(message + lstrlenA(message), "S_OK out=%p vtbl=%p\n", *out, *(void **)*out);
	raven_trace_note(message);
	return S_OK;
}
static ULONG WINAPI theme_shadow_factory_addref(IActivationFactory *iface) { (void)iface; return 2; }
static ULONG WINAPI theme_shadow_factory_release(IActivationFactory *iface) { (void)iface; return 1; }
static HRESULT WINAPI theme_shadow_factory_iids(IActivationFactory *iface, ULONG *count, IID **iids)
{
	(void)iface;
	raven_trace_note("raven-xaml: ThemeShadow.FactoryGetIids\n");
	if (!count || !iids) return E_POINTER;
	*iids = CoTaskMemAlloc(2 * sizeof **iids);
	if (!*iids) { *count = 0; return E_OUTOFMEMORY; }
	(*iids)[0] = IID_IActivationFactory;
	(*iids)[1] = iid_theme_shadow_factory;
	*count = 2;
	return S_OK;
}
static HRESULT WINAPI theme_shadow_factory_name(IActivationFactory *iface, HSTRING *name)
{ (void)iface; return name ? WindowsCreateString(theme_shadow_class, ARRAYSIZE(theme_shadow_class) - 1, name) : E_POINTER; }
static HRESULT WINAPI theme_shadow_factory_trust(IActivationFactory *iface, TrustLevel *level)
{ (void)iface; return inspectable_trust(level); }
static HRESULT WINAPI theme_shadow_factory_activate(IActivationFactory *iface, IInspectable **out)
{
	(void)iface;
	raven_trace_note("raven-xaml: ThemeShadow.ActivateInstance\n");
	return theme_shadow_create(out);
}
static HRESULT WINAPI theme_shadow_factory_create(IInspectable *iface, IInspectable *base, IInspectable **inner, IInspectable **out)
{
	HRESULT hr;
	(void)iface;
	raven_trace_note("raven-xaml: ThemeShadow.CreateInstance\n");
	if (!out) return E_POINTER;
	*out = NULL;
	if (inner) *inner = NULL;
	if (base) return E_NOINTERFACE;
	hr = theme_shadow_create(out);
	if (SUCCEEDED(hr) && inner) { IInspectable_AddRef(*out); *inner = *out; }
	return hr;
}
static const IActivationFactoryVtbl theme_shadow_activation_table = {
	theme_shadow_factory_query, theme_shadow_factory_addref, theme_shadow_factory_release,
	theme_shadow_factory_iids, theme_shadow_factory_name, theme_shadow_factory_trust, theme_shadow_factory_activate
};
static const struct theme_shadow_factory_vtbl theme_shadow_composable_table = {
	{ (HRESULT (WINAPI *)(IInspectable *, REFIID, void **))theme_shadow_factory_query,
	  (ULONG (WINAPI *)(IInspectable *))theme_shadow_factory_addref,
	  (ULONG (WINAPI *)(IInspectable *))theme_shadow_factory_release,
	  (HRESULT (WINAPI *)(IInspectable *, ULONG *, IID **))theme_shadow_factory_iids,
	  (HRESULT (WINAPI *)(IInspectable *, HSTRING *))theme_shadow_factory_name,
	  (HRESULT (WINAPI *)(IInspectable *, TrustLevel *))theme_shadow_factory_trust },
	theme_shadow_factory_create
};
static const struct theme_shadow_factory factory_theme_shadow = {
	{ &theme_shadow_activation_table }, { (const void *)&theme_shadow_composable_table }
};

HRESULT raven_xaml_elements_factory(HSTRING name, IActivationFactory **out)
{
	UINT32 length = 0;
	const WCHAR *text;
	struct element_factory *factory;
	if (!out)
		return E_POINTER;
	*out = NULL;
	text = WindowsGetStringRawBuffer(name, &length);
	if (same_text(text, length, theme_shadow_class)) {
		raven_trace_note("raven-xaml: ThemeShadow factory selected\n");
		*out = (IActivationFactory *)&factory_theme_shadow.activation;
		return S_OK;
	}
	if (same_text(text, length, media_source_class)) {
		*out = (IActivationFactory *)&media_source_factory.activation;
		return S_OK;
	}
	/* ContentControl is a concrete base control used by Shapr's managed dashboard code. The engine's Button
	 * implementation already supplies the full IContentControl surface and content storage, so use that object
	 * for activation until a distinct base-control element is needed. */
	if (same_text(text, length, content_control_class)) {
		*out = (IActivationFactory *)&content_control_factory;
		return S_OK;
	}
	/* Shapr's dashboard XBF uses WinUI's NavigationView as its shell control. The local renderer
	 * models the same pane/content layout with SplitView, while preserving the WinUI runtime class
	 * identity expected by the compiled page. */
	if (same_text(text, length, L"Microsoft.UI.Xaml.Controls.NavigationView")) {
		raven_trace_note("raven-xaml: NavigationView activation factory selected\n");
		*out = (IActivationFactory *)&navigationview_factory;
		return S_OK;
	}
	if (same_text(text, length, navigation_view_item_separator_class)) {
		*out = (IActivationFactory *)&navigationview_item_separator_factory;
		return S_OK;
	}
	if (same_text(text, length, L"Windows.UI.Xaml.UIElement")) { *out = &ui_activation; return S_OK; }
	if (same_text(text, length, grid_class))
		factory = &grid_factory;
	else if (same_text(text, length, splitview_class))
		factory = &splitview_factory;
	else if (same_text(text, length, textblock_class))
		factory = &textblock_factory;
	else if (same_text(text, length, fonticon_class))
		factory = &fonticon_factory;
	else if (same_text(text, length, flyout_class))
		factory = &flyout_factory;
	else if (same_text(text, length, menu_flyout_class))
		factory = &menu_flyout_factory;
	else if (same_text(text, length, menu_flyout_separator_class))
	{
		raven_trace_note("raven-xaml: MenuFlyoutSeparator activation factory selected\n");
		factory = &menu_flyout_separator_factory;
	}
	else if (same_text(text, length, menu_flyout_subitem_class))
		factory = &menu_flyout_subitem_factory;
	else if (same_text(text, length, items_repeater_class))
		factory = &items_repeater_factory;
	else if (same_text(text, length, menu_flyout_item_class)) {
		raven_trace_note("raven-xaml: MenuFlyoutItem activation factory selected\n");
		factory = &menu_flyout_item_factory;
	} else if (same_text(text, length, toggle_menu_flyout_item_class)) {
		raven_trace_note("raven-xaml: ToggleMenuFlyoutItem activation factory selected\n");
		factory = &toggle_menu_flyout_item_factory;
	} else if (same_text(text, length, autosuggestbox_class))
		factory = &autosuggestbox_factory;
	else if (same_text(text, length, listview_class))
		factory = &listview_factory;
	else if (same_text(text, length, gridview_class))
		factory = &gridview_factory;
	else if (same_text(text, length, button_class))
		factory = &button_factory;
	else if (same_text(text, length, run_class))
		factory = &run_factory;
	else if (same_text(text, length, hyperlink_class))
		factory = &hyperlink_factory;
	else if (same_text(text, length, combobox_class))
		factory = &combobox_factory;
	else if (same_text(text, length, row_definition_class))
		factory = &row_definition_factory;
	else if (same_text(text, length, column_definition_class))
		factory = &column_definition_factory;
	else if (same_text(text, length, presenter_class))
		factory = &presenter_factory;
	else if (same_text(text, length, border_class))
		factory = &border_factory;
	else if (same_text(text, length, stackpanel_class))
		factory = &stackpanel_factory;
	else if (same_text(text, length, panel_class))
		factory = &panel_factory;
	else if (same_text(text, length, image_class))
		factory = &image_factory;
	else if (same_text(text, length, media_player_element_class))
		factory = &media_player_factory;
	else if (same_text(text, length, rectangle_class))
		factory = &rectangle_factory;
	else if (same_text(text, length, ellipse_class))
		factory = &ellipse_factory;
	else
		return CLASS_E_CLASSNOTAVAILABLE;
	InterlockedIncrement(&factory->refs);
	*out = (IActivationFactory *)factory;
	return S_OK;
}

/* The engine-internal seam the fixtures reach the presenter through (dllexport+GetProcAddress, the pattern every
 * engine-internal entry follows): the runtime catalog does not list the class, so activation goes through here or
 * through the loader's known-class path. */
HRESULT __declspec(dllexport) raven_xaml_content_presenter_factory(IActivationFactory **out)
{
	if (!out)
		return E_POINTER;
	*out = (IActivationFactory *)&presenter_factory;
	InterlockedIncrement(&presenter_factory.refs);
	return S_OK;
}
