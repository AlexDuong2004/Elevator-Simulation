#include "ECElevatorSim.h"

#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
struct Options
{
    int floors = 8;
    int ticks = 24;
    std::string inputPath;
    bool quiet = false;
};

void PrintUsage(const char *program)
{
    std::cout << "Usage: " << program << " [--floors N] [--ticks N] [--input requests.csv] [--quiet]\n";
}

int ParsePositiveInt(const std::string &value, const std::string &flag)
{
    std::size_t parsed = 0;
    const int result = std::stoi(value, &parsed);
    if (parsed != value.size() || result <= 0)
    {
        throw std::invalid_argument(flag + " expects a positive integer");
    }
    return result;
}

Options ParseOptions(int argc, char **argv)
{
    Options options;
    for (int index = 1; index < argc; ++index)
    {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h")
        {
            PrintUsage(argv[0]);
            std::exit(0);
        }
        if (argument == "--quiet")
        {
            options.quiet = true;
            continue;
        }
        if ((argument == "--floors" || argument == "--ticks" || argument == "--input") && index + 1 >= argc)
        {
            throw std::invalid_argument(argument + " requires a value");
        }
        if (argument == "--floors")
        {
            options.floors = ParsePositiveInt(argv[++index], argument);
        }
        else if (argument == "--ticks")
        {
            options.ticks = ParsePositiveInt(argv[++index], argument);
        }
        else if (argument == "--input")
        {
            options.inputPath = argv[++index];
        }
        else
        {
            throw std::invalid_argument("unknown option: " + argument);
        }
    }
    return options;
}

std::vector<ECElevatorSimRequest> DemoRequests()
{
    return {
        {0, 1, 6},
        {2, 3, 7},
        {4, 5, 2},
        {8, -1, -1},
        {11, 0, 0},
        {12, 7, 1},
        {14, 2, 5},
    };
}

std::string Trim(std::string value)
{
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        return {};
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

int ParseCsvInteger(const std::string &value, int lineNumber)
{
    const std::string cleaned = Trim(value);
    std::size_t parsed = 0;
    const int result = std::stoi(cleaned, &parsed);
    if (parsed != cleaned.size())
    {
        throw std::runtime_error("invalid number at line " + std::to_string(lineNumber));
    }
    return result;
}

std::vector<ECElevatorSimRequest> LoadRequests(const std::string &path)
{
    std::ifstream input(path);
    if (!input)
    {
        throw std::runtime_error("could not open input file: " + path);
    }

    std::vector<ECElevatorSimRequest> requests;
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line))
    {
        ++lineNumber;
        line = Trim(line);
        if (line.empty() || line.front() == '#')
        {
            continue;
        }

        std::stringstream stream(line);
        std::string timeValue;
        std::string sourceValue;
        std::string destinationValue;
        if (!std::getline(stream, timeValue, ',') || !std::getline(stream, sourceValue, ',') ||
            !std::getline(stream, destinationValue, ','))
        {
            throw std::runtime_error("invalid CSV row at line " + std::to_string(lineNumber));
        }

        try
        {
            requests.emplace_back(
                ParseCsvInteger(timeValue, lineNumber),
                ParseCsvInteger(sourceValue, lineNumber),
                ParseCsvInteger(destinationValue, lineNumber));
        }
        catch (const std::exception &)
        {
            throw std::runtime_error("invalid number at line " + std::to_string(lineNumber));
        }
    }
    return requests;
}

void PrintTimeline(const ECElevatorSim &sim)
{
    std::cout << "\n time  floor  direction     action        waiting  onboard  done\n";
    std::cout << " ---------------------------------------------------------------\n";
    for (const auto &snapshot : sim.GetHistory())
    {
        std::cout << std::setw(5) << snapshot.time << std::setw(7) << snapshot.floor << "  "
                  << std::setw(12) << ToString(snapshot.direction) << "  " << std::setw(12) << snapshot.action
                  << std::setw(9) << snapshot.waitingRequests << std::setw(9) << snapshot.onboardRequests
                  << std::setw(6) << snapshot.completedRequests << '\n';
    }
}

void PrintSummary(const std::vector<ECElevatorSimRequest> &requests, const ECElevatorSim &sim)
{
    std::size_t passengerNumber = 0;
    std::cout << "\nRequests\n";
    for (const auto &request : requests)
    {
        if (request.IsMaintenanceStart() || request.IsMaintenanceEnd())
        {
            continue;
        }
        ++passengerNumber;
        std::cout << "  #" << passengerNumber << "  t=" << request.GetTime() << "  " << request.GetFloorSrc()
                  << " -> " << request.GetFloorDest() << "  ";
        if (request.IsServiced())
        {
            std::cout << "arrived at t=" << request.GetArriveTime();
        }
        else if (request.IsFloorRequestDone())
        {
            std::cout << "still onboard";
        }
        else
        {
            std::cout << "still waiting";
        }
        std::cout << '\n';
    }

    std::cout << "\nFinal elevator position: floor " << sim.GetCurrFloor() << " (" << ToString(sim.GetCurrDir())
              << ")\n";
}
} // namespace

int main(int argc, char **argv)
{
    try
    {
        const Options options = ParseOptions(argc, argv);
        auto requests = options.inputPath.empty() ? DemoRequests() : LoadRequests(options.inputPath);
        ECElevatorSim simulator(options.floors, requests);
        simulator.Simulate(options.ticks);

        if (!options.quiet)
        {
            PrintTimeline(simulator);
            PrintSummary(requests, simulator);
        }
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "error: " << error.what() << '\n';
        PrintUsage(argv[0]);
        return 1;
    }
}
