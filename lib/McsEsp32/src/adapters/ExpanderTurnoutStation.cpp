#include "ExpanderTurnoutStation.h"

ExpanderTurnoutStation::ExpanderTurnoutStation(const int address, const char* name, DigitalInput& throwInput,
                                               DigitalInput& closeInput, DigitalOutput& closedLed,
                                               DigitalOutput& thrownLed, Clock& clock,
                                               TurnoutCommandPort& commandPort,
                                               const unsigned long blinkIntervalMs,
                                               const LedPairColor defaultColor)
    : turnout_(address, name, TurnoutPosition::Closed, false, false)
    , throwButton_(throwInput, clock, DEBOUNCE_MS)
    , closeButton_(closeInput, clock, DEBOUNCE_MS)
    , driver_(closedLed, thrownLed, clock, blinkIntervalMs, defaultColor)
    , green_(driver_, LedPairColor::Green)
    , red_(driver_, LedPairColor::Red)
    , closedIndicator_(green_)
    , thrownIndicator_(red_)
    , turnoutIndicator_(thrownIndicator_, closedIndicator_)
    , control_(throwButton_, closeButton_, turnout_, turnoutIndicator_, commandPort)
{
}

void ExpanderTurnoutStation::begin()
{
    driver_.begin();
    turnoutIndicator_.clear();
}

void ExpanderTurnoutStation::update()
{
    throwButton_.update();
    closeButton_.update();
    control_.update();
    driver_.update();
}

void ExpanderTurnoutStation::applyFeedback(const TurnoutFeedback feedback)
{
    control_.applyFeedback(feedback);
}

void ExpanderTurnoutStation::clearIndicator()
{
    turnoutIndicator_.clear();
}

void ExpanderTurnoutStation::setIdentifying(const bool active)
{
    driver_.setIdentifying(active);
}
