#include "ECElevatorSim.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <utility>

class ECState
{
public:
    virtual ~ECState() = default;
    virtual const char *Name() const = 0;
    virtual void Execute(ECElevatorSim &sim, int time) = 0;
};

class ECStoppedState final : public ECState
{
public:
    const char *Name() const override { return "idle"; }

    void Execute(ECElevatorSim &sim, int) override
    {
        sim.direction_ = EC_ELEVATOR_STOPPED;
    }
};

class ECUpState final : public ECState
{
public:
    const char *Name() const override { return "move up"; }

    void Execute(ECElevatorSim &sim, int) override
    {
        sim.MoveUp();
    }
};

class ECDownState final : public ECState
{
public:
    const char *Name() const override { return "move down"; }

    void Execute(ECElevatorSim &sim, int) override
    {
        sim.MoveDown();
    }
};

class ECLoadingState final : public ECState
{
public:
    explicit ECLoadingState(EC_ELEVATOR_DIR boardingDirection)
        : boardingDirection_(boardingDirection)
    {
    }

    const char *Name() const override { return "open doors"; }

    void Execute(ECElevatorSim &sim, int time) override
    {
        sim.LoadAndUnload(time, boardingDirection_);
    }

private:
    EC_ELEVATOR_DIR boardingDirection_;
};

class ECMaintenanceState final : public ECState
{
public:
    const char *Name() const override { return "maintenance"; }

    void Execute(ECElevatorSim &sim, int) override
    {
        sim.direction_ = EC_ELEVATOR_MAINTENANCE;
    }
};

ECElevatorSim::ECElevatorSim(int numFloors, std::vector<ECElevatorSimRequest> &listRequests)
    : numFloors_(numFloors), listRequests_(listRequests)
{
    if (numFloors_ < 2)
    {
        throw std::invalid_argument("an elevator must service at least two floors");
    }
    ValidateRequests();
}

ECElevatorSim::~ECElevatorSim() = default;

void ECElevatorSim::SetCurrFloor(int floor)
{
    if (floor < 1 || floor > numFloors_)
    {
        throw std::out_of_range("elevator floor is outside the building");
    }
    currFloor_ = floor;
}

void ECElevatorSim::ValidateRequests() const
{
    for (const auto &request : listRequests_)
    {
        if (request.GetTime() < 0)
        {
            throw std::invalid_argument("request time cannot be negative");
        }

        if (request.IsMaintenanceStart() || request.IsMaintenanceEnd())
        {
            continue;
        }

        const bool sourceInRange = request.GetFloorSrc() >= 1 && request.GetFloorSrc() <= numFloors_;
        const bool destinationInRange = request.GetFloorDest() >= 1 && request.GetFloorDest() <= numFloors_;
        if (!sourceInRange || !destinationInRange)
        {
            throw std::invalid_argument("passenger request contains a floor outside the building");
        }
        if (request.GetFloorSrc() == request.GetFloorDest())
        {
            throw std::invalid_argument("passenger source and destination floors must differ");
        }
    }
}

void ECElevatorSim::Reset()
{
    currFloor_ = 1;
    direction_ = EC_ELEVATOR_STOPPED;
    inMaintenance_ = false;
    currentTime_ = -1;
    state_.reset();
    history_.clear();

    for (auto &request : listRequests_)
    {
        request.SetFloorRequestDone(false);
        request.SetServiced(false);
        request.SetArriveTime(-1);
    }
}

bool ECElevatorSim::IsPassengerRequest(const ECElevatorSimRequest &request) const
{
    return !request.IsMaintenanceStart() && !request.IsMaintenanceEnd();
}

void ECElevatorSim::ApplyMaintenanceEvents(int time)
{
    for (auto &request : listRequests_)
    {
        if (request.IsServiced() || request.GetTime() != time)
        {
            continue;
        }

        if (request.IsMaintenanceStart())
        {
            inMaintenance_ = true;
            request.SetServiced(true);
            request.SetArriveTime(time);
        }
        else if (request.IsMaintenanceEnd())
        {
            inMaintenance_ = false;
            direction_ = EC_ELEVATOR_STOPPED;
            request.SetServiced(true);
            request.SetArriveTime(time);
        }
    }
}

bool ECElevatorSim::HasDropOffAtCurrentFloor(int time) const
{
    return std::any_of(listRequests_.begin(), listRequests_.end(), [this, time](const auto &request) {
        return IsPassengerRequest(request) && request.GetTime() <= time && !request.IsServiced() &&
               request.IsFloorRequestDone() && request.GetFloorDest() == currFloor_;
    });
}

bool ECElevatorSim::HasPickupAtCurrentFloor(int time, EC_ELEVATOR_DIR travelDirection) const
{
    return std::any_of(listRequests_.begin(), listRequests_.end(), [this, time, travelDirection](const auto &request) {
        if (!IsPassengerRequest(request) || request.GetTime() > time || request.IsServiced() ||
            request.IsFloorRequestDone() || request.GetFloorSrc() != currFloor_)
        {
            return false;
        }

        if (travelDirection == EC_ELEVATOR_STOPPED)
        {
            return true;
        }
        if (travelDirection == EC_ELEVATOR_UP)
        {
            return request.IsGoingUp();
        }
        if (travelDirection == EC_ELEVATOR_DOWN)
        {
            return !request.IsGoingUp();
        }
        return false;
    });
}

EC_ELEVATOR_DIR ECElevatorSim::ChooseTravelDirection(int time) const
{
    auto hasTargetAhead = [this, time](EC_ELEVATOR_DIR direction) {
        return std::any_of(listRequests_.begin(), listRequests_.end(), [this, time, direction](const auto &request) {
            if (!IsPassengerRequest(request) || request.GetTime() > time || request.IsServiced())
            {
                return false;
            }
            const int target = request.GetRequestedFloor();
            return direction == EC_ELEVATOR_UP ? target > currFloor_ : target < currFloor_;
        });
    };

    if (direction_ == EC_ELEVATOR_UP && hasTargetAhead(EC_ELEVATOR_UP))
    {
        return EC_ELEVATOR_UP;
    }
    if (direction_ == EC_ELEVATOR_DOWN && hasTargetAhead(EC_ELEVATOR_DOWN))
    {
        return EC_ELEVATOR_DOWN;
    }

    int nearestDistance = std::numeric_limits<int>::max();
    EC_ELEVATOR_DIR nearestDirection = EC_ELEVATOR_STOPPED;

    for (const auto &request : listRequests_)
    {
        if (!IsPassengerRequest(request) || request.GetTime() > time || request.IsServiced())
        {
            continue;
        }

        const int target = request.GetRequestedFloor();
        const int signedDistance = target - currFloor_;
        const int distance = std::abs(signedDistance);

        EC_ELEVATOR_DIR candidate = EC_ELEVATOR_STOPPED;
        if (signedDistance > 0)
        {
            candidate = EC_ELEVATOR_UP;
        }
        else if (signedDistance < 0)
        {
            candidate = EC_ELEVATOR_DOWN;
        }
        else if (!request.IsFloorRequestDone())
        {
            candidate = request.IsGoingUp() ? EC_ELEVATOR_UP : EC_ELEVATOR_DOWN;
        }

        const bool sameAsCurrent = candidate == direction_;
        const bool nearestMatchesCurrent = nearestDirection == direction_;
        if (distance < nearestDistance ||
            (distance == nearestDistance && sameAsCurrent && !nearestMatchesCurrent))
        {
            nearestDistance = distance;
            nearestDirection = candidate;
        }
    }

    return nearestDirection;
}

std::unique_ptr<ECState> ECElevatorSim::SelectState(int time) const
{
    if (inMaintenance_)
    {
        return std::make_unique<ECMaintenanceState>();
    }

    if (HasDropOffAtCurrentFloor(time))
    {
        return std::make_unique<ECLoadingState>(direction_);
    }

    const EC_ELEVATOR_DIR travelDirection = ChooseTravelDirection(time);
    if (HasPickupAtCurrentFloor(time, travelDirection))
    {
        return std::make_unique<ECLoadingState>(travelDirection);
    }

    if (travelDirection == EC_ELEVATOR_UP)
    {
        return std::make_unique<ECUpState>();
    }
    if (travelDirection == EC_ELEVATOR_DOWN)
    {
        return std::make_unique<ECDownState>();
    }
    return std::make_unique<ECStoppedState>();
}

void ECElevatorSim::MoveUp()
{
    direction_ = EC_ELEVATOR_UP;
    if (currFloor_ >= numFloors_)
    {
        direction_ = EC_ELEVATOR_STOPPED;
        return;
    }
    ++currFloor_;
}

void ECElevatorSim::MoveDown()
{
    direction_ = EC_ELEVATOR_DOWN;
    if (currFloor_ <= 1)
    {
        direction_ = EC_ELEVATOR_STOPPED;
        return;
    }
    --currFloor_;
}

void ECElevatorSim::LoadAndUnload(int time, EC_ELEVATOR_DIR boardingDirection)
{
    // Passengers leave before new passengers board.
    for (auto &request : listRequests_)
    {
        if (IsPassengerRequest(request) && request.GetTime() <= time && !request.IsServiced() &&
            request.IsFloorRequestDone() && request.GetFloorDest() == currFloor_)
        {
            request.SetServiced(true);
            request.SetArriveTime(time);
        }
    }

    for (auto &request : listRequests_)
    {
        if (!IsPassengerRequest(request) || request.GetTime() > time || request.IsServiced() ||
            request.IsFloorRequestDone() || request.GetFloorSrc() != currFloor_)
        {
            continue;
        }

        const bool directionMatches =
            boardingDirection == EC_ELEVATOR_STOPPED ||
            (boardingDirection == EC_ELEVATOR_UP && request.IsGoingUp()) ||
            (boardingDirection == EC_ELEVATOR_DOWN && !request.IsGoingUp());

        if (directionMatches)
        {
            request.SetFloorRequestDone(true);
        }
    }

    direction_ = boardingDirection;
    if (CountWaiting(time) == 0 && CountOnboard() == 0)
    {
        direction_ = EC_ELEVATOR_STOPPED;
    }
}

std::size_t ECElevatorSim::CountWaiting(int time) const
{
    return static_cast<std::size_t>(std::count_if(
        listRequests_.begin(), listRequests_.end(), [this, time](const auto &request) {
            return IsPassengerRequest(request) && request.GetTime() <= time && !request.IsServiced() &&
                   !request.IsFloorRequestDone();
        }));
}

std::size_t ECElevatorSim::CountOnboard() const
{
    return static_cast<std::size_t>(std::count_if(
        listRequests_.begin(), listRequests_.end(), [this](const auto &request) {
            return IsPassengerRequest(request) && !request.IsServiced() && request.IsFloorRequestDone();
        }));
}

std::size_t ECElevatorSim::CountCompleted() const
{
    return static_cast<std::size_t>(std::count_if(
        listRequests_.begin(), listRequests_.end(), [this](const auto &request) {
            return IsPassengerRequest(request) && request.IsServiced();
        }));
}

void ECElevatorSim::RecordSnapshot(int time, const std::string &action)
{
    history_.push_back(ElevatorSnapshot{
        time,
        currFloor_,
        direction_,
        action,
        CountWaiting(time),
        CountOnboard(),
        CountCompleted()});
}

void ECElevatorSim::Simulate(int lenSim)
{
    if (lenSim < 0)
    {
        throw std::invalid_argument("simulation length cannot be negative");
    }

    ValidateRequests();
    Reset();
    for (int time = 0; time < lenSim; ++time)
    {
        currentTime_ = time;
        ApplyMaintenanceEvents(time);
        state_ = SelectState(time);
        state_->Execute(*this, time);
        RecordSnapshot(time, state_->Name());
    }
}

const char *ToString(EC_ELEVATOR_DIR direction)
{
    switch (direction)
    {
    case EC_ELEVATOR_STOPPED:
        return "stopped";
    case EC_ELEVATOR_UP:
        return "up";
    case EC_ELEVATOR_DOWN:
        return "down";
    case EC_ELEVATOR_MAINTENANCE:
        return "maintenance";
    case EC_ELEVATOR_LOADING:
        return "loading";
    }
    return "unknown";
}
