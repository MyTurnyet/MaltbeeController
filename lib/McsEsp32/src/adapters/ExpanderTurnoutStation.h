#pragma once

#include "domain/Button.h"
#include "domain/Indicator.h"
#include "domain/TurnoutIndicator.h"
#include "ports/Clock.h"
#include "ports/DigitalInput.h"
#include "ports/DigitalOutput.h"
#include "ports/TurnoutCommandPort.h"
#include "../domain/ConfirmedPosition.h"
#include "../domain/IndependentLedPairDriver.h"
#include "../ports/TurnoutIntent.h"
#include "IndependentLedPairOutput.h"

// One turnout channel on an expander tile. Owns no GPIO: inputs and the
// closed/thrown LED outputs are supplied by the caller (typically
// ExpanderDigitalInput/Output). An injected TurnoutIntent turns the two
// inputs' press edges into commands (TwoButton or Toggle, decision D3).
// The LEDs only ever show confirmed feedback. begin() and clearIndicator()
// forget the confirmed position, so a Toggle press acts on what the LEDs show
// (decision D4). Self-referential (driver_ and the indicators hold references
// into sibling members), so copy and assignment are deleted.
class ExpanderTurnoutStation
{
public:
    ExpanderTurnoutStation(int address, DigitalInput& throwInput, DigitalInput& closeInput,
                           DigitalOutput& closedLed, DigitalOutput& thrownLed, Clock& clock, TurnoutIntent& intent,
                           unsigned long blinkIntervalMs, LedPairColor defaultColor);

    ExpanderTurnoutStation(const ExpanderTurnoutStation&) = delete;
    ExpanderTurnoutStation& operator=(const ExpanderTurnoutStation&) = delete;

    void begin();
    void update();
    void applyFeedback(TurnoutFeedback feedback);
    void clearIndicator();
    void setIdentifying(bool active);

    [[nodiscard]] ConfirmedPosition confirmedPosition() const;

private:
    static constexpr unsigned long DEBOUNCE_MS = 30;

    void updateButtons();

    const int address_;
    Button throwButton_;
    Button closeButton_;
    IndependentLedPairDriver driver_;
    IndependentLedPairOutput green_;
    IndependentLedPairOutput red_;
    Indicator closedIndicator_;
    Indicator thrownIndicator_;
    TurnoutIndicator turnoutIndicator_;
    TurnoutIntent& intent_;
    ConfirmedPosition confirmed_;
};
