//
// Created by christopher.tubbs on 5/11/26.
//

#ifndef OWPLOG_UTILITY_H
#define OWPLOG_UTILITY_H

#include <shared_mutex>
#include <type_traits>
#include <vector>
#include <optional>
#include <algorithm>
#include <condition_variable>
#include <utility>
#include <mutex>
#include <cstddef>
#include <deque>
#include <functional>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <chrono>
#include <iomanip>
#include <concepts>
#include <source_location>

#include "owplog/concepts.h"

namespace owplog::utility {
    /**
     * @brief Remove characters from both the front and back of text
     * @param text The text to remove characters from
     * @param characters_to_remove The characters to remove. Defaults to whitespace
     * @return A string with the characters removed from `text`
     */
    [[nodiscard]]
    inline std::string strip(const std::string_view& text, const std::string_view& characters_to_remove = " \t\n\r\v\f") {
        const std::size_t first = text.find_first_not_of(characters_to_remove);

        if (first == std::string_view::npos) {
            return std::string(text);
        }

        const std::size_t last = text.find_last_not_of(characters_to_remove);
        return std::string(text.substr(first, last - first + 1));
    }

    /**
     * Checks if the value is equal to one of the possible values
     *
     * @tparam T
     * @tparam Option
     * @param value The value to test
     * @param option A value that may be equal to the value
     * @return True if there is at least one option equal to the given value
     */
    template<typename T, typename... Option>
    [[nodiscard]]
    bool is_one_of(const T& value, const Option&... option) {
        return ((value == option) || ...);
    }

    /**
     * @brief Create a copy of text in all lower case characters
     * @param text The text to convert to lower case
     * @return A copy of `text` in all lower case
     */
    [[nodiscard]]
    inline std::string lowercase(const std::string_view text) {
        std::string lowercase_string(text);
        std::ranges::transform(
            lowercase_string,
            lowercase_string.begin(),
            [](const unsigned char character) -> char {
                return static_cast<char>(std::tolower(character));
            }
        );
        return lowercase_string;
    }

    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    const TimePoint INITIALIZATION_TIME = Clock::now();

    template<typename ClockType>
    [[nodiscard]] std::string format_duration(
        const std::chrono::time_point<ClockType>& first,
        const std::chrono::time_point<ClockType>& second,
        const bool absolute = true
    ) {
        auto elapsed_duration = second - first;
        bool was_negative = elapsed_duration < elapsed_duration.zero();
        if (was_negative) {
            elapsed_duration = -elapsed_duration;
        }

        const auto total_milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed_duration).count();

        constexpr long long milliseconds_per_second = 1000;
        constexpr long long seconds_per_minute = 60;
        constexpr long long minutes_per_hour = 60;

        const long long total_seconds = total_milliseconds / milliseconds_per_second;
        const long long millisecond_component = total_milliseconds % milliseconds_per_second;

        const long long second_component = total_seconds % seconds_per_minute;
        const long long total_minutes = total_seconds / seconds_per_minute;

        const long long minute_component = total_minutes % minutes_per_hour;
        const long long hour_component = total_minutes / minutes_per_hour;

        std::ostringstream output_stream;
        if (!absolute && was_negative) {
            output_stream << "-";
        }

        output_stream << std::setw(2) << std::setfill('0') << hour_component;
        output_stream << ":";
        output_stream << std::setw(2) << std::setfill('0') << minute_component;
        output_stream << ":";
        output_stream << std::setw(2) << std::setfill('0') << second_component;
        output_stream << ".";
        output_stream << std::setw(3) << std::setfill('0') << millisecond_component;

        return output_stream.str();
    }

    inline bool string_type_endswith(const std::string_view text, const std::string_view suffix) {
        if (suffix.size() > text.size()) {
            return false;
        }

        const std::size_t suffix_start_index = text.size() - suffix.size();
        return text.compare(suffix_start_index, suffix.size(), suffix) == 0;
    }

    inline std::string join_strings(const std::vector<std::string>& strings, const std::string& separator) {
        std::ostringstream output_stream;

        for (std::size_t string_index = 0; string_index < strings.size(); ++string_index) {
            if (string_index > 0) {
                output_stream << separator;
            }
            output_stream << strings[string_index];
        }

        return output_stream.str();
    }

    /**
     * Get the current rank of this process. Will generally map to the rank of an MPI process
     *
     * NOTE: This is a stub until MPI support is acknowledged. If MPI is supported, return the rank, otherwise 0.
     *
     * @return The current rank of this process
     */
    [[nodiscard]]
    inline const int get_rank() {
        return 0;
    }

    template<typename ValueType>
    class DispatchQueue {
        std::deque<ValueType> queue_;
        mutable std::mutex queue_lock_;
        std::condition_variable insertion_signal_;
        int in_flight_{0};
        bool shutdown_requested_{false};

        public:
            DispatchQueue() = default;
            ~DispatchQueue() = default;
            DispatchQueue(const DispatchQueue& other) = delete;
            DispatchQueue& operator=(const DispatchQueue& other) = delete;

            DispatchQueue(DispatchQueue&&) = delete;
            DispatchQueue& operator=(DispatchQueue&&) = delete;

            std::optional<ValueType> next() {
                std::unique_lock lock(this->queue_lock_);
                if (this->queue_.empty()) {
                    return std::nullopt;
                }
                ValueType value = std::move(this->queue_.front());
                this->queue_.pop_front();
                ++this->in_flight_;
                return value;
            }

            bool submit(ValueType value) {
                {
                    std::unique_lock lock(this->queue_lock_);

                    if (this->shutdown_requested_) {
                        return false;
                    }

                    this->queue_.push_back(std::move(value));
                }
                this->insertion_signal_.notify_one();
                return true;
            }

            void mark_completed() {
                std::unique_lock lock(this->queue_lock_);
                if (this->in_flight_ > 0) {
                    --this->in_flight_;
                } else {
                    throw std::runtime_error("Cannot mark completed when no items are in flight");
                }
            }

            std::optional<ValueType> listen_for_submission() {
                std::unique_lock lock(this->queue_lock_);
                this->insertion_signal_.wait(
                    lock,
                    [this] {
                        return !this->queue_.empty() || this->shutdown_requested_;
                    }
                    );
                if (this->queue_.empty()) {
                    return std::nullopt;
                }
                ValueType value = std::move(this->queue_.front());
                this->queue_.pop_front();
                ++this->in_flight_;
                return value;
            }

            void request_shutdown() {
                {
                    std::lock_guard lock(this->queue_lock_);
                    this->shutdown_requested_ = true;
                }
                this->insertion_signal_.notify_all();
            }

            bool accepting_submissions() const {
                std::lock_guard lock(this->queue_lock_);
                return !this->shutdown_requested_;
            }
    };

    template<typename ValueType>
    class TrackedDispatch {
        DispatchQueue<ValueType> *queue_;
        ValueType value_;

        public:
            TrackedDispatch(ValueType value, DispatchQueue<ValueType>* queue) : queue_{queue}, value_(std::move(value)) {}
            TrackedDispatch(TrackedDispatch&& other) noexcept : queue_(other.queue_), value_(std::move(other.value_)) {
                // The other queue_ has to be set to null or else the completion will be marked
                other.queue_ = nullptr;
            }
            TrackedDispatch& operator=(TrackedDispatch&& other) noexcept {
                if (this == &other) {
                    return *this;
                }

                if (this->queue_ != nullptr) {
                    this->queue_->mark_completed();
                }
                queue_ = other.queue_;
                value_ = std::move(other.value_);
                return *this;
            }

            ~TrackedDispatch() {
                if (queue_ != nullptr) {
                    queue_->mark_completed();
                }
            }

            ValueType& get() {
                return this->value_;
            }

            const ValueType& get() const {
                return this->value_;
            }
    };

    template<typename ValueType>
    class TrackedDispatchQueue {
        DispatchQueue<ValueType> queue_;
        public:
            std::optional<TrackedDispatch<ValueType>> next() {
                std::optional<ValueType> next_value = this->queue_.next();

                if (!next_value.has_value()) {
                    return std::nullopt;
                }

                return TrackedDispatch<ValueType>(std::move(*next_value), &this->queue_);
            }

            std::optional<TrackedDispatch<ValueType>> listen_for_submission() {
                std::optional<ValueType> next_value = this->queue_.listen_for_submission();

                if (!next_value.has_value()) {
                    return std::nullopt;
                }

                return TrackedDispatch<ValueType>(std::move(*next_value), &this->queue_);
            }

            [[nodiscard]] bool accepting_submissions() const {
                return this->queue_.accepting_submissions();
            }

            bool submit(ValueType value) {
                return this->queue_.submit(std::move(value));
            }

            void request_shutdown() {
                this->queue_.request_shutdown();
            }
    };

    /**
     * @brief A Thread-safe vector
     * @tparam ValueType The type of value to add to the list
     */
    template<typename ValueType>
    class ProtectedVector {
        public:
            ProtectedVector() = default;
            ~ProtectedVector() = default;
            explicit ProtectedVector(std::initializer_list<ValueType> initial_data) : data_(initial_data) {}
            explicit ProtectedVector(std::vector<ValueType> initial_data) : data_(std::move(initial_data)) {}
            explicit ProtectedVector(const ValueType* initial_data, size_t size) : data_(initial_data, initial_data + size) {}
            ProtectedVector(const ProtectedVector& other) {
                std::shared_lock<std::shared_mutex> source_lock(other.lock_);
                this->data_ = other.data_;
            }
            ProtectedVector(ProtectedVector&& other) noexcept {
                std::unique_lock<std::shared_mutex> source_lock(other.lock_);
                this->data_ = std::move(other.data_);
            }

            ProtectedVector& operator=(const ProtectedVector& other) {
                if (this == &other) {
                    return *this;
                }
                std::unique_lock<std::shared_mutex> destination_lock(this->lock_, std::defer_lock);
                std::shared_lock<std::shared_mutex> source_lock(other.lock_, std::defer_lock);
                std::lock(destination_lock, source_lock);
                this->data_ = other.data_;
                return *this;
            }

            ProtectedVector& operator=(ProtectedVector&& other) noexcept {
                if (this == &other) {
                    return *this;
                }
                std::unique_lock<std::shared_mutex> destination_lock(this->lock_, std::defer_lock);
                std::unique_lock<std::shared_mutex> source_lock(other.lock_, std::defer_lock);
                std::lock(destination_lock, source_lock);
                this->data_ = std::move(other.data_);
                return *this;
            }

            std::vector<ValueType> snapshot() const {
                std::shared_lock<std::shared_mutex> lock(this->lock_);
                return this->data_;
            }

            template<typename Operator, class... Args>
            auto on_snapshot_range(Operator function, Args&&... args) const {
                std::vector<ValueType> snapshot;
                {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    snapshot = this->data_;
                }

                return function(snapshot.begin(), snapshot.end(), std::forward<Args>(args)...);
            }

            template<typename Predicate>
            bool all_of(Predicate predicate) const {
                std::vector<ValueType> snapshot;
                {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    snapshot = this->data_;
                }
                return std::all_of(snapshot.begin(), snapshot.end(), predicate);
            }

            template<typename Predicate>
            bool any_of(Predicate predicate) const {
                std::vector<ValueType> snapshot;
                {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    snapshot = this->data_;
                }
                return std::any_of(snapshot.begin(), this->data_.end(), predicate);
            }

            template<typename Predicate>
            bool none_of(Predicate predicate) const {
                std::vector<ValueType> snapshot;
                {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    snapshot = this->data_;
                }
                return std::none_of(snapshot.begin(), snapshot.end(), predicate);
            }

            template<typename Transformer>
            auto on_index(size_t index, Transformer callback) const {
                ValueType copy = [&] {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    return this->data_.at(index);
                }();

                return callback(copy);
            }

            template<typename Transformer, class... Args>
            auto on_index(size_t index, Transformer callback, Args&&... args) const {
                ValueType copy = [&] {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    return this->data_.at(index);
                }();

                return callback(copy, std::forward<Args>(args)...);
            }

            template<typename Selector, typename Callback>
            void on_selected(Selector selector, Callback callback) const {
                std::shared_lock<std::shared_mutex> lock(this->lock_);
                for (const auto& item : this->data_) {
                    if (selector(item)) {
                        callback(item);
                    }
                }
            }

            template<typename Selector, typename Callback, class... Args>
            void on_selected(Selector selector, Callback callback, Args&&... args) const {
                std::unique_lock<std::shared_mutex> lock(this->lock_);
                for (const auto& item : this->data_) {
                    if (selector(item, std::forward<Args>(args)...)) {
                        callback(item);
                    }
                }
            }

            template<typename Transformer>
            bool on_front(Transformer callback) const {
                std::unique_lock<std::shared_mutex> lock(this->lock_);

                if (this->data_.empty()) {
                    return false;
                }

                callback(this->data_.front());

                return true;
            }

            ValueType copy_value(int index) const {
                ValueType copy = [&] {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    return this->data_.at(index);
                }();
                return copy;
            }

            template<typename Transformer, class... Args>
            bool on_front(Transformer callback, Args&&... args) const {
                std::unique_lock<std::shared_mutex> lock(this->lock_);

                if (this->data_.empty()) {
                    return false;
                }

                callback(this->data_.front(), std::forward<Args>(args)...);

                return true;
            }

            template<typename Transformer>
            auto on_back(Transformer callback) const {
                ValueType copy = [&] {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    return this->data_.back();
                }();
                return callback(copy);
            }

            template<typename Transformer, class... Args>
            auto on_back(Transformer callback, Args&&... args) const {
                ValueType copy = [&] {
                    std::shared_lock<std::shared_mutex> lock(this->lock_);
                    return this->data_.back();
                }();
                return callback(copy, std::forward<Args>(args)...);
            }

            template<typename Predicate>
            size_t count_if(Predicate predicate) const {
                std::shared_lock<std::shared_mutex> lock(this->lock_);
                return std::count_if(this->data_.begin(), this->data_.end(), predicate);
            }

            size_t count(const ValueType& value) const {
                std::shared_lock<std::shared_mutex> lock(this->lock_);
                return std::count(this->data_.begin(), this->data_.end(), value);
            }

            void assign(size_t count, const ValueType& value) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.assign(count, value);
            }

            template<class InputIterator>
            void assign(InputIterator first, InputIterator last) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.assign(first, last);
            }

            void assign(std::initializer_list<ValueType> ilist) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.assign(ilist);
            }

            void clear() noexcept {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.clear();
            }

            void push_back(const ValueType& value) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.push_back(value);
            }

            void push_back(ValueType&& value) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.push_back(std::move(value));
            }

            template<class... Args>
            void emplace_back(Args&&... args) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.emplace_back(std::forward<Args>(args)...);
            }

            void pop_back() {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                if (!this->data_.empty()) {
                    this->data_.pop_back();
                }
            }

            std::optional<ValueType> remove_at(std::size_t index){
                std::lock_guard<std::shared_mutex> lock(this->lock_);

                if (index >= this->data_.size()) {
                    return std::nullopt;
                }

                ValueType removed_value = std::move(this->data_[index]);
                this->data_.erase(this->data_.begin() + static_cast<std::ptrdiff_t>(index));

                return removed_value;
            }

            template<typename Predicate>
            std::size_t erase_if(Predicate predicate) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                std::size_t initial_size = this->data_.size();
                this->data_.erase(
                    std::remove_if(this->data_.begin(), this->data_.end(), predicate),
                    this->data_.end()
                );
                return initial_size - this->data_.size();
            }

            size_t size() const {
                std::shared_lock lock(this->lock_);
                return this->data_.size();
            }

            bool empty() const {
                std::shared_lock lock(this->lock_);
                return this->data_.empty();
            }

            size_t max_size() const {
                std::shared_lock lock(this->lock_);
                return this->data_.max_size();
            }

            void reserve(size_t new_capacity) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.reserve(new_capacity);
            }

            size_t capacity() const {
                std::shared_lock lock(this->lock_);
                return this->data_.capacity();
            }

            void resize(size_t new_size) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.resize(new_size);
            }

            void resize(size_t new_size, const ValueType& value) {
                std::lock_guard<std::shared_mutex> lock(this->lock_);
                this->data_.resize(new_size, value);
            }

            template<typename Consumer>
            void for_each(Consumer callback) const {
                std::shared_lock lock(this->lock_);
                for (const ValueType& value : this->data_) {
                    callback(value);
                }
            }

            template<typename Mapper>
            auto map(Mapper callback) const {
                std::vector<ValueType> snapshot;
                {
                    std::shared_lock lock(this->lock_);
                    snapshot = this->data_;
                }
                using ReturnType = std::decay_t<
                    decltype(callback(std::declval<const ValueType&>()))
                >;

                std::vector<ReturnType> result;
                result.reserve(snapshot.size());
                for (ValueType& value : snapshot) {
                    result.push_back(callback(value));
                }
                return result;
            }
        private:
            std::vector<ValueType> data_;
            mutable std::shared_mutex lock_;
    };

    inline std::string replace_all_text(
        const std::string_view& template_text,
        const std::string_view placeholder,
        const std::string_view replacement
    ) {
        std::string result{template_text};
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            result.replace(pos, placeholder.length(), replacement);
            pos += replacement.length();
        }
        return result;
    }

    template<typename M, typename K>
    requires concepts::FindableMapping<M, K> && concepts::SharedPointer<typename M::mapped_type>
    [[nodiscard]]
    M::mapped_type find_shared_value(const M& mapping, const K& key) {
        typename M::const_iterator iterator = mapping.find(key);

        if (iterator == mapping.end()) {
            return nullptr;
        }

        return iterator->second;
    }

    template<typename M, typename K>
    requires concepts::FindableMapping<M, K> && std::copy_constructible<typename M::mapped_type>
    [[nodiscard]]
    std::optional<typename M::mapped_type> find_value(
        const M& mapping,
        const K& key
    ) {
        typename M::const_iterator iterator = mapping.find(key);

        if (iterator == mapping.end()) {
            return std::nullopt;
        }

        return iterator->second;
    }

    template<typename T>
    [[nodiscard]] T get_or(const std::map<std::string, T>& mapping, const std::string& key, const T& default_value) {
        const auto& iterator = mapping.find(key);

        if (iterator == mapping.end()) {
            return default_value;
        }

        return iterator->second;
    }

    inline std::string format_message(
        const std::string_view message_template,
        const std::vector<std::pair<std::string, std::string>>& context
    ) {
        std::string message = std::string(message_template);
        for (const auto& [field, value] : context) {
            message = replace_all_text(message, field, value);
        }
        return message;
    }

    /**
     * Throw an error with a formatted error message
     *
     * @p error_type is passed as a string rather than a template so the type may be in the message
     *
     * @param error_type The name of the type of error to throw
     * @param error_message The core message to transmit
     * @param file The file where the error occurred
     * @param line The line in the file where the error occurred
     * @param function The name of the function where the error occurred
     * @param message_format The format to write the message in
     * @throws std::exception Throws the type of error defined if it is handled
     */
    [[noreturn]]
    inline void throw_error(
        const std::string& error_type,
        const std::string& error_message,
        const std::string& file,
        const int line,
        const std::string& function,
        const std::string& message_format = "%(message)s"
    ) {
        const std::string formatted_message = format_message(
            message_format,
            {
                {"%(message)s", error_message},
                {"%(lineno)d", std::to_string(line)},
                {"%(filename)s", file},
                {"%(funcName)s", function},
                {"%(exc_info)s", error_type}
            }
        );

        const std::string type_of_error = lowercase(error_type);

        if (is_one_of(type_of_error, "std::logic_error", "logic_error")) {
            throw std::logic_error(formatted_message);
        }

        if (is_one_of(type_of_error, "invalid_argument", "std::invalid_argument")) {
            throw std::invalid_argument(formatted_message);
        }

        if (is_one_of(type_of_error, "out_of_range", "std::out_of_range")) {
            throw std::out_of_range(formatted_message);
        }
        if (is_one_of(error_type, "std::domain_error", "domain_error")) {
            throw std::domain_error(formatted_message);
        }
        if (is_one_of(error_type, "std::length_error", "length_error")) {
            throw std::length_error(formatted_message);
        }

        if (error_type == "out_of_range") {
            throw std::out_of_range(formatted_message);
        }

        if (error_type == "overflow_error") {
            throw std::overflow_error(formatted_message);
        }

        if (error_type == "underflow_error") {
            throw std::underflow_error(formatted_message);
        }

        throw std::runtime_error(formatted_message);
    }

    [[noreturn]]
    inline void throw_error(
        const std::string_view error_type,
        const std::string_view error_message,
        const std::string_view message_format = "%(message)s",
        const std::source_location& location = std::source_location::current()
    ) {
        throw_error(
            std::string(error_type),
            std::string(error_message),
            location.file_name(),
            location.line(),
            location.function_name(),
            std::string(message_format)
        );
    }

    /**
     * @brief Optional source location metadata for a log call.
     *
     * The difference between this and std::source_location is that std::source_location can't be created manually
     *
     * @note Empty strings / zero line indicate unavailable source data.
     */
    struct SourceLocation {
        /** Source filename. */
        std::string file;
        /** Source line number. */
        int line = 0;
        /** Source function name. */
        std::string function;

        static SourceLocation from_source_location(const std::source_location& location) {
            return {
                .file = location.file_name(),
                .line = static_cast<int>(location.line()),
                .function = location.function_name()
            };
        }
    };

    /**
     * @brief A factory that can generate shared pointers of type C based on passed configurations
     * @tparam C The type of object to create
     * @tparam C_PTR The type of pointer that will be created
     * @tparam CFG The type of configuration to use
     */
    template<typename C, typename C_PTR, typename CFG>
    requires owplog::concepts::SharedPointerFactory<C, C_PTR, CFG>
    class GenericFactory {
        public:
            GenericFactory() = default;
            using Creator = std::function<C_PTR(const CFG&)>;
            using DirectCreator = C(const CFG&);

            static GenericFactory& instance() {
                static GenericFactory factory;
                return factory;
            }

            /**
             * @brief Register a factory function accessible with the given name
             * Use this function if more advanced logic is needed to build an object beyond just providing the configuration
             * @param name A class identifier for the object to build
             * @param constructor A function that takes the proper config and builds a pointer for this type
             */
            void register_factory(std::string name, Creator constructor) {
                const auto [iterator, inserted] = this->creators_.emplace(
                    std::move(name),
                    std::move(constructor)
                );
            }

            void register_factory(std::string name, DirectCreator constructor) {
                this->register_factory(
                    name,
                    [&constructor](const CFG& configuration) -> C_PTR {
                        return std::make_shared<constructor>(configuration);
                    }
                );
            }

            /**
             * @brief Register a factory that will create a pointer for type T associate with the given name
             * Use this function if no special logic is needed to create the pointer aside from the configuration
             * @tparam T The type of the object that will be created
             * @param name The name that can be used to reference this type
             */
            template<typename T> requires std::derived_from<T, C>
            void register_type(std::string name) {
                this->register_factory(
                    std::move(name),
                    [](const CFG& configuration) -> C_PTR {
                        return std::make_shared<T>(configuration);
                    }
                );
            }

            template<typename T> requires concepts::ChildHasClassName<C, T>
            void register_type() {
                this->template register_type<T>(T::get_class_name());
            }

            template<typename T> requires concepts::ChildHasClassName<C, T>
            void register_default_type() {
                this->template register_type<T>();
                this->set_default_class_name(T::get_class_name());
            }

            /**
             * @brief create an object based solely on a configuration
             * @details A factory with a name matching the the configuration's `class_name` value must be present
             * @param configuration A configuration that may be used to create an object
             * @return A new @p C_PTR
             * @throws std::invalid_argument if there is not a matching factory
             */
            C_PTR build(const CFG& configuration) {
                std::string class_name = configuration.class_name;

                if (class_name.empty()) {
                    if (this->default_class_name_.empty()) {
                        throw std::invalid_argument(
                            "Cannot construct an object. No class name was given and no default class name was established."
                        );
                    }
                    class_name = this->default_class_name_;
                }
                const auto iterator = this->creators_.find(class_name);

                if (iterator == this->creators_.end()) {
                    throw std::invalid_argument(std::string("No class of '") + class_name + "' could be found.");
                }
                return iterator->second(configuration);
            }

            /**
             * @brief Set a default constructor for an object that may be created with no parameters
             * @param default_constructor A function that will create a pointer to a new @p C
             */
            void set_default_constructor(const std::function<C_PTR()>& default_constructor) {
                this->default_constructor_ = default_constructor;
            }

            /**
             * @brief Create a default object if one was registered
             * @return A pointer to a new object of @p C
             * @throws std::logic_error If no default constructor has been created.
             */
            C_PTR create_default() {
                if (this->default_constructor_) {
                    return this->default_constructor_();
                }
                throw std::logic_error("Cannot build a default log object - None have been registered");
            }

            void set_default_class_name(const std::string& class_name) {
                if (not this->creators_.contains(class_name)) {
                    throw std::invalid_argument(
                        "Cannot set the default class as '" + class_name + "' - it is not registered."
                    );
                }
                this->default_class_name_ = class_name;
            }
        private:
            std::unordered_map<std::string, Creator> creators_ = {};
            std::string default_class_name_;
            std::function<C_PTR()> default_constructor_;
    };

    template<typename End> requires std::invocable<End&>
    class ScopeHandler {
        [[no_unique_address]] End end_function_;

        public:
            template<typename Start, typename... Args>
                requires std::invocable<Start, Args...>
            explicit ScopeHandler(
                Start&& start_function,
                End end_function,
                Args&&... args
            ) : end_function_(std::move(end_function)) {
                std::invoke(
                    std::forward<Start>(start_function),
                    std::forward<Args>(args)...
                );
            }
            ~ScopeHandler() noexcept {
                std::invoke(this->end_function_);
            }

            ScopeHandler(const ScopeHandler&) = delete;
            ScopeHandler& operator=(const ScopeHandler&) = delete;
            ScopeHandler(ScopeHandler&&) = delete;
            ScopeHandler& operator=(ScopeHandler&&) = delete;
    };

}

// NOLINTNEXTLINE(bugprone-macro-parentheses)
#define DECLARE_CLASS_NAME(ClassType) \
    [[nodiscard]] \
    static const std::string& get_class_name() { \
        static const std::string name{#ClassType}; \
        return name; \
    }
#endif //OWPLOG_UTILITY_H
