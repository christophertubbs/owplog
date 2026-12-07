//
// Created by christopher.tubbs on 5/29/26.
//

#ifndef OWPLOG_ROUTER_H
#define OWPLOG_ROUTER_H
#include "owplog/log_record.hpp"
#include "owplog/handlers/log_handler.h"
#include "owplog/utility.hpp"
#include "owplog/configuration/configuration.h"

namespace owplog::handlers {
    namespace {
        using HandlerFactory = utility::GenericFactory<LogHandler, LogHandlerPtr, configuration::HandlerConfiguration>;
    }
    /**
     * A type of log handler that directs log records to sub-handlers based on given fields
     * @tparam Args Positional arguments used to feed into factory functions for the sub-handlers
     */
    class LogRouter : public LogHandler {
        mutable std::mutex sub_handlers_lock_;
        std::map<std::string, LogHandlerPtr> sub_handlers_;
        std::string name_pattern_;
        std::vector<std::string_view> discriminators_;
        std::string discriminator_pattern_;
        HandlerFactory handler_factory_;

        public:
            DECLARE_CLASS_NAME(LogRouter)

            LogRouter(
                const configuration::HandlerConfiguration& configuration,
                const HandlerFactory& factory
            ) {

            }

        protected:

            std::string get_handler_key(const LogRecord& record) const {
                return format_log_record(record, this->discriminator_pattern_, "%Y%m%d_%H%M");
            }

            LogHandlerPtr get_handler(const LogRecord& record) {
                const std::unique_lock<std::mutex> lock(this->sub_handlers_lock_);
                const std::string key = this->get_handler_key(record);

                auto matching_handler = this->sub_handlers_.find(key);

                if (matching_handler == this->sub_handlers_.end()) {
                    LogHandlerPtr handler = this->create_handler(record, lock);
                    this->sub_handlers_[key] = handler;
                    return handler;
                }
                return matching_handler->second;
            }

            LogHandlerPtr create_handler(const LogRecord& record, const std::unique_lock<std::mutex>& lock);

        public:
            LogRouter(const LogRouter& other) {
                std::unique_lock this_lock(this->sub_handlers_lock_, std::defer_lock);
                std::unique_lock other_lock(other.sub_handlers_lock_, std::defer_lock);

                std::lock(this_lock, other_lock);

                this->sub_handlers_ = other.sub_handlers_;
                this->name_pattern_ = other.name_pattern_;
                this->discriminator_pattern_ = other.discriminator_pattern_;
                this->discriminators_ = other.discriminators_;
                this->maximum_buffer_size_ = other.maximum_buffer_size_;
                this->error_policy_ = other.error_policy_;
                this->error_limit_ = other.error_limit_;
                this->buffer_ = other.buffer_;
                this->enabled_ = other.enabled_;
                this->filters_ = other.filters_;
                this->handler_factory_ = other.handler_factory_;
            }

            LogRouter() = delete;
            ~LogRouter() override {
                std::unique_lock<std::mutex> lock(this->sub_handlers_lock_);
                for (const auto& [key, handler] : this->sub_handlers_) {
                    handler->disable();
                }

                this->sub_handlers_.clear();
            }

            void emit(const LogRecord& record, const std::string& formatted) override {
                const std::string key = this->get_handler_key(record);
                const LogHandlerPtr sub_handler = this->get_handler(record);
                sub_handler->emit(record, formatted);
            }

            void flush() override {
                std::unique_lock<std::mutex> lock(this->sub_handlers_lock_);
                for (const auto& [key, handler] : this->sub_handlers_) {
                    handler->flush();
                }
            }

            std::string get_name_pattern() const {
                return this->name_pattern_;
            }

            void enable() override {
                std::unique_lock<std::mutex> lock(this->sub_handlers_lock_);
                this->enabled_ = true;
                for (const auto& [key, handler] : this->sub_handlers_) {
                    handler->enable();
                }
            }

            void disable() override {
                std::unique_lock<std::mutex> lock(this->sub_handlers_lock_);
                this->enabled_ = false;
                for (const auto& [key, handler] : this->sub_handlers_) {
                    handler->disable();
                }
            }

            void set_error_limit(std::size_t limit) override {
                const std::lock_guard<std::mutex> lock(this->sub_handlers_lock_);
                this->error_limit_ = limit;
                for (auto& [key, handler] : this->sub_handlers_) {
                    handler->set_error_limit(limit);
                }
            }

            void set_error_policy(ErrorPolicy policy) override {
                const std::lock_guard<std::mutex> lock(this->sub_handlers_lock_);
                this->error_policy_ = policy;
                for (auto& [key, handler] : this->sub_handlers_) {
                    handler->set_error_policy(policy);
                }
            };

            void set_maximum_buffer_size(std::size_t size) override {
                const std::lock_guard<std::mutex> lock(this->sub_handlers_lock_);
                this->maximum_buffer_size_ = size;
                for (auto& [key, handler] : this->sub_handlers_) {
                    handler->set_maximum_buffer_size(size);
                }
            }

            void add_filter(filters::LogFilterPtr filter) override {
                const std::lock_guard<std::mutex> lock(this->sub_handlers_lock_);
                this->filters_.push_back(filter);
                for (auto& [key, handler] : this->sub_handlers_) {
                    handler->add_filter(filter);
                }
            }
    };
} // owplog::handlers

#endif //OWPLOG_ROUTER_H
