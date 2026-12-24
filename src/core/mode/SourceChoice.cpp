#include "core/mode/SourceChoice.h"

namespace lmp::core::mode {

bool shouldOfferSourceChoice(const SourceChoiceInputs& inputs)
{
    if (inputs.choiceSeen) {
        return false;
    }
    if (!keepsLibraryOnThisPc(inputs.mode)) {
        return false;
    }
    // Shown before and left open: that launch stored the mode.
    if (inputs.choiceSeenStored) {
        return true;
    }
    return !inputs.modeStoredBefore && !inputs.libraryHasSongs && !inputs.sessionStored;
}

} // namespace lmp::core::mode
