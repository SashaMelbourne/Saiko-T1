#pragma once
#include "focus_material.generated.h"
#include "material_lease.h"
namespace SaikoFocusMaterial {
using Binding=SaikoMaterialLease::Binding;
template<class Key> using LeaseBook=SaikoMaterialLease::LeaseBook<Key,expiryMs,minimumIntervalMs,
    ownerMax,globalMax,ownerRequestsPerSecond,trackedOwnersMax,true>;
}
