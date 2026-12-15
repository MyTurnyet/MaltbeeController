#pragma once

#include "domain/Button.h"
#include "domain/Indicator.h"
#include "domain/Turnout.h"
#include "domain/TurnoutIndicator.h"
#include "application/TurnoutControl.h"
#include "ports/Clock.h"
#include "ports/DigitalInput.h"
#include "ports/DigitalOutput.h"
#include "ports/TurnoutCommandPort.h"
#include "../domain/IndependentLedPairDriver.h"
#include "IndependentLedPairOutput.h"

// Two-button (throw / close) turnout station for expander-backed tiles.
// Owns no GPIO: inputs and the closed/thrown LED outputs are supplied by
// the caller (typically ExpanderDigitalInput/Output). Self-referential
// (driver_ and the indicators hold references into sibling members), so
// copy and assignment are deleted.
class ExpanderTurnoutStation
{
public:
    ExpanderTurnoutStation(int address, const char* name, DigitalInput& throwInput, DigitalInput& closeInput,
                           DigitalOutput& closedLed, DigitalOutput& thrownLed, Clock& clock,
                           TurnoutCommandPort& commandPort, unsigned long blinkIntervalMs,
                           LedPairColor defaultColor);

    ExpanderTurnoutStation(const ExpanderTurnoutStation&) = delete;
    ExpanderTurnoutStation& operator=(const ExpanderTurnoutStation&) = delete;

    void begin();
    void update();
    void applyFeedback(TurnoutFeedback feedback);
    void clearIndicator();
    void setIdentifying(bool active);

private:
    static constexpr unsigned long DEBOUNCE_MS = 30;

    Turnout turnout_;
    Button throwButton_;
    Button closeButton_;
    IndependentLedPairDriver driver_;
    IndependentLedPairOutput green_;
    IndependentLedPairOutput red_;
    Indicator closedIndicator_;
    Indicator thrownIndicator_;
    TurnoutIndicator turnoutIndicator_;
    TurnoutControl control_;
};
