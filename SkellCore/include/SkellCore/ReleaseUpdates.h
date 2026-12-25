#pragma once
#include <juce_core/juce_core.h>

namespace skellcore {
inline bool openReleasePage(const juce::URL& page) {
    return page.launchInDefaultBrowser();
}
}
