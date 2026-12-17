//
// Created by christopher.tubbs on 12/2/26.
//

#ifndef OWPLOG_DESCRIPTOR_H
#define OWPLOG_DESCRIPTOR_H

#include <concepts>
#include <string>
#include <source_location>

#include "owplog/utility.hpp"

namespace owplog::system_io {
    /**
     * A basic wrapper for the result of a posix operation
     */
    class OperationResult {
        protected:
            int error_;             ///< 0 on success, otherwise the corresponding `errno`
            std::string context_;   ///< Brief information on what was being performed
        public:
            virtual ~OperationResult() = default;
            OperationResult(std::string context, const int error) : error_(error), context_(std::move(context)) {}

            OperationResult(std::string context) : OperationResult(std::move(context), 0) {}

            [[nodiscard]]
            virtual std::string error_message() const;

            /**
             * Throw an exception if this posix operation did not succeed
             * @param message An optional message to deliver. Just the error message of the operation if one is not given.
             * @param source_location Where this function was called
             * @throws std::runtime_error if the operation was not a success
             */
            void throw_if_failed(
                const std::string_view message = {},
                const std::source_location source_location = std::source_location::current()
            ) const;

            [[nodiscard]]
            virtual bool success() const noexcept;

            [[nodiscard]]
            explicit operator bool() const noexcept;
    };

    /**
     * A record of how a read operation went
     */
    class ReadResult : public OperationResult {
        int bytes_read_;    ///< 0 with no error means EOF, otherwise the number of bytes read

        public:
            template<typename BR> requires std::convertible_to<BR, int>
            ReadResult(std::string context, const BR bytes_read) : ReadResult(std::move(context), bytes_read, 0){}

            template<typename BR, typename EC> requires std::convertible_to<BR, int> && std::convertible_to<EC, int>
            ReadResult(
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
            bool encountered_end() const noexcept;

            [[nodiscard]]
            bool success() const noexcept override;

            [[nodiscard]]
            int amount_read() const noexcept;

            [[nodiscard]]
            operator int() const noexcept;

            template<typename T> requires std::totally_ordered_with<T, int>
            [[nodiscard]]
            bool operator ==(const T& other) const noexcept {
                return this->amount_read() == other;
            }

            template<typename T> requires std::totally_ordered_with<T, int>
            [[nodiscard]]
            bool operator >(const T& other)  const noexcept {
                return this->amount_read() > other;
            }

            template<typename T> requires std::totally_ordered_with<T, int>
            [[nodiscard]]
            bool operator <=(const T& other) const noexcept {
                return this->amount_read() <= other;
            }

            template<typename T> requires std::totally_ordered_with<T, int>
            [[nodiscard]]
            bool operator <(const T& other) const noexcept {
                return this->amount_read() < other;
            }

            template<typename T> requires std::totally_ordered_with<T, int>
            [[nodiscard]]
            bool operator >=(const T& other) const noexcept {
                return this->amount_read() >= other;
            }
    };

    /**
     * The result of a Posix operation that produced a file descriptor
     */
    class DescriptorResult : public OperationResult {
        int descriptor_; ///< The ID/handle of the new file descriptor or -1 if the original descriptor couldn't be duplicated

        public:
            template<typename O> requires std::convertible_to<O, int>
            DescriptorResult(std::string context, const O descriptor, const O error) :
                OperationResult(std::move(context), error), descriptor_(descriptor){}

            template<typename O> requires std::convertible_to<O, int>
            DescriptorResult(std::string context, const O descriptor)  : OperationResult(std::move(context)) {
                this->descriptor_ = descriptor;
                this->error_ = this->descriptor_ < 0 ? errno : 0;
            }

            [[nodiscard]]
            int descriptor() const noexcept;

            [[nodiscard]]
            operator int() const noexcept;

            template<typename O = int> requires std::convertible_to<O, int>
            [[nodiscard]]
            bool operator ==(const O& other) const noexcept {
                return static_cast<int>(other) == this->descriptor_;
            };
    };

    /**
     * @brief Create a copy of the given IO File Descriptor that shares the file offset and status flags
     *
     * @param file_descriptor The numeric id/handle for a file descriptor
     * @returns The new file descriptor id/handle
     */
    [[nodiscard]]
    DescriptorResult duplicate_file_descriptor(const int file_descriptor);

    /**
    * @brief POSIX wrapper for replacing a file descriptor.
    *
    * @pre `source_descriptor` points to an open FILE
    * @post `descriptor_to_redirect` now points at the FILE that `source_descriptor`
    * @post If `descriptor_to_redirect` was pointed to an open FILE, that file is closed
    * @param source_descriptor The id/handle for where the content targeting the original file descriptor should now be sent
    * @param descriptor_to_redirect  The id/handle for the original file descriptor
    * @returns 0 if the operation was a success, the `errno` otherwise
    */
    [[nodiscard]]
    OperationResult redirect_file_descriptor(const int source_descriptor, const int descriptor_to_redirect);

    /**
    * @brief POSIX wrapper for closing file descriptors.
    *
    * @param file_descriptor The file descriptor to close
    * @returns 0 if the close was successful, the errno otherwise
    */
    [[nodiscard]]
    OperationResult close_file_descriptor(const int file_descriptor);

    /**
    * @brief POSIX wrapper for reading bytes from file descriptors into a buffer.
    *
    * @param file_descriptor The file descriptor to read content from
    * @param buffer The array to read data into. Read the buffer after this call to use the collected data
    * @param count The number of characters to attempt to read into the buffer
    * @param maximum_attempts The maximum number of times to try to read from the descriptor before failing at EINTR
    * @returns 0 if the operation either read data into the buffer or hit EOF, otherwise the `errno` for the operation
    */
    [[nodiscard]]
    ReadResult read_descriptor_into_buffer(
        const int file_descriptor,
        void* buffer,
        const unsigned int count,
        const std::size_t maximum_attempts = 5
    );

    /**
     * @brief POSIX wrapper for creating anonymous pipes.
     *
     * TODO: Create an explicit Pipe type
     *
     * @param file_descriptors a 2-position int sink for file descriptors where [0] is for reading and [1] is for writing
     * @returns An object
     */
    [[nodiscard]]
    OperationResult create_pipe(int (&file_descriptors)[2]);

    /**
     * @brief POSIX wrapper for retrieving FILE* descriptor for streams like STDOUT.
     *
     * @param stream A pointer to a file-like object used to stream data
     * @returns The numeric value assigned to the passed unix in file stream
     * @throws std::runtime_error if stream is a nullptr
     */
    [[nodiscard]]
    DescriptorResult get_stream_file_descriptor(FILE* stream);

    /**
     * Write contents from a buffer into the given file descriptor  and compensate for incomplete writes
     * @param file_descriptor The file descriptor to write to
     * @param buffer A buffer containing data to write
     * @param character_count The number of characters to write
     * @return The result of the posix operation
     */
    [[nodiscard]]
    OperationResult write_all(
        const int file_descriptor,
        const char* buffer,
        const std::size_t character_count
    );
}

#endif //OWPLOG_DESCRIPTOR_H
