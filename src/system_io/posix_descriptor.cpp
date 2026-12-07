//
// Created by christopher.tubbs on 12/2/26.
//
#include <unistd.h>

#include "owplog/system_io/descriptor.h"
#include "owplog/formatters/formatters.h"

namespace owplog::system_io {
    [[nodiscard]]
    std::string OperationResult::error_message() const {
        if (this->error_ != 0) {
            return std::system_category().message(this->error_);
        }
        return "";
    }

    void OperationResult::throw_if_failed(
        const std::string_view message,
        const std::source_location source_location
    ) const {
        if (not this->success()) {
            const std::string error_message =
                message.empty()
                    ? this->error_message()
                    : std::string(message);

            utility::throw_error(
                "runtime_error",
                error_message,
                source_location.file_name(),
                static_cast<int>(source_location.line()),
                source_location.function_name(),
                formatters::DEFAULT_PATTERN
            );
        }
    }

    [[nodiscard]]
    bool OperationResult::success() const noexcept {
        return this->error_ == 0;
    }

    [[nodiscard]]
    OperationResult::operator bool() const noexcept {
        return this->success();
    }

    template<typename BR, typename EC> requires std::convertible_to<BR, int> && std::convertible_to<EC, int>
    ReadResult::ReadResult(
        std::string context,
        const BR bytes_read,
        const EC error
    ) : OperationResult(std::move(context)) {
        this->bytes_read_ = bytes_read;
        if (error != 0) {
            this->error_ = error;
        } else if (bytes_read < 0) {
            this->error_ = errno;
        } else {
            this->error_ = 0;
        }
    }

    [[nodiscard]]
    bool ReadResult::encountered_end() const noexcept {
        return this->bytes_read_ == 0 && this->error_ == 0;
    }

    [[nodiscard]]
    bool ReadResult::success() const noexcept {
        return this->bytes_read_ >= 0 && this->error_ == 0;
    }

    [[nodiscard]]
    int ReadResult::amount_read() const noexcept {
        return this->bytes_read_;
    }

    [[nodiscard]]
    ReadResult::operator int() const noexcept {
        return this->amount_read();
    }

    template<typename T> requires std::totally_ordered_with<T, int>
    [[nodiscard]]
    bool ReadResult::operator ==(const T& other) const noexcept {
        return this->amount_read() == other;
    }

    template<typename T> requires std::totally_ordered_with<T, int>
    [[nodiscard]]
    bool ReadResult::operator >(const T& other)  const noexcept {
        return this->amount_read() > other;
    }

    template<typename T> requires std::totally_ordered_with<T, int>
    [[nodiscard]]
    bool ReadResult::operator <=(const T& other) const noexcept {
        return this->amount_read() <= other;
    }

    template<typename T> requires std::totally_ordered_with<T, int>
    [[nodiscard]]
    bool ReadResult::operator <(const T& other) const noexcept {
        return this->amount_read() < other;
    }

    template<typename T> requires std::totally_ordered_with<T, int>
    [[nodiscard]]
    bool ReadResult::operator >=(const T& other) const noexcept {
        return this->amount_read() >= other;
    }

    template<typename O> requires std::convertible_to<O, int>
    DescriptorResult::DescriptorResult(std::string context, const O descriptor) : OperationResult(std::move(context)) {
        this->descriptor_ = descriptor;
        this->error_ = this->descriptor_ < 0 ? errno : 0;
    }

    [[nodiscard]]
    int DescriptorResult::descriptor() const noexcept {
        return this->descriptor_;
    }

    [[nodiscard]]
    DescriptorResult::operator int() const noexcept {
        return this->descriptor_;
    }

    template<typename O> requires std::convertible_to<O, int>
    [[nodiscard]]
    bool DescriptorResult::operator ==(const O& other) const noexcept {
        return static_cast<int>(other) == this->descriptor();
    }

    [[nodiscard]]
    inline DescriptorResult duplicate_file_descriptor(const int file_descriptor) {
        const int new_descriptor = dup(file_descriptor);
        const std::string context = "Duplicating file descriptor " + std::to_string(file_descriptor);
        const int error = new_descriptor == -1 ? errno : 0;
        return {context, new_descriptor, error};
    }

    [[nodiscard]]
    inline OperationResult redirect_file_descriptor(const int source_descriptor, const int descriptor_to_redirect) {
        const int success = dup2(source_descriptor, descriptor_to_redirect);
        const std::string context = "Redirecting descriptor "
            + std::to_string(descriptor_to_redirect)
            + " to operate on the target of descriptor "
            + std::to_string(source_descriptor);
        const int error = success == -1 ? errno : 0;
        return {context, error};
    }

    [[nodiscard]]
    inline OperationResult close_file_descriptor(const int file_descriptor) {
        const int success = close(file_descriptor);
        const std::string context = "Closing file descriptor " + std::to_string(file_descriptor);
        const int error = success != 0 ? errno : 0;
        return {context, error};
    }

    [[nodiscard]]
    inline ReadResult read_descriptor_into_buffer(
        const int file_descriptor,
        void* buffer,
        const unsigned int count,
        const std::size_t maximum_attempts
    ) {
        const std::string context = "Reading up to "
            + std::to_string(count)
            + " characters from file descriptor "
            + std::to_string(file_descriptor)
            + " into a buffer.";

        int error = 0;
        ssize_t amount_read = 0;
        for (std::size_t attempts_so_far = 0; attempts_so_far < maximum_attempts; ++attempts_so_far) {
            amount_read = read(file_descriptor, buffer, count);
            if (amount_read < 0) {
                error = errno;
            } else {
                error = 0;
            }
            if (error != EINTR) {
                break;
            }
        }

        return {context, amount_read, error};
    }

    [[nodiscard]]
    inline OperationResult create_pipe(int (&file_descriptors)[2]) {
        const std::string context = "Creating a new file descriptor pipe";
        const int error_code = pipe(file_descriptors);
        const int error = error_code == 0 ? 0 : errno;
        return {context, error};
    }

    [[nodiscard]]
    inline DescriptorResult get_stream_file_descriptor(FILE* stream) {
        if (stream == nullptr) {
            THROW_RUNTIME_ERROR("Cannot get a stream file descriptor - a valid FILE pointer was not passed");
        }
        std::string stream_name;

        if (stream == stdout) {
            stream_name = "stdout";
        } else if (stream == stderr) {
            stream_name = "stderr";
        } else {
            stream_name = "unnamed";
        }
        std::string context = "Getting the file descriptor for the following stream: " + stream_name;

        return {context, fileno(stream)};
    }

    [[nodiscard]]
    inline OperationResult write_all(
        const int file_descriptor,
        const char* buffer,
        const std::size_t character_count
    ) {
        if (buffer == nullptr) {
            THROW_INVALID_ARGUMENT("Cannot write an empty buffer to file " + std::to_string(file_descriptor));
        }

        const std::string context = "Writing "
            + std::to_string(character_count)
            + " characters into file descriptor "
            + std::to_string(file_descriptor);

        std::size_t total_written = 0;

        while (total_written < character_count) {
            const ssize_t bytes_written = write(
                file_descriptor,
                buffer + total_written,
                character_count - total_written
            );

            if (bytes_written < 0) {
                const int error = errno;

                if (error == EINTR) {
                    continue;
                }

                return {context, error};
            }

            if (bytes_written == 0) {
                return {context, EIO};
            }

            total_written += bytes_written;
        }
        return context;
    }
}