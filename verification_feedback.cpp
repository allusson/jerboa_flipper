#include <iostream>
#include <chrono>
#include <thread>
#include <cmath>
#include <iomanip>
#include <string>
#include <fstream>
#include <cstdlib>

#include "candle.hpp"
#include "MD.hpp"

using namespace std::chrono_literals;

constexpr float deg2rad(float deg)
{
    return deg * M_PI / 180.0f;
}

int main(int argc, char** argv)
{
    int   NUM_TRIALS         = (argc > 1) ? std::stoi(argv[1]) : 1;
    float TARGET_SPEED_DEG_S = (argc > 2) ? std::stof(argv[2]) : 15.0f;
    int   REST_TIME          = (argc > 3) ? std::stoi(argv[3]) : 10;

    constexpr mab::canId_t MD_ID         = 100;
    constexpr float        SWEEP_MIN_DEG = 0.0f;
    constexpr float        SWEEP_MAX_DEG = 180.0f;

    Logger log(Logger::ProgramLayer_E::TOP, "FeedbackTest");
    Logger::g_m_verbosity = Logger::Verbosity_E::SILENT;

    mab::Candle* candle = mab::attachCandle(mab::CANdleDatarate_E::CAN_DATARATE_1M,
                                            mab::candleTypes::busTypes_t::USB);
    if (!candle)
    {
        std::cerr << "Failed to attach CANdle.\n";
        return EXIT_FAILURE;
    }

    mab::MD md(MD_ID, candle);
    if (md.init() != mab::MD::Error_t::OK)
    {
        std::cerr << "MD not initialized.\n";
        mab::detachCandle(candle);
        return EXIT_FAILURE;
    }

    md.setCurrentLimit(4.8f);
    md.setMaxTorque(1.67f);

    std::cout << "=================================================\n";
    std::cout << " REAL-TIME FEEDBACK CONTROL VERIFICATION\n";
    std::cout << " Trials: " << NUM_TRIALS << " | Speed: " << TARGET_SPEED_DEG_S
              << " deg/s | Rest: " << REST_TIME << "s\n";
    std::cout << "=================================================\n\n";
    std::cout << "ACTION REQUIRED:\n";
    std::cout << "1. Position the motor at its starting orientation (0 deg).\n";
    std::cout << "2. During rotation, apply small counter-torques by hand.\n";
    std::cout << "3. Press ENTER to zero the drive and begin...\n";
    std::cin.get();

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        for (int trial = 1; trial <= NUM_TRIALS; ++trial)
        {
            std::cout << "\n--- TRIAL " << trial << " OF " << NUM_TRIALS << " ---\n";

            if (trial > 1)
            {
                int restLoops = REST_TIME * 100;
                for (int r = restLoops; r > 0; --r)
                {
                    if (r % 100 == 0)
                        std::cout << "\rReturning and resting... " << (r / 100) << "s    "
                                  << std::flush;
                    md.setTargetPosition(deg2rad(SWEEP_MIN_DEG));
                    md.setTargetTorque(0.0f);
                    std::this_thread::sleep_for(10ms);
                }
                std::cout << "\n";
            }

            std::string   filename = "feedback_test_trial_" + std::to_string(trial) + ".csv";
            std::ofstream csvFile(filename);
            csvFile
                << "Time(s),TargetPos(rad),MeasPos(rad),MeasVel(rad/s),MeasTorque(Nm),AppliedTorque(Nm)\n";

            auto  startTime = std::chrono::steady_clock::now();
            auto  lastTime  = startTime;
            float minRad    = deg2rad(SWEEP_MIN_DEG);
            float maxRad    = deg2rad(SWEEP_MAX_DEG);
            float speedRadS = deg2rad(TARGET_SPEED_DEG_S);
            float targetPosRad = minRad;

            std::cout << "Rotating from " << SWEEP_MIN_DEG << " to " << SWEEP_MAX_DEG
                      << " deg. APPLY COUNTER-TORQUES NOW.\n";

            while (targetPosRad < maxRad)
            {
                auto  currentTime = std::chrono::steady_clock::now();
                float dt          = std::chrono::duration<float>(currentTime - lastTime).count();
                lastTime          = currentTime;
                float elapsedTime = std::chrono::duration<float>(currentTime - startTime).count();

                targetPosRad = std::min(targetPosRad + speedRadS * dt, maxRad);

                float currentPos    = md.getPosition().first;
                float currentVel    = md.getVelocity().first;
                float currentTorque = md.getTorque().first;

                float appliedTorque = 0.0f;
                md.setTargetPosition(targetPosRad);
                md.setTargetTorque(appliedTorque);

                csvFile << std::fixed << std::setprecision(6) << elapsedTime << "," << targetPosRad
                        << "," << currentPos << "," << currentVel << "," << currentTorque << ","
                        << appliedTorque << "\n";

                std::cout << std::fixed << std::setprecision(3) << "\rTarget: " << targetPosRad
                          << " rad | Pos: " << currentPos << " rad | T_meas: " << currentTorque
                          << " Nm    " << std::flush;

                std::this_thread::sleep_for(10ms);
            }

            auto holdStart = std::chrono::steady_clock::now();
            while (std::chrono::steady_clock::now() - holdStart < 2s)
            {
                auto  currentTime = std::chrono::steady_clock::now();
                float elapsedTime = std::chrono::duration<float>(currentTime - startTime).count();
                float currentPos    = md.getPosition().first;
                float currentVel    = md.getVelocity().first;
                float currentTorque = md.getTorque().first;

                md.setTargetPosition(maxRad);
                md.setTargetTorque(0.0f);

                csvFile << std::fixed << std::setprecision(6) << elapsedTime << "," << maxRad << ","
                        << currentPos << "," << currentVel << "," << currentTorque << ",0.0\n";
                std::this_thread::sleep_for(10ms);
            }

            std::cout << "\nTrial complete. Data saved to " << filename << "\n";
        }

        std::cout << "\n=================================================\n";
        std::cout << " ALL TRIALS COMPLETED\n";
        std::cout << "=================================================\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
    }

    md.setTargetTorque(0.0f);
    md.disable();
    mab::detachCandle(candle);

    return EXIT_SUCCESS;
}
