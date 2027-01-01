// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "modal_material.generated.h"
#include "material_lease.h"
namespace SaikoModalMaterial {
using Binding=SaikoMaterialLease::Binding;
// New interaction/geometry epochs can supersede an earlier one immediately.
template<class Key> using LeaseBook=SaikoMaterialLease::LeaseBook<Key,expiryMs,minimumIntervalMs,
    ownerMax,globalMax,ownerRequestsPerSecond,trackedOwnersMax,true>;
}
