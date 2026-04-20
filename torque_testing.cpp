#include <iostream>
#include <chrono>
#include <thread>
#include <cmath>
#include <iomanip>
#include <string>
#include <fstream>
#include <cstdlib>

// SDK Headers
#include "candle.hpp"
#include "MD.hpp"

using namespace std::chrono_literals;

constexpr float deg2rad(float deg)
{
    return deg * M_PI / 180.0f;
}

float smoothStep(float t)
{
    return (1.0f - std::cos(t * M_PI)) * 0.5f;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::cout << "Usage: " << argv[0] << " <Mass_KG> [Num_Trials=5] [Rest_Time_S=30]\n";
        std::cout << "Example: " << argv[0] << " 0.100 5 30\n";
        return EXIT_FAILURE;
    }

    float MASS_KG    = std::stof(argv[1]);
    int   NUM_TRIALS = (argc > 2) ? std::stoi(argv[2]) : 5;
    int   REST_TIME  = (argc > 3) ? std::stoi(argv[3]) : 30;

    // ==========================================
    // TEST PARAMETERS
    // ==========================================
    constexpr mab::canId_t MD_ID              = 100;
    constexpr float        ROD_LEN_M          = 0.150f;
    constexpr float        ROD_MASS_KG        = 0.0448f;
    constexpr float        ROD_CG_M           = 0.075f;
    constexpr float        GRAVITY            = 9.81f;
    constexpr float        TARGET_SPEED_DEG_S = 2.5f;
    constexpr float        SWEEP_MIN_DEG      = -60.0f;
    constexpr float        SWEEP_MAX_DEG      = 0.0f;

    constexpr float RESTING_POS_RAD = 0.0f;
    constexpr float FF_DIR = -1.0f;

    // ==========================================
    // INIT HARDWARE
    // ==========================================
    Logger log(Logger::ProgramLayer_E::TOP, "QuasiStatic");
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
    //md.setImpedanceParams(0.5f, 0.1f);

    // ==========================================
    // PRE-FLIGHT CALIBRATION
    // ==========================================
    std::cout << "=================================================\n";
    std::cout << " QUASI-STATIC TORQUE VERIFICATION AUTO-RUNNER\n";
    std::cout << " Mass: " << MASS_KG << " kg | Trials: " << NUM_TRIALS << " | Rest: " << REST_TIME
              << "s\n";
    std::cout << "=================================================\n\n";
    std::cout << "ACTION REQUIRED:\n";
    std::cout << "1. Mount the rod and weight to the motor.\n";
    std::cout << "2. Manually hold the rod so it is PERFECTLY HORIZONTAL.\n";
    std::cout << "3. Press ENTER to zero the drive and begin the study...\n";
    std::cin.get();

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        for (int trial = 1; trial <= NUM_TRIALS; ++trial)
        {
            std::cout << "\n--- STARTING TRIAL " << trial << " OF " << NUM_TRIALS << " ---\n";
            if (trial > 1)
            {
                int restLoops = REST_TIME * 100;
                for (int r = restLoops; r > 0; --r)
                {
                    if (r % 100 == 0)
                    {
                        std::cout << "\rCooling down... " << (r / 100) << "s remaining   "
                                  << std::flush;
                    }
                    md.setTargetPosition(RESTING_POS_RAD);
                    md.setTargetTorque(0.0f);
                    std::this_thread::sleep_for(10ms);
                }
                std::cout << "\n";

                std::cout << "Driving arm up to horizontal...\n";
                float startLiftPos = md.getPosition().first;
                float endLiftPos   = 0.0f;
                int   liftSteps    = 300;  // 3 seconds at 10ms

                for (int i = 0; i <= liftSteps; ++i)
                {
                    float t   = (float)i / liftSteps;
                    float s_t = smoothStep(t);

                    float interpTarget = startLiftPos + s_t * (endLiftPos - startLiftPos);
                    float refTorque =
                        FF_DIR * MASS_KG * GRAVITY * ROD_LEN_M * std::cos(interpTarget);

                    md.setTargetPosition(interpTarget);
                    md.setTargetTorque(refTorque);
                    std::this_thread::sleep_for(10ms);
                }

                for (int w = 0; w < 100; ++w)
                {
                    float refTorque = FF_DIR * MASS_KG * GRAVITY * ROD_LEN_M * std::cos(0.0f);
                    md.setTargetPosition(0.0f);
                    md.setTargetTorque(refTorque);
                    std::this_thread::sleep_for(10ms);
                }
            }

            std::string   filename = "torque_test_" + std::to_string((int)(MASS_KG * 1000)) +
                                     "g_trial_" + std::to_string(trial) + ".csv";
            std::ofstream csvFile(filename);
            csvFile << "Time(s),TargetPos(rad),MeasPos(rad),MeasVel(rad/"
                       "s),MeasTorque(Nm),RefTorque(Nm)\n";

            auto startTime = std::chrono::steady_clock::now();
            auto lastTime  = startTime;

            float minRad       = deg2rad(SWEEP_MIN_DEG);
            float maxRad       = deg2rad(SWEEP_MAX_DEG);
            float targetPosRad = maxRad;
            float speedRadS    = deg2rad(TARGET_SPEED_DEG_S);
            int   direction    = -1;

            float sweepRange            = maxRad - minRad;
            float totalDistanceToTravel = 4.0f * sweepRange;
            float distanceTraveled      = 0.0f;

            std::cout << "Sweeping from " << SWEEP_MIN_DEG << " to " << SWEEP_MAX_DEG
                      << " degrees...\n";

            while (distanceTraveled < totalDistanceToTravel)
            {
                auto  currentTime = std::chrono::steady_clock::now();
                float dt          = std::chrono::duration<float>(currentTime - lastTime).count();
                lastTime          = currentTime;
                float elapsedTime = std::chrono::duration<float>(currentTime - startTime).count();

                float step = direction * speedRadS * dt;
                targetPosRad += step;
                distanceTraveled += std::abs(step);

                if (targetPosRad > maxRad)
                {
                    targetPosRad = maxRad;
                    direction    = -1;
                }
                else if (targetPosRad < minRad)
                {
                    targetPosRad = minRad;
                    direction    = 1;
                }

                float currentPos    = md.getPosition().first;
                float currentVel    = md.getVelocity().first;
                
                constexpr float KT = 1.0f;
                constexpr float KT_SCALE = 1.0f / KT;
                float currentTorque = md.getTorque().first * KT_SCALE;
                float weightTorque = MASS_KG * GRAVITY * ROD_LEN_M;
                float rodTorque    = ROD_MASS_KG * GRAVITY * ROD_CG_M;
                float refTorque    = FF_DIR * (weightTorque + rodTorque) * std::cos(targetPosRad);

                md.setTargetPosition(targetPosRad);
                md.setTargetTorque(refTorque * KT);

                csvFile << std::fixed << std::setprecision(6) << elapsedTime << "," << targetPosRad
                        << "," << currentPos << "," << currentVel << "," << currentTorque << ","
                        << refTorque << "\n";

                std::cout << "\rPos: " << std::setprecision(3) << currentPos << " rad | "
                          << "T_est: " << currentTorque << " Nm | "
                          << "T_ref: " << refTorque << " Nm    " << std::flush;

                std::this_thread::sleep_for(10ms);
            }
            std::cout << "\nTrial complete. Data saved to " << filename << "\n";

            std::cout << "Driving arm down to +90 degrees...\n";
            float dropStartPos = md.getPosition().first;
            float dropEndPos   = RESTING_POS_RAD;
            int   dropSteps    = 300;

            for (int i = 0; i <= dropSteps; ++i)
            {
                float t   = (float)i / dropSteps;
                float s_t = smoothStep(t);

                float interpTarget = dropStartPos + s_t * (dropEndPos - dropStartPos);
                float refTorque = FF_DIR * MASS_KG * GRAVITY * ROD_LEN_M * std::cos(interpTarget);

                md.setTargetPosition(interpTarget);
                md.setTargetTorque(refTorque);

                std::this_thread::sleep_for(10ms);
            }
            std::cout << "Load is resting safely.\n";
        }
        std::cout << "\n=================================================\n";
        std::cout << " ALL TRIALS COMPLETED SUCCESSFULLY\n";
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