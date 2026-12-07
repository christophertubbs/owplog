//
// Created by christopher.tubbs on 6/1/26.
//
#include <unistd.h>
#include <source_location>

#include "owplog/system_io/capture.h"
#include "owplog/system_io/descriptor.h"
#include "owplog/concepts.h"
#include "owplog/formatters/formatters.h"

namespace owplog::system_io {
    /** Ensure capture is stopped during destruction. */
    template<concepts::LoggerLike L>
    LogIOCapture<L>::~LogIOCapture() {
        this->stop();
    }

    /**
     * @brief Start capture threads for selected streams.
     * @param capture_stdout Whether stdout should be captured.
     * @param capture_stderr Whether stderr should be captured.
     * @return True on success.
     */
    template<concepts::LoggerLike L>
    bool LogIOCapture<L>::start(const bool capture_stdout, const bool capture_stderr) {
        if (this->running_) {
            return false;
        }

        // stdout capture success indicator (or trivially true when disabled).
        const bool stdout_ok = !capture_stdout || listen_to_stream(
            stdout_state_,
            stdout,
            LogOrigin::CapturedStdout,
            "stdout"
        );
        // stderr capture success indicator (or trivially true when disabled).
        const bool stderr_ok = !capture_stderr || listen_to_stream(
            stderr_state_,
            stderr,
            LogOrigin::CapturedStderr,
            "stderr"
        );
        if (!stdout_ok || !stderr_ok) {
            stop();
            return false;
        }

        this->running_ = true;
        return true;
    }

    /**
     * @brief Stop capture threads and restore original descriptors.
     */
    template<concepts::LoggerLike L>
    void LogIOCapture<L>::stop() {
        this->stop_listening(this->stdout_state_);
        this->stop_listening(this->stderr_state_);
        this->running_ = false;
    }

    /**
     * @brief Start redirection for one stream.
     * @param state Mutable stream state slot.
     * @param stream C stdio stream pointer.
     * @param origin Origin metadata for forwarded records.
     * @param label Logger name for forwarded records.
     * @return True on success.
     */
    template<concepts::LoggerLike L>
    bool LogIOCapture<L>::listen_to_stream(
        StreamState& state,
        FILE* stream,
        const LogOrigin origin,
        std::string label
    ) const {
        state.origin = origin;
        state.label = std::move(label);
        state.stream_level = state.origin == LogOrigin::CapturedStdout ? LogLevel::Info : LogLevel::Error;

        if (state.active) {
            return false;
        }

        // File descriptor associated with FILE* stream.
        const DescriptorResult original_writer_fd = get_stream_file_descriptor(stream);
        original_writer_fd.throw_if_failed();

        std::fflush(stream);

        // Saved copy used to restore the original stream on stop.
        const DescriptorResult alternate_writer_fd = duplicate_file_descriptor(original_writer_fd);
        alternate_writer_fd.throw_if_failed();

        // Pipe descriptors used for stream redirection.
        int pipe_fds[2] = {-1, -1};
        const OperationResult pipe_created = create_pipe(pipe_fds);
        if (not pipe_created) {
            fprintf(
                stderr,
                "Pipes couldn't be created: %s. Closing the original file descriptor: %d\n",
                pipe_created.error_message().c_str(),
                alternate_writer_fd.descriptor()
            );
            const OperationResult close_result = close_file_descriptor(alternate_writer_fd);
            close_result.throw_if_failed();
            return false;
        }

        const int new_reader_fd = pipe_fds[0];
        const int new_writer_fd = pipe_fds[1];

        // Make the content that would have been written to the original writer write to the new one
        //
        //  If the original writer was to STDOUT, anything written to STDOUT/std::cout anywhere in the application
        //      will be written to this new writer instead
        //  If the original writer was to STDERR, anything written to STDERR/std::cerr anywhere in the application
        //      will be written to this new writer instead
        const OperationResult second_pipe_redirected = redirect_file_descriptor(
            new_writer_fd,
            original_writer_fd
        );

        // at this point nothing is really touching the given stream. If it's stderr, whoopsies, no more communication
        if (not second_pipe_redirected) {
            // If you're here, it is because something broke
            const OperationResult duplication_close_status = close_file_descriptor(alternate_writer_fd);
            const OperationResult new_reader_close_status = close_file_descriptor(new_reader_fd);
            const OperationResult new_writer_close_status = close_file_descriptor(new_writer_fd);

            std::ostringstream error_message_builder;
            error_message_builder << second_pipe_redirected.error_message();

            if (not duplication_close_status) {
                error_message_builder << ", " << duplication_close_status.error_message();
            }

            if (not new_reader_close_status) {
                error_message_builder << ", " << new_reader_close_status.error_message();
            }

            if (not new_writer_close_status) {
                error_message_builder << ", " << new_writer_close_status.error_message();
            }

            THROW_RUNTIME_ERROR(error_message_builder.str());
        }

        // Parent process only needs read side after descriptor replacement.
        const OperationResult writer_close_status = close_file_descriptor(new_writer_fd);

        if (not writer_close_status) {
            this->bus_.warning(
                "Could not close a new writer file descriptor: " + writer_close_status.error_message()
            );
        }

        state.original_destination_descriptor = alternate_writer_fd;
        state.capture_descriptor = pipe_fds[0];
        state.stream_descriptor = original_writer_fd;

        // Reader thread drains pipe and forwards line-delimited records.
        state.reader = std::thread([this, &state] {
            // TODO: Should pending text be a part of stream state so that it is available after the closeout of the thread?
            // Buffered partial line bytes that span read chunks.
            std::string pending;
            constexpr size_t buffer_size = 256;
            // Scratch buffer used for fd reads.
            char buffer[buffer_size];

            while (true) {
                // Number of bytes read from pipe. 0 indicates EOF, meaning no need to read as nothing
                // else will ever be read
                const ReadResult data_read = read_descriptor_into_buffer(state.capture_descriptor, buffer, buffer_size);
                if (data_read <= 0) {
                    break;
                }

                const std::size_t amount_of_bytes_read = data_read.amount_read();

                // Write all data that was intercepted into the file descriptor they actually intended to write to
                write(state.original_destination_descriptor, buffer, amount_of_bytes_read);
                pending.append(buffer, amount_of_bytes_read);

                // Scan pending buffer for newline-delimited complete lines.
                std::size_t search_starting_position = 0;
                while (true) {
                    // Index of next newline in pending buffer.
                    const std::size_t newline_position = pending.find('\n', search_starting_position);

                    // If another newline character can't be found, remove everything that has already been read from
                    //      the pending string and continue polling for new messages. Text that was not printed will
                    //      remain in the buffer.
                    if (newline_position == std::string::npos) {
                        pending.erase(0, search_starting_position);
                        break;
                    }
                    // Completed line text excluding delimiter.
                    const std::string line = pending.substr(
                        search_starting_position,
                        newline_position - search_starting_position
                    );
                    if (!line.empty()) {
                        this->bus_.log(
                            state.stream_level,
                            state.label,
                            line,
                            {},
                            state.origin
                        );
                    }
                    search_starting_position = newline_position + 1;
                }
            }

            // Flush trailing non-newline text as final record.
            if (!pending.empty()) {
                this->bus_.log(
                    state.stream_level,
                    state.label,
                    pending,
                    {},
                    state.origin
                );
            }

            const OperationResult reader_close_status = close_file_descriptor(state.capture_descriptor);
            if (not reader_close_status) {
                this->bus_.error(reader_close_status.error_message());
            }
            state.capture_descriptor = -1;
        });

        state.active = true;
        return true;
    }


    /**
     * @brief Stop one stream redirection and restore original descriptor.
     * @param state Mutable stream state slot.
     */
    template<concepts::LoggerLike L>
    void LogIOCapture<L>::stop_listening(StreamState& state) const {
        if (!state.active) {
            return;
        }

        // Flush redirected stream before restoring original descriptor.
        std::fflush(state.stream_descriptor == get_stream_file_descriptor(stdout) ? stdout : stderr);
        const OperationResult descriptor_restoration_result = redirect_file_descriptor(
            state.original_destination_descriptor,
            state.stream_descriptor
        );

        if (state.reader.joinable()) {
            state.reader.join();
        }

        const OperationResult original_writer_closed = close_file_descriptor(state.original_destination_descriptor);
        if (not original_writer_closed) {
            this->bus_.warning(
                "Could not close file descriptor " + std::to_string(state.original_destination_descriptor) + ": "
                    + original_writer_closed.error_message()
            );
        }
        state.original_destination_descriptor = -1;
        state.active = false;
    }
}