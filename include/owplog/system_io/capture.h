//
// Created by christopher.tubbs on 12/2/26.
//

#ifndef OWPLOG_CAPTURES_H
#define OWPLOG_CAPTURES_H
#include <ostream>
#include <atomic>
#include <thread>

#include "owplog/log_level.hpp"
#include "owplog/log_record.hpp"
#include "owplog/concepts.h"

namespace owplog::system_io {
    /** Per-stream redirection state. */
    struct StreamState {
        /** True when this stream redirection is active. */
        bool active = false;
        /** A file descriptor saved before redirection. This and write_descriptor get switched in order to redirect message flow */
        int original_destination_descriptor = -1;
        /** Read-side file descriptor for capture pipe. */
        int capture_descriptor = -1;
        /** Target descriptor being redirected (stdout/stderr). */
        int stream_descriptor = -1;
        /** Reader thread consuming redirected bytes. */
        std::thread reader;
        /** Origin metadata attached to captured records. */
        LogOrigin origin = LogOrigin::Application;
        /** Logger name for captured messages. */
        std::string label;
        /** What level to log this message as **/
        LogLevel stream_level = LogLevel::Info;
    };

    template<concepts::LoggerLike L>
    class LogIOCapture {
        public:
            /**
             * @brief Construct capture helper.
             * @param bus The bus that will be capturing IO information
             */
            explicit LogIOCapture(L& bus) : bus_(bus), running_(false) {}

            /** Ensure capture is stopped during destruction. */
            virtual ~LogIOCapture();

            /**
             * @brief Start capture threads for selected streams.
             * @param capture_stdout Whether stdout should be captured.
             * @param capture_stderr Whether stderr should be captured.
             * @return True on success.
             */
            bool start(bool capture_stdout, bool capture_stderr);

            /**
             * @brief Stop capture threads and restore original descriptors.
             */
            void stop();

            /**
             * @brief Query capture active state.
             * @return True when capture helper is running.
             */
            [[nodiscard]] bool active() const {
                return running_;
            }

            [[nodiscard]]
            virtual std::string to_string() const noexcept {
                std::ostringstream message_builder;
                if (this->running_) {
                    message_builder << "[ACTIVE] ";
                } else {
                    message_builder << "[NOT ACTIVE] ";
                }
                message_builder << "Directing STDOUT to File " << this->stdout_state_.stream_descriptor;
                message_builder << " and STDERR to File " << this->stderr_state_.stream_descriptor;
                return message_builder.str();
            }

            [[nodiscard]]
            int get_stdout_write_descriptor() const noexcept {
                return this->stdout_state_.original_destination_descriptor;
            }

            [[nodiscard]]
            int get_stderr_write_descriptor() const noexcept {
                return this->stderr_state_.original_destination_descriptor;
            }
    private:

        /**
         * @brief Start redirection for one stream.
         * @param state Mutable stream state slot.
         * @param stream C stdio stream pointer.
         * @param origin Origin metadata for forwarded records.
         * @param label Logger name for forwarded records.
         * @return True on success.
         */
        bool listen_to_stream(StreamState& state, FILE* stream, LogOrigin origin, std::string label) const;

        /**
         * @brief Stop one stream redirection and restore original descriptor.
         * @param state Mutable stream state slot.
         */
        void stop_listening(StreamState& state) const;

        /** Logger used to emit captured lines. */
        L& bus_;

        /** Atomic running flag for quick active checks. */
        std::atomic<bool> running_;
        /** State for stdout capture path. */
        StreamState stdout_state_;
        /** State for stderr capture path. */
        StreamState stderr_state_;
    };
}
#endif //OWPLOG_CAPTURES_H
