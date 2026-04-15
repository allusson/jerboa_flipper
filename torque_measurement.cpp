#include <iostream>
#include <chrono>
#include <thread>
#include "candlelib.hpp"
#include <cmath>
#include <iomanip>
#include <string>
#include <fstream>
#include <chrono>

using namespace std::chrono_literals;

int main()
{
    Logger::g_m_verbosity = Logger::Verbosity_E::SILENT;

    auto candle = mab::attachCandle(mab::CAN_DATARATE_1M, mab::candleTypes::busTypes_t::USB);
    constexpr mab::canId_t MD_ID = 100;

    mab::MD md(MD_ID, candle);
    if (md.init() != mab::MD::Error_t::OK)
    {
        std::cout << "MD not initialized\n";
    }

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        constexpr float targetMax = M_PI;
        constexpr int   numSteps  = 100;
        constexpr float stepSize  = targetMax / numSteps;

        float targetPosition = 0.0f;

        for (u16 i = 0; i <= numSteps; i++)
        {
            md.setTargetPosition(targetPosition);
            targetPosition += stepSize;
            usleep(10'000);
        }

        auto   startTime = std::chrono::steady_clock::now();
        double buffer[3] = {0, 0, 0};
        while (true)
        {
            md.setTargetPosition(targetMax);
            // md.setMotionMode(mab::MdMode_E::IDLE);

            float currentTorque = md.getTorque().first;
            float currentPos    = md.getPosition().first;

            auto  currentTime = std::chrono::steady_clock::now();
            float elapsedTime = std::chrono::duration<float>(currentTime - startTime).count();

            buffer[0] = (double)elapsedTime;
            buffer[1] = (double)currentPos;
            buffer[2] = (double)currentTorque;
            fwrite(buffer, sizeof(double), 3, stdout);
            fflush(stdout);
            usleep(20'000);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
    }

    md.disable();
    mab::detachCandle(candle);
    return EXIT_SUCCESS;

    return 0;
}