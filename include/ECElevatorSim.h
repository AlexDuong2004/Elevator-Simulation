#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// A request moves through three stages:
// 1. waiting at floorSrc
// 2. riding to floorDest
// 3. serviced at floorDest
//
// Special requests:
// - (-1, -1): maintenance starts
// - (0, 0): maintenance ends
class ECElevatorSimRequest
{
public:
    ECElevatorSimRequest(int timeIn, int floorSrcIn, int floorDestIn)
        : time(timeIn),
          floorSrc(floorSrcIn),
          floorDest(floorDestIn),
          fFloorReqDone(false),
          fServiced(false),
          timeArrive(-1)
    {
    }

    ECElevatorSimRequest(const ECElevatorSimRequest &rhs) = default;

    int GetTime() const { return time; }
    int GetFloorSrc() const { return floorSrc; }
    int GetFloorDest() const { return floorDest; }
    bool IsGoingUp() const { return floorDest >= floorSrc; }

    bool IsFloorRequestDone() const { return fFloorReqDone; }
    void SetFloorRequestDone(bool value) { fFloorReqDone = value; }

    bool IsServiced() const { return fServiced; }
    void SetServiced(bool value) { fServiced = value; }

    int GetRequestedFloor() const
    {
        if (IsServiced())
        {
            return -1;
        }
        return IsFloorRequestDone() ? GetFloorDest() : GetFloorSrc();
    }

    int GetArriveTime() const { return timeArrive; }
    void SetArriveTime(int value) { timeArrive = value; }

    bool IsMaintenanceStart() const { return floorSrc == -1 && floorDest == -1; }
    bool IsMaintenanceEnd() const { return floorSrc == 0 && floorDest == 0; }

private:
    int time;
    int floorSrc;
    int floorDest;
    bool fFloorReqDone;
    bool fServiced;
    int timeArrive;
};

enum EC_ELEVATOR_DIR
{
    EC_ELEVATOR_STOPPED = 0,
    EC_ELEVATOR_UP = 1,
    EC_ELEVATOR_DOWN = 2,
    EC_ELEVATOR_MAINTENANCE = 3,
    EC_ELEVATOR_LOADING = 4
};

struct ElevatorSnapshot
{
    int time;
    int floor;
    EC_ELEVATOR_DIR direction;
    std::string action;
    std::size_t waitingRequests;
    std::size_t onboardRequests;
    std::size_t completedRequests;
};

class ECState;
class ECStoppedState;
class ECUpState;
class ECDownState;
class ECLoadingState;
class ECMaintenanceState;

class ECElevatorSim
{
public:
    ECElevatorSim(int numFloors, std::vector<ECElevatorSimRequest> &listRequests);
    ~ECElevatorSim();

    ECElevatorSim(const ECElevatorSim &) = delete;
    ECElevatorSim &operator=(const ECElevatorSim &) = delete;
    ECElevatorSim(ECElevatorSim &&) = delete;
    ECElevatorSim &operator=(ECElevatorSim &&) = delete;

    // Runs ticks [0, lenSim). Calling Simulate again starts a fresh run.
    void Simulate(int lenSim);

    int GetNumFloors() const { return numFloors_; }
    int GetCurrFloor() const { return currFloor_; }
    void SetCurrFloor(int floor);

    EC_ELEVATOR_DIR GetCurrDir() const { return direction_; }
    void SetCurrDir(EC_ELEVATOR_DIR direction) { direction_ = direction; }

    bool IsInMaintenance() const { return inMaintenance_; }
    int GetCurrentTime() const { return currentTime_; }
    const std::vector<ElevatorSnapshot> &GetHistory() const { return history_; }

private:
    friend class ECStoppedState;
    friend class ECUpState;
    friend class ECDownState;
    friend class ECLoadingState;
    friend class ECMaintenanceState;

    void Reset();
    void ValidateRequests() const;
    void ApplyMaintenanceEvents(int time);
    std::unique_ptr<ECState> SelectState(int time) const;

    bool IsPassengerRequest(const ECElevatorSimRequest &request) const;
    bool HasDropOffAtCurrentFloor(int time) const;
    bool HasPickupAtCurrentFloor(int time, EC_ELEVATOR_DIR travelDirection) const;
    EC_ELEVATOR_DIR ChooseTravelDirection(int time) const;

    void MoveUp();
    void MoveDown();
    void LoadAndUnload(int time, EC_ELEVATOR_DIR boardingDirection);
    void RecordSnapshot(int time, const std::string &action);

    std::size_t CountWaiting(int time) const;
    std::size_t CountOnboard() const;
    std::size_t CountCompleted() const;

    int numFloors_;
    std::vector<ECElevatorSimRequest> &listRequests_;
    int currFloor_ = 1;
    EC_ELEVATOR_DIR direction_ = EC_ELEVATOR_STOPPED;
    bool inMaintenance_ = false;
    int currentTime_ = -1;
    std::unique_ptr<ECState> state_;
    std::vector<ElevatorSnapshot> history_;
};

const char *ToString(EC_ELEVATOR_DIR direction);
