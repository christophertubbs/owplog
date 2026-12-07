//
// Created by christopher.tubbs on 5/28/26.
//
#include "owplog/handlers/file_handler.h"

namespace owplog::handlers {
    FileHandler::FileHandler(const configuration::HandlerConfiguration &configuration) {
        this->set_mode(configuration.get<bool>("append", true));
        const std::filesystem::path log_path{configuration.get<std::string>("path", "")};
        this->attach_to_file(log_path);
        this->apply_configuration(configuration);
    }

    /**
     * @brief Construct file handler stream.
     * @param path Log output path.
     * @param append Append mode when true, truncate when false.
     */
    FileHandler::FileHandler(const std::filesystem::path& path, const bool append) {
        // Stream mode selected from append/truncate behavior.
        this->set_mode(append);
        this->attach_to_file(path);
    }

    FileHandler::~FileHandler() {
        this->flush_file();
        this->stream_.close();
    }

    void FileHandler::attach_to_file(const std::filesystem::path &path) {
        if (!std::filesystem::exists(path.parent_path())) {
            throw std::filesystem::filesystem_error(
                path.parent_path().string() + " does not exist - cannot create a log file there",
                path.parent_path(),
                make_error_code(std::errc::no_such_file_or_directory)
            );
        }

        this->stream_.open(path, this->mode_);
        if (!this->stream_) {
            throw std::runtime_error(std::string("Unable to open log file: ") + path.string());
        }
        this->file_path_ = path;
    }

    /**
     * @brief Write one formatted line to file handler.
     */
    void FileHandler::handle_record(const LogRecord& record, const std::string& pre_formatted_message) {
        std::string formatted_message;

        if (pre_formatted_message.empty()) {
            formatted_message = this->formatter_->format(record);
        } else {
            formatted_message = pre_formatted_message;
        }

        std::lock_guard lock(this->file_mutex_);

        this->buffer_.append(formatted_message).append("\n");
        if (this->buffer_.size() >= this->maximum_buffer_size_) {
            this->flush_file();
        }
    }

    /**
     * @brief Flush file handler stream.
     */
    void FileHandler::flush() {
        std::lock_guard lock(this->file_mutex_);
        this->flush_file();
    }

    void FileHandler::flush_file() {
        this->stream_ << this->buffer_;
        this->buffer_.clear();
        this->stream_.flush();
    }

    [[nodiscard]]
    std::string FileHandler::to_string() const noexcept {
        return get_class_name() + " Named '" + this->name() + "', writing to: '" + this->file_path_.c_str() + "'";
    }
}
