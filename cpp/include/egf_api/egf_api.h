/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#ifndef __EGF_API_H
#define __EGF_API_H


#include <functional>
#include <iostream>
#include <mqueue.h>
#include <memory>
#include <string>
#include <queue>
#include <set>


namespace EGF {

struct Signal {
    static constexpr std::string_view
        CONNECT     = "<con>",
        DISCONNECT  = "<dis>",
        END         = "<end>";
};

struct Header {
    /* EGF default header */
    static constexpr std::string_view
        RESPONSE         = "RSP",
        COMMAND          = "CMD",
        WAKEWORD         = "WWD",
        VIT_START        = "VIS",
        QUESTION         = "QST",
        CONNECT          = "CON",
        DISCONNECT       = "DIS",
        TTS_HAS_FINISH   = "THF";
};

class EgfProcess {
public:
    struct Config {
        std::string
            work_dir,
            prg_name,
            prg_args,
            lockfile;

        static const Config &getDefault() {
            static const Config ret = {
                .work_dir = "/dcc_demo/dm-eiq-genai-flow-demonstrator",
                .prg_name = "/dcc_demo/.venv/bin/python3",
                .prg_args = "eiq_genai_flow.py -i chat_interface",
                .lockfile = "/tmp/egf_process.lock"
            };
            return ret;
        }
    };

    EgfProcess(Config const &_config);
    EgfProcess(Config &&_config);
    EgfProcess(EgfProcess const &other) = delete;
    EgfProcess(EgfProcess &&other) = delete;
    ~EgfProcess(void);

    int start(void);
    int stop(void);
    int isStarted(void);
    int getPid(void) const;

private:
    Config const config;
    int pid;
};

class EgfConnector {
public:

    struct Config {
        std::string
            mq_name_to_egf,
            mq_name_from_egf;
        __syscall_slong_t
            mq_maxmsg,
            mq_msgsize,
            mq_flags;
        int
            mq_recv_timeout_ms,
            mq_send_timeout_ms;


        static const Config &getDefault() {
            static const Config ret = {
                .mq_name_to_egf     = "/gui_to_egf",
                .mq_name_from_egf   = "/egf_to_gui",
                .mq_maxmsg          = 10,
                .mq_msgsize         = 1024,
                .mq_flags           = 0,
                .mq_recv_timeout_ms = 10,
                .mq_send_timeout_ms = 10
            };
            return ret;
        }
    };

    // Callback function type for handling different EGF API events
    typedef std::function<void(std::string_view const &, std::string_view const &)> egf_cb_typedef;
    typedef std::function<void(std::string_view const &)> egf_raw_cb_typedef;

    EgfConnector(Config const &_config);
    EgfConnector(Config &&_config);
    EgfConnector(EgfConnector const &other) = delete;
    EgfConnector(EgfConnector &&other) = delete;
    ~EgfConnector(void);

    int connect(void);
    void disconnect(void);
    void handler(void);
    void subscribeHeader(std::string header);
    void registerRawCallback(egf_raw_cb_typedef raw_cb);
    void registerCallback(egf_cb_typedef cb);
    void sendCommand(std::string cmd);
    bool isSendQueueEmpty(void) const;

private:
    int calculateRelativeTimeout(struct timespec* abs_timeout, int milliseconds);
    Config const config;
    mqd_t mq_to_egf;
    mqd_t mq_from_egf;
    std::unique_ptr<char[]> receive_buffer;
    std::queue<std::string> q_send;
    // std::less<> enables heterogeneous lookup so handler() can still
    // find() with a string_view without allocating.
    std::set<std::string, std::less<>> sub_header;
    egf_cb_typedef callback;
    egf_raw_cb_typedef raw_callback;
};

class EgfApi {
public:
    EgfApi(EgfProcess::Config const &processConfig, EgfConnector::Config const &connectorConfig);
    EgfConnector connector;
    EgfProcess process;
};

} // namespace EGF

#endif
