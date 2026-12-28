#include "core/radiometa/StationOwner.h"

#include "core/mode/ModeService.h"
#include "core/radiometa/StationList.h"

namespace lmp::core::radiometa {

bool isForRadiometa(const Track& track, const mode::ModeService& mode)
{
    if (!mode.radiometaOffered()) {
        return false;
    }
    return isRadiometaStation(track) || (directoryStationId(track) && !mode.otherStationsOffered());
}

} // namespace lmp::core::radiometa
