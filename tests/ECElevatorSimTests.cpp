#include "ECElevatorSim.h"

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
int failures = 0;

void Check(bool condition, const std::string &message)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "  FAIL: " << message << '\n';
    }
}

void Run(const std::string &name, const std::function<void()> &test)
{
    std::cout << "[TEST] " << name << '\n';
    try
    {
        test();
    }
    catch (const std::exception &error)
    {
        ++failures;
        std::cerr << "  EXCEPTION: " << error.what() << '\n';
    }
}

void SinglePassengerCompletesTrip()
{
    std::vector<ECElevatorSimRequest> requests{{0, 1, 4}};
    ECElevatorSim sim(6, requests);
    sim.Simulate(5);

    Check(requests[0].IsServiced(), "passenger should reach the destination");
    Check(requests[0].GetArriveTime() == 4, "arrival time should include one loading tick");
    Check(sim.GetCurrFloor() == 4, "elevator should finish on floor 4");
}

void OppositeDirectionPassengerWaits()
{
    std::vector<ECElevatorSimRequest> requests{
        {0, 1, 5},
        {1, 3, 1},
    };
    ECElevatorSim sim(6, requests);
    sim.Simulate(6);

    Check(requests[0].IsServiced(), "upward passenger should be delivered first");
    Check(!requests[1].IsFloorRequestDone(), "downward passenger should not board an upward elevator");

    sim.Simulate(12);
    Check(requests[1].IsServiced(), "downward passenger should be served after reversal");
}

void MaintenancePausesMovement()
{
    std::vector<ECElevatorSimRequest> requests{
        {0, 1, 4},
        {1, -1, -1},
        {4, 0, 0},
    };
    ECElevatorSim sim(6, requests);
    sim.Simulate(8);

    const auto &history = sim.GetHistory();
    Check(history.at(1).direction == EC_ELEVATOR_MAINTENANCE, "maintenance should begin at t=1");
    Check(history.at(1).floor == 1 && history.at(3).floor == 1, "elevator should not move during maintenance");
    Check(requests[0].IsServiced(), "passenger should be delivered after maintenance ends");
    Check(requests[0].GetArriveTime() == 7, "maintenance delay should be reflected in arrival time");
}

void InvalidFloorIsRejected()
{
    std::vector<ECElevatorSimRequest> requests{{0, 1, 9}};
    bool threw = false;
    try
    {
        ECElevatorSim sim(5, requests);
        (void)sim;
    }
    catch (const std::invalid_argument &)
    {
        threw = true;
    }
    Check(threw, "out-of-range requests should fail fast");
}

void SimulationCanBeRepeated()
{
    std::vector<ECElevatorSimRequest> requests{{0, 1, 3}};
    ECElevatorSim sim(4, requests);
    sim.Simulate(4);
    const int firstArrival = requests[0].GetArriveTime();

    sim.Simulate(4);
    Check(requests[0].GetArriveTime() == firstArrival, "a second run should reset request state");
    Check(sim.GetHistory().size() == 4, "history should represent only the current run");
}
} // namespace

int main()
{
    Run("single passenger", SinglePassengerCompletesTrip);
    Run("direction-aware pickup", OppositeDirectionPassengerWaits);
    Run("maintenance window", MaintenancePausesMovement);
    Run("input validation", InvalidFloorIsRejected);
    Run("repeatable simulation", SimulationCanBeRepeated);

    if (failures != 0)
    {
        std::cerr << failures << " assertion(s) failed\n";
        return 1;
    }
    std::cout << "All tests passed\n";
    return 0;
}
