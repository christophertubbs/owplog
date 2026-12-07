//
// Created by christopher.tubbs on 5/28/26.
//

#ifndef OWPLOG_FILE_HANDLER_H
#define OWPLOG_FILE_HANDLER_H

#include <filesystem>
#include <fstream>
#include "owplog/handlers/log_handler.h"
#include "owplog/configuration/configuration.h"
#include "owplog/utility.hpp"

namespace owplog::handlers {
    constexpr std::ios::openmode APPEND_MODE = (std::ios::out | std::ios::app);

    /**
     * @brief Handler that writes to a file stream.
     */
    class FileHandler final : public LogHandler {
        public:
            DECLARE_CLASS_NAME(FileHandler)

            explicit FileHandler(const configuration::HandlerConfiguration& configuration);
            ~FileHandler() override;

            /**
             * @brief Construct file handler.
             * @param path Destination file path.
             * @param append True to append, false to truncate.
             * @pre `path` must be writable by current process.
             * @post On success, file stream is open.
             * @throws `std::runtime_error` when file open fails.
             */
            explicit FileHandler(const std::string& path, const bool append = true) : FileHandler(std::filesystem::path(path), append) {}
            explicit FileHandler(const std::filesystem::path& path, const bool append = true);
            explicit FileHandler(const char* path, const bool append = true) : FileHandler(std::filesystem::path(path), append) {};
            FileHandler(
                const std::string_view& filename,
                const std::string_view& path,
                const bool append = true
            ) : FileHandler(std::filesystem::path(path) / filename, append){}
            FileHandler(
                const std::string_view& filename,
                const std::filesystem::path& path,
                const bool append = true
            ) : FileHandler(path / filename, append) {}
            /** @copydoc LogHandler::flush */
            void flush() override;

            void set_mode(const bool append) {
                if (append) {
                    this->mode_ = (std::ios::out | std::ios::app);
                } else {
                    this->mode_ = (std::ios::out | std::ios::trunc);
                }
            }

            [[nodiscard]]
            std::string to_string() const noexcept override;
        protected:
            /** @copydoc LogHandler::handle_record */
            void handle_record(const LogRecord& record, const std::string& pre_formatted_message) override;
        private:
            void attach_to_file(const std::filesystem::path& path);
            void flush_file();
            std::ios::openmode mode_ = APPEND_MODE;
            /** Mutex protecting file stream writes and flushes. */
            std::mutex file_mutex_;
            /** Output stream backing this handler. */
            std::ofstream stream_;
            std::filesystem::path file_path_;
    };
}
#endif //OWPLOG_FILE_HANDLER_H
