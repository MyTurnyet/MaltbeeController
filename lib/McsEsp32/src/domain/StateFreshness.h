#pragma once

#include "ports/Clock.h"

// Whether the last turnout state message is too old to trust. Loco2MQTT
// republishes every turnout's state on a fixed interval, so a state that has
// not been heard for longer than the window is treated as unknown (decision
// record D4, open question 1). Nothing is stale before the first message.
// Unsigned subtraction keeps the window correct across a millis() wrap.
class StateFreshness
{
public:
    StateFreshness(const Clock& clock, const unsigned long windowMs)
        : clock_(clock)
        , windowMs_(windowMs)
    {
    }

    void markFresh()
    {
        lastMessageMs_ = clock_.nowMilliseconds();
        heard_ = true;
    }

    [[nodiscard]] bool isStale() const
    {
        return heard_ && clock_.nowMilliseconds() - lastMessageMs_ >= windowMs_;
    }

private:
    const Clock& clock_;
    const unsigned long windowMs_;
    unsigned long lastMessageMs_ = 0;
    bool heard_ = false;
};
