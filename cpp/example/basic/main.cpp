/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <iostream>
#include <unistd.h>
#include <thread>
#include "egf_api.h"


void EgfApiThread(EGF::EgfApi& api)
{
    std::cout << "EGF API Thread Started" << std::endl;

    while (true) {
        api.connector.handler();
    }
}

void egfApiCallback(const std::string_view header, const std::string_view payload)
{
    std::cout << "[EGF->GUI]" << header << ":" << payload << std::endl;
}

void egfConnectorRawCallback(const std::string_view msg)
{
    std::cout << "[EGF->GUI][RAW]" << msg << std::endl;
}

int main()
{
    EGF::EgfApi egf_api(
        EGF::EgfProcess::Config {
            .work_dir = "/dcc_demo/dm-eiq-genai-flow-demonstrator",
            .prg_name = "/dcc_demo/.venv/bin/python3",
            .prg_args = "eiq_genai_flow.py -i chat_interface",
            .lockfile = "/tmp/egf_process.lock",
        },
        EGF::EgfConnector::Config::getDefault()
    );

    egf_api.connector.registerCallback(egfApiCallback);
    egf_api.connector.registerRawCallback(egfConnectorRawCallback);
    egf_api.connector.connect();
    if (egf_api.process.start() < 0) {
        std::cout << "Failed to start EGF." << std::endl;
        return -1;
    }

    auto egf_api_thread = std::thread(EgfApiThread, std::ref(egf_api));

    egf_api_thread.detach();

    while(1) {
        std::string cmd;
        std::getline(std::cin, cmd);
        if (cmd == "start")
            egf_api.process.start();
        else if (cmd == "stop")
            egf_api.process.stop();
        else if (cmd == "exit")
            break;
        else {
            std::cout << "[GUI->EGF] " << cmd << std::endl;
            egf_api.connector.sendCommand(cmd);
        }
    }

    return 0;
}