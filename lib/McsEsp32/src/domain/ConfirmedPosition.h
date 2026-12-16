#pragma once

#include "domain/Turnout.h"

// The turnout position last confirmed by layout feedback, or Unknown when no
// feedback has arrived since the station started or cleared its indicator.
// Immutable value: replace it rather than change it.
class ConfirmedPosition
{
public:
    constexpr ConfirmedPosition() : known_(false), position_(TurnoutPosition::Closed) {}

    constexpr explicit ConfirmedPosition(const TurnoutPosition position) : known_(true), position_(position) {}

    [[nodiscard]] constexpr bool isKnown() const { return known_; }

    // What a single-button press should ask for: the opposite of the confirmed
    // position, or Closed when the position is unknown (decision D4).
    [[nodiscard]] constexpr TurnoutPosition toggleTarget() const
    {
        return known_ && position_ == TurnoutPosition::Closed ? TurnoutPosition::Thrown : TurnoutPosition::Closed;
    }

    [[nodiscard]] constexpr bool operator==(const ConfirmedPosition& other) const
    {
        return known_ == other.known_ && (!known_ || position_ == other.position_);
    }

private:
    bool known_;
    TurnoutPosition position_;
};
