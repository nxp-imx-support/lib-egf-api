/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <unistd.h>
#include <ctime>
#include <fstream>
#include <memory>
#include <filesystem>
#include "egf_api.h"


namespace EGF
{


#define MSG_HEADER_LEN          (3)
#define MSG_PAYLOAD_OFFSET      (4)


/**
 * @brief Constructs an EgfProcess object with the given configuration
 *
 * Initializes a new EgfProcess instance using the provided configuration
 * settings and sets the initial process ID to 0.
 *
 * @param _config The configuration settings for the EGF process
 */
EgfProcess::EgfProcess(EgfProcess::Config const &_config) :
    config(_config), pid(0)
{
}

/**
 * @brief Constructs an EgfProcess object with the given configuration
 *
 * Initializes a new EgfProcess instance using the provided configuration
 * settings and sets the initial process ID to 0.
 *
 * @param _config The configuration settings for the EGF process
 */
EgfProcess::EgfProcess(EgfProcess::Config &&_config) :
    config(std::move(_config)), pid(0)
{
}

/**
 * @brief Destructs an EgfProcess object
 */
EgfProcess::~EgfProcess(void)
{
}

/**
 * @brief Starts the EGF process
 *
 * Attempts to start the EGF process by first checking if it is already running
 * by examining the lockfile. If the process is already running, returns the
 * existing PID. Otherwise, launches a new process using the configured program
 * name and arguments, creates a lockfile with the new PID, and detaches the
 * process to run in the background.
 *
 * @return The process ID of the started or existing EGF process, or -1 on failure
 */
int EgfProcess::start(void)
{
    std::string cmd;
    int existing_pid = 0;

    //check if the process is running background
    if (std::filesystem::exists(this->config.lockfile)) {
        std::ifstream lock(this->config.lockfile);
        lock >> existing_pid;
        lock.close();
    }

    if (existing_pid) {
        this->pid = existing_pid;
        return this->pid;
    }

    if (!std::filesystem::exists(this->config.prg_name))
        return -1;

    cmd = this->config.prg_name + " " + this->config.prg_args;
    try {
        pid_t child_pid = fork();

        if (child_pid < 0) {
            //Fork failed
            this->pid = -1;
            return -1;
        }

        if (child_pid == 0) {
            //Change working directory
            if (!this->config.work_dir.empty()) {
                if (chdir(this->config.work_dir.c_str()) != 0) {
                    _exit(1);
                }
            }

            //Redirect stdout to /dev/null
            int null_fd = open("/dev/null", O_WRONLY);
            if (null_fd >= 0) {
                dup2(null_fd, STDOUT_FILENO);
                close(null_fd);
            }

            //Parse command and arguments
            std::vector<std::string> args;
            args.push_back(this->config.prg_name);

            if (!this->config.prg_args.empty()) {
                std::istringstream iss(this->config.prg_args);
                std::string arg;
                while (iss >> arg) {
                    args.push_back(arg);
                }
            }

            //Convert to char* array for execv
            std::vector<char*> argv;
            for (auto& arg : args) {
                argv.push_back(const_cast<char*>(arg.c_str()));
            }
            argv.push_back(nullptr);

            // Execute the program
            execv(this->config.prg_name.c_str(), argv.data());

            // If execv returns, it failed
            _exit(1);
        }

        // Parent process
        this->pid = child_pid;

        // Create lock file with PID
        std::ofstream lock(this->config.lockfile);
        lock << this->pid;
        lock.close();

    } catch (std::exception & exc) {
        std::cout << exc.what() << std::endl;
        this->pid = -1;
    }

    return this->pid;
}

/**
 * @brief Gets the process ID of the EGF process
 *
 * Returns the PID of the currently running EGF process, or 0 if the
 * process has not been started or has been stopped.
 *
 * @return The process ID of the EGF process, or 0 if not running
 */
int EgfProcess::getPid(void) const
{
    return this->pid;
}

/**
 * @brief Stops the EGF process if it is currently running
 *
 * Terminates the EGF process by sending a kill signal to all processes
 * matching the program name. If successful, removes the lockfile and
 * resets the internal PID to 0.
 *
 * @return The return value from the system kill command on success, -1 on failure
 */
int EgfProcess::stop(void)
{
    std::error_code ec;
    int ret = -1;

    if (this->pid <= 0)
        goto end;

    if (std::filesystem::exists(this->config.lockfile)) {
        std::string cmd = "pkill -f '" + this->config.prg_name + "'";
        ret = system(cmd.c_str());

        // Remove lock file
        std::filesystem::remove(this->config.lockfile);

        this->pid = 0;
    }

end:
    return ret;
}

/**
 * @brief Checks if the EGF process is currently running
 *
 * Determines whether the EGF process has been started by checking for the
 * existence of the lockfile associated with the process.
 *
 * @return 1 if the process is running (lockfile exists), 0 otherwise
 */
int EgfProcess::isStarted(void)
{
    return std::filesystem::exists(this->config.lockfile);
}

/**
 * @brief Constructs an EgfConnector instance with the given configuration
 *
 * Initializes the EGF connector with the provided configuration settings,
 * sets message queue descriptors to 0, and subscribes to the default set
 * of message headers (RESPONSE, COMMAND, WAKEWORD, VIT_START, QUESTION,
 * CONNECT, DISCONNECT, TTS_HAS_FINISH).
 *
 * @param _config Configuration settings for the EGF connector
 */
EgfConnector::EgfConnector(EgfConnector::Config const &_config):
    config(_config),
    mq_to_egf(0),
    mq_from_egf(0),
    sub_header({
        std::string(Header::RESPONSE),
        std::string(Header::COMMAND),
        std::string(Header::WAKEWORD),
        std::string(Header::VIT_START),
        std::string(Header::QUESTION),
        std::string(Header::CONNECT),
        std::string(Header::DISCONNECT),
        std::string(Header::TTS_HAS_FINISH)
    })
{
    receive_buffer = std::make_unique<char[]>(this->config.mq_msgsize);
}

/**
 * @brief Constructs an EgfConnector instance with the given configuration
 *
 * Initializes the EGF connector with the provided configuration settings,
 * sets message queue descriptors to 0, and subscribes to the default set
 * of message headers (RESPONSE, COMMAND, WAKEWORD, VIT_START, QUESTION,
 * CONNECT, DISCONNECT, TTS_HAS_FINISH).
 *
 * @param _config Configuration settings for the EGF connector
 */
EgfConnector::EgfConnector(EgfConnector::Config &&_config):
    config(std::move(_config)),
    mq_to_egf(0),
    mq_from_egf(0),
    sub_header({
        std::string(Header::RESPONSE),
        std::string(Header::COMMAND),
        std::string(Header::WAKEWORD),
        std::string(Header::VIT_START),
        std::string(Header::QUESTION),
        std::string(Header::CONNECT),
        std::string(Header::DISCONNECT),
        std::string(Header::TTS_HAS_FINISH)
    })
{
    receive_buffer = std::make_unique<char[]>(this->config.mq_msgsize);
}

/**
 * @brief Destruct an EgfConnector instance
 */
EgfConnector::~EgfConnector(void)
{
    this->disconnect();
}

/**
 * @brief Establishes connection to EGF by opening message queues
 *
 * Opens two POSIX message queues for bidirectional communication with EGF:
 * one for receiving messages from EGF and one for sending messages to EGF.
 * The message queues are created with the configured attributes and permissions.
 *
 * @return 0 on success, -1 on failure
 */
int EgfConnector::connect(void)
{
    int ret = 0;
    const struct mq_attr attr = {
        .mq_flags   = this->config.mq_flags,
        .mq_maxmsg  = this->config.mq_maxmsg,
        .mq_msgsize = this->config.mq_msgsize,
        .mq_curmsgs = 0
    };

    auto mq_closer_fn = [&ret](mqd_t *mqd) {
        if (ret && mqd && *mqd > 0) {
            mq_close(*mqd);
            *mqd = 0;
        }
    };
    std::unique_ptr<mqd_t, decltype(mq_closer_fn)>
        mq_from_egf_closer(&this->mq_from_egf, mq_closer_fn);
    std::unique_ptr<mqd_t, decltype(mq_closer_fn)>
        mq_to_egf_closer(&this->mq_to_egf, mq_closer_fn);

    this->mq_from_egf = mq_open(this->config.mq_name_from_egf.c_str(),
                                O_RDONLY, 0666, nullptr);
    if (this->mq_from_egf <= 0) {
        ret = -1;
        return ret;
    }
    mq_setattr(this->mq_from_egf, &attr, nullptr);

    this->mq_to_egf = mq_open(this->config.mq_name_to_egf.c_str(),
                                O_WRONLY, 0666, nullptr);
    if (this->mq_to_egf <= 0) {
        ret = -1;
        return ret;
    }
    mq_setattr(this->mq_to_egf, &attr, nullptr);

    return ret;
}

/**
 * @brief Disconnects from EGF by closing message queues
 *
 * Closes both POSIX message queues used for communication with EGF
 * (receive and send queues) and resets the queue descriptors to 0.
 */
void EgfConnector::disconnect(void)
{
    if (this->mq_from_egf)
        mq_close(this->mq_from_egf);

    if (this->mq_to_egf)
        mq_close(this->mq_to_egf);

    this->mq_from_egf = 0;
    this->mq_to_egf = 0;
}

/**
 * @brief Main handler for processing EGF message queue communication
 *
 * Handles both sending queued commands to EGF and receiving messages from EGF.
 * Processes the send queue by transmitting pending commands, then receives
 * incoming messages and dispatches them to registered callbacks based on
 * message headers and subscriptions.
 */
void EgfConnector::handler(void)
{
    struct timespec abs_timeout;

    //handle send command queue
    if (!this->q_send.empty()) {
        auto cmd = this->q_send.front();
        this->calculateRelativeTimeout(&abs_timeout, this->config.mq_send_timeout_ms);
        if (0 == mq_timedsend(this->mq_to_egf, (const char*)cmd.c_str(), cmd.length(), 0, &abs_timeout))
            this->q_send.pop();
    }

    this->calculateRelativeTimeout(&abs_timeout, this->config.mq_recv_timeout_ms);
    ssize_t len = mq_timedreceive(this->mq_from_egf, receive_buffer.get(), this->config.mq_msgsize, NULL, &abs_timeout);
    if (len < MSG_HEADER_LEN)
        return;

    std::string_view raw_msg = std::string_view(receive_buffer.get(), len);

    if (this->raw_callback)
        this->raw_callback(raw_msg);

    if (this->callback) {
        std::string_view
            header = raw_msg.substr(0, MSG_HEADER_LEN),
            payload= raw_msg.substr(MSG_PAYLOAD_OFFSET, len);
        if (this->sub_header.find(header) != this->sub_header.end()) {
            this->callback(header, payload);
        }
    }
}

/**
 * @brief Check if the send command queue is empty
 *
 * @return true if the send queue is empty, false otherwise
 */
bool EgfConnector::isSendQueueEmpty(void) const
{
    return this->q_send.empty();
}

/**
 * @brief: Subscribe to messages with a specific header.
 * @args:
 *  header: Message header string to subscribe to
 */
void EgfConnector::subscribeHeader(std::string header)
{
    this->sub_header.insert(header);
}

/**
 * @brief Register a raw callback function to receive all messages
 *
 * @param raw_cb The raw callback function to register
 */
void EgfConnector::registerRawCallback(egf_raw_cb_typedef raw_cb)
{
    this->raw_callback = raw_cb;
}


/**
 * @brief Register a callback function to receive messages with subscribed headers
 *
 * @param cb The callback function to register
 */
void EgfConnector::registerCallback(egf_cb_typedef cb)
{
    this->callback = cb;
}

/**
 * @brief Send a command to the EGF process
 *
 * @param cmd The command string to send
 */
void EgfConnector::sendCommand(std::string cmd)
{
    q_send.push(cmd);
}

/**
 * @brief Calculate an absolute timeout from a relative timeout in milliseconds
 *
 * @param abs_timeout Pointer to timespec structure to store the absolute timeout
 * @param milliseconds Relative timeout in milliseconds
 * @return 0 on success, -1 on failure
 */
int EgfConnector::calculateRelativeTimeout(timespec *abs_timeout, int milliseconds)
{
    if (clock_gettime(CLOCK_REALTIME, abs_timeout) == -1)
        return -1;

    long seconds = milliseconds / 1000;
    long nanoseconds = (milliseconds % 1000) * 1000000;

    abs_timeout->tv_sec += seconds;
    abs_timeout->tv_nsec += nanoseconds;

    if (abs_timeout->tv_nsec >= 1000000000) {
        abs_timeout->tv_sec++;
        abs_timeout->tv_nsec -= 1000000000;
    }

    return 0;
}

/**
 * @brief Construct a new EgfApi object
 *
 * @param processConfig Configuration for the EGF process
 * @param connectorConfig Configuration for the EGF connector
 */
EgfApi::EgfApi(EgfProcess::Config const &processConfig, EgfConnector::Config const &connectorConfig)
    : connector(connectorConfig), process(processConfig)
{
}

} // namespace EGF
