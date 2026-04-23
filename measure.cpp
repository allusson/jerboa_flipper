#include <iostream>
#include <chrono>
#include <thread>
#include <cmath>
#include <iomanip>
#include <string>
#include <fstream>
#include <sstream>
#include <ctime>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include "candlelib.hpp"

struct Sample
{
    double t;
    float  position;
    float  torque;
};

static volatile std::sig_atomic_t g_run = 1;
static void                       handle_sigint(int) { g_run = 0; }

using namespace std::chrono_literals;

int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

bool enter_pressed()
{
    char    buf[256];
    bool    pressed = false;
    ssize_t n;
    while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0)
    {
        for (ssize_t i = 0; i < n; i++)
            if (buf[i] == '\n') pressed = true;
    }
    return pressed;
}

std::string make_filename()
{
    auto        now    = std::chrono::system_clock::now();
    std::time_t tt     = std::chrono::system_clock::to_time_t(now);
    std::tm     tm_buf = *std::localtime(&tt);

    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y%m%d-%H%M") << "-TorqueMeasurement.csv";
    return oss.str();
}

int main()
{
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, handle_sigint);

    set_nonblocking(STDIN_FILENO);
    std::cerr << "Press ENTER to flip 180 degrees. Ctrl+C to stop.\n";

    std::string   filename = make_filename();
    std::ofstream csv(filename);
    if (!csv.is_open())
    {
        std::cerr << "Failed to open " << filename << " for writing\n";
        return 1;
    }
    csv << "time,position,torque\n";
    csv << std::fixed << std::setprecision(6);
    std::cerr << "Logging to " << filename << "\n";

    // ---- Motor setup ----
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

    mab::MDRegisters_S  regs;
    std::vector<Sample> samples;
    samples.reserve(200'000);

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        constexpr int   numSteps = 200;
        constexpr float stepSize = M_PI / numSteps;

        float targetPosition    = 0.0f;
        float commandedPosition = 0.0f;

        auto startTime = std::chrono::steady_clock::now();

        while (g_run)
        {
            if (enter_pressed())
            {
                targetPosition += M_PI;
                std::cerr << "Flip! Target = " << targetPosition << " rad\n";
            }

            if (commandedPosition < targetPosition)
                commandedPosition = std::min(commandedPosition + stepSize, targetPosition);
            else if (commandedPosition > targetPosition)
                commandedPosition = std::max(commandedPosition - stepSize, targetPosition);

            md.setTargetPosition(commandedPosition);

            if (md.readRegisters(regs.mainEncoderPosition, regs.motorTorque) !=
                mab::MD::Error_t::OK)
                continue;

            auto   currentTime = std::chrono::steady_clock::now();
            double elapsedTime =
                std::chrono::duration<double>(currentTime - startTime).count();

            samples.push_back(
                {elapsedTime, regs.mainEncoderPosition.value, regs.motorTorque.value});
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
    }

    md.disable();
    mab::detachCandle(candle);

    std::cerr << "Flushing " << samples.size() << " samples to " << filename << "...\n";
    for (const auto& s : samples)
        csv << s.t << "," << (double)s.position << "," << (double)s.torque << "\n";
    csv.close();
    return EXIT_SUCCESS;
}
