#include <iostream>
#include <chrono>
#include <thread>
#include <cmath>
#include <csignal>
#include <unistd.h>
#include "candlelib.hpp"

using namespace std::chrono_literals;

static void rampTo(mab::MD& md, float& commandedPosition, float targetPosition)
{
    constexpr int   numSteps = 200;
    constexpr float stepSize = M_PI / numSteps;

    while (std::fabs(commandedPosition - targetPosition) > 1e-4f)
    {
        if (commandedPosition < targetPosition)
            commandedPosition = std::min(commandedPosition + stepSize, targetPosition);
        else
            commandedPosition = std::max(commandedPosition - stepSize, targetPosition);

        md.setTargetPosition(commandedPosition);
        usleep(10'000);
    }
}

int main()
{
    signal(SIGPIPE, SIG_IGN);

    Logger::g_m_verbosity = Logger::Verbosity_E::SILENT;

    auto                   candle = mab::attachCandle(mab::CAN_DATARATE_1M,
                                                      mab::candleTypes::busTypes_t::USB);
    constexpr mab::canId_t MD_ID = 100;

    mab::MD md(MD_ID, candle);
    if (md.init() != mab::MD::Error_t::OK)
    {
        std::cerr << "MD not initialized\n";
        return 1;
    }

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        float commandedPosition = 0.0f;

        std::cerr << "Rotating 180 degrees...\n";
        rampTo(md, commandedPosition, static_cast<float>(M_PI));
        std::cerr << "Reached 180 degrees. Holding for 20 seconds...\n";

        auto holdStart = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - holdStart < 20s)
        {
            md.setTargetPosition(commandedPosition);
            usleep(10'000);
        }

        std::cerr << "Rotating another 180 degrees to complete full rotation...\n";
        rampTo(md, commandedPosition, static_cast<float>(2.0 * M_PI));
        std::cerr << "Reached 360 degrees. Test complete.\n";

        std::this_thread::sleep_for(1s);
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
    }

    md.disable();
    mab::detachCandle(candle);
    return EXIT_SUCCESS;
}
