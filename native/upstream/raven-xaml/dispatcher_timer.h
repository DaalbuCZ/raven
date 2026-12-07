/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Mirko Brombin
 * See LICENSES/MIT.txt.
 */
#ifndef RAVEN_XAML_DISPATCHER_TIMER_H
#define RAVEN_XAML_DISPATCHER_TIMER_H
#include <windows.h>
#include <activation.h>
#include <winstring.h>
HRESULT raven_dispatcher_timer_factory(HSTRING name, IActivationFactory **out);
#endif
