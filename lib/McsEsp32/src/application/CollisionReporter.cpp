#include "CollisionReporter.h"

#include <utility>

CollisionReporter::CollisionReporter(const NodeIdentityGuard& guard, std::string ownMac, std::string boardNoun,
                                     UartPort& log)
    : guard_(guard), ownMac_(std::move(ownMac)), boardNoun_(std::move(boardNoun)), log_(log)
{
}

void CollisionReporter::update()
{
    if (logged_ || !guard_.collisionDetected())
    {
        return;
    }
    log_.write(message());
    logged_ = true;
}

std::string CollisionReporter::message() const
{
    return "NodeId collision detected: this " + boardNoun_ + " is " + ownMac_ + ", another " + boardNoun_ +
           " claiming this node id is " + guard_.observedMac() + "\n";
}
