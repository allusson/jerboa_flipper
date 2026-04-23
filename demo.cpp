#include <iostream>
#include <chrono>
#include <thread>
#include <cmath>
#include <iomanip>
#include <string>
#include <fstream>
#include <fcntl.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include "candlelib.hpp"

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

int main()
{
    signal(SIGPIPE, SIG_IGN);  // prevent exit on broken pipe

    int                server_fd, client_socket = -1;
    struct sockaddr_in address{};
    int                port = 5599;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt   = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port        = htons(port);

    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 1);

    set_nonblocking(server_fd);
    set_nonblocking(STDIN_FILENO);
    std::cerr << "Server running on port " << port << "\n";
    std::cerr << "Press ENTER to flip 180 degrees.\n";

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

    try
    {
        md.zero();
        md.setMotionMode(mab::MdMode_E::IMPEDANCE);
        md.enable();

        constexpr int   numSteps = 100;
        constexpr float stepSize = M_PI / numSteps;

        float targetPosition   = 0.0f;  // where we ultimately want to be
        float commandedPosition = 0.0f; // what we actually send (ramped)

        auto   startTime = std::chrono::steady_clock::now();
        double buffer[3] = {0, 0, 0};

        while (true)
        {
            // Accept client (non-blocking)
            if (client_socket < 0)
            {
                socklen_t addrlen = sizeof(address);
                client_socket     = accept(server_fd, (struct sockaddr*)&address, &addrlen);
                if (client_socket >= 0)
                {
                    std::cerr << "Client connected!\n";
                    set_nonblocking(client_socket);
                }
            }

            // Flip 180 degrees on ENTER (repeatable)
            if (enter_pressed())
            {
                targetPosition += M_PI;
                std::cerr << "Flip! Target = " << targetPosition << " rad\n";
            }

            // Ramp commanded position toward target to avoid jolts
            if (commandedPosition < targetPosition)
                commandedPosition = std::min(commandedPosition + stepSize, targetPosition);
            else if (commandedPosition > targetPosition)
                commandedPosition = std::max(commandedPosition - stepSize, targetPosition);

            md.setTargetPosition(commandedPosition);

            float currentTorque = md.getTorque().first;
            float currentPos    = md.getPosition().first;

            auto  currentTime = std::chrono::steady_clock::now();
            float elapsedTime = std::chrono::duration<float>(currentTime - startTime).count();

            buffer[0] = (double)elapsedTime;
            buffer[1] = (double)currentPos;
            buffer[2] = (double)currentTorque;

            if (client_socket >= 0)
            {
                ssize_t sent = send(client_socket, buffer, 3 * sizeof(double), MSG_NOSIGNAL);
                if (sent <= 0)
                {
                    std::cerr << "Client disconnected\n";
                    close(client_socket);
                    client_socket = -1;
                }
            }

            usleep(10'000);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
    }

    md.disable();
    mab::detachCandle(candle);
    if (client_socket >= 0) close(client_socket);
    close(server_fd);
    return EXIT_SUCCESS;
}
