#include "ExpanderTurnoutStation.h"

ExpanderTurnoutStation::ExpanderTurnoutStation(const int address, DigitalInput& throwInput,
                                               DigitalInput& closeInput, DigitalOutput& closedLed,
                                               DigitalOutput& thrownLed, Clock& clock, TurnoutIntent& intent,
                                               const ExpanderStationSettings& settings)
    : address_(address)
    , throwButton_(throwInput, clock, DEBOUNCE_MS)
    , closeButton_(closeInput, clock, DEBOUNCE_MS)
    , driver_(closedLed, thrownLed, clock, settings.blinkIntervalMs, settings.defaultColor)
    , green_(driver_, LedPairColor::Green)
    , red_(driver_, LedPairColor::Red)
    , closedIndicator_(green_)
    , thrownIndicator_(red_)
    , turnoutIndicator_(thrownIndicator_, closedIndicator_)
    , intent_(intent)
    , freshness_(clock, settings.staleAfterMs)
{
}

void ExpanderTurnoutStation::begin()
{
    driver_.begin();
    clearIndicator();
}

void ExpanderTurnoutStation::update()
{
    updateButtons();
    forgetIfStale();
    intent_.onPresses({throwButton_.wasPressed(), closeButton_.wasPressed()}, confirmed_);
    driver_.update();
}

void ExpanderTurnoutStation::updateButtons()
{
    throwButton_.update();
    closeButton_.update();
}

void ExpanderTurnoutStation::forgetIfStale()
{
    if (confirmed_.isKnown() && freshness_.isStale())
    {
        clearIndicator();
    }
}

void ExpanderTurnoutStation::applyFeedback(const TurnoutFeedback feedback)
{
    if (feedback.address != address_)
    {
        return;
    }
    confirmed_ = ConfirmedPosition(feedback.position);
    freshness_.markFresh();
    turnoutIndicator_.display(feedback.position);
}

void ExpanderTurnoutStation::clearIndicator()
{
    confirmed_ = ConfirmedPosition();
    turnoutIndicator_.clear();
}

void ExpanderTurnoutStation::setIdentifying(const bool active)
{
    driver_.setIdentifying(active);
}

ConfirmedPosition ExpanderTurnoutStation::confirmedPosition() const
{
    return confirmed_;
}
