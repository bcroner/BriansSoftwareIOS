// SPDX-License-Identifier: AGPL-3.0-or-later
// The C header for plugin authors must match what the host really uses.
#include "bsapp.h"
namespace c{using D=BsAppDescriptor;using H=BsAppHostContext;using U=BsAppUiApi;}
#include "foundationclean/plugin_loader.hpp"
#include <cstddef>

namespace f = foundationclean;

static_assert(sizeof(c::D)==sizeof(f::BsAppDescriptor) &&
              sizeof(c::H)==sizeof(f::BsAppHostContext) &&
              sizeof(c::U)==sizeof(f::BsAppUiApi) &&
              offsetof(c::D,on_render)==offsetof(f::BsAppDescriptor,on_render) &&
              offsetof(c::H,ui)==offsetof(f::BsAppHostContext,ui));
