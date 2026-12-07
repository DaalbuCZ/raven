/* Generated from Windows.Foundation.UniversalApiContract.winmd (SHA-256 957d641fc4aa3d1f261594d06d8f192ec80e5d334cb34620e41a0bc324be454d) by scripts/generate-xaml-header.py. Do not edit. */
#pragma once

#include <windows.h>
#include <inspectable.h>
#include <winstring.h>
#include <stdint.h>

typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker;
typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePickerVtbl {
	BEGIN_INTERFACE
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, REFIID riid, void **object);

	ULONG (STDMETHODCALLTYPE *AddRef)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This);

	ULONG (STDMETHODCALLTYPE *Release)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This);

	HRESULT (STDMETHODCALLTYPE *GetIids)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, ULONG *count, IID **iids);

	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, HSTRING *name);

	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, TrustLevel *level);

	HRESULT (STDMETHODCALLTYPE *get_SettingsIdentifier)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_SettingsIdentifier)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_SuggestedStartLocation)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_SuggestedStartLocation)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_CommitButtonText)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_CommitButtonText)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_FileTypeChoices)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_DefaultFileExtension)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_DefaultFileExtension)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_SuggestedSaveFile)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_SuggestedSaveFile)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *get_SuggestedFileName)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_SuggestedFileName)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *PickSaveFileAsync)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker *This, uint64_t a1);
	END_INTERFACE
} __x_ABI_CWindows_CStorage_CPickers_CIFileSavePickerVtbl;

interface __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker {
	CONST_VTBL __x_ABI_CWindows_CStorage_CPickers_CIFileSavePickerVtbl *lpVtbl;
};

DEFINE_GUID(IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker, 0x3286ffcb, 0x617f, 0x4cc5, 0xaf, 0x6a, 0xb3, 0xfd, 0xf2, 0x9a, 0xd1, 0x45);
typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2;
typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2Vtbl {
	BEGIN_INTERFACE
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This, REFIID riid, void **object);

	ULONG (STDMETHODCALLTYPE *AddRef)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This);

	ULONG (STDMETHODCALLTYPE *Release)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This);

	HRESULT (STDMETHODCALLTYPE *GetIids)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This, ULONG *count, IID **iids);

	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This, HSTRING *name);

	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This, TrustLevel *level);

	HRESULT (STDMETHODCALLTYPE *get_ContinuationData)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *PickSaveFileAndContinue)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 *This);
	END_INTERFACE
} __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2Vtbl;

interface __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2 {
	CONST_VTBL __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2Vtbl *lpVtbl;
};

DEFINE_GUID(IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker2, 0x0ec313a2, 0xd24b, 0x449a, 0x81, 0x97, 0xe8, 0x91, 0x04, 0xfd, 0x42, 0xcc);
typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3;
typedef struct __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3Vtbl {
	BEGIN_INTERFACE
	HRESULT (STDMETHODCALLTYPE *QueryInterface)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, REFIID riid, void **object);

	ULONG (STDMETHODCALLTYPE *AddRef)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This);

	ULONG (STDMETHODCALLTYPE *Release)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This);

	HRESULT (STDMETHODCALLTYPE *GetIids)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, ULONG *count, IID **iids);

	HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, HSTRING *name);

	HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, TrustLevel *level);

	HRESULT (STDMETHODCALLTYPE *get_EnterpriseId)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, uint64_t a1);
	HRESULT (STDMETHODCALLTYPE *put_EnterpriseId)(__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 *This, uint64_t a1);
	END_INTERFACE
} __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3Vtbl;

interface __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3 {
	CONST_VTBL __x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3Vtbl *lpVtbl;
};

DEFINE_GUID(IID__x_ABI_CWindows_CStorage_CPickers_CIFileSavePicker3, 0x698aec69, 0xba3c, 0x4e51, 0xbd, 0x90, 0x4a, 0xbc, 0xbb, 0xf4, 0xcf, 0xaf);
