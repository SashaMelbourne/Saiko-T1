#pragma once
#include "notification_material.generated.h"
#include "material_lease.h"
namespace SaikoNotificationMaterial {
using Binding=SaikoMaterialLease::Binding;
template<class Key> using LeaseBook=SaikoMaterialLease::LeaseBook<Key,expiryMs,minimumIntervalMs,
    ownerMax,globalMax,ownerRequestsPerSecond,trackedOwnersMax>;
}
