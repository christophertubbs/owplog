//
// Created by christopher.tubbs on 11/23/26.
//
#include "owplog/serialization/json_codec.h"
#include "owplog/log_level.hpp"

#include <boost/json.hpp>
#include <string_view>
#include <chrono>
#include <sstream>
#include <string>

namespace owplog::serialization {
    namespace {
        constexpr char TIMESTAMP_UNIX_MS_KEY[]{"timestamp_unix_ms"};
        constexpr char LEVEL_KEY[]{"level"};
        constexpr char LOGGER_NAME_KEY[]{"logger_name"};
        constexpr char MESSAGE_KEY[]{"message"};
        constexpr char THREAD_ID_KEY[]{"thread_id"};
        constexpr char SOURCE_KEY[]{"source"};
        constexpr char ORIGIN_KEY[]{"origin"};
        constexpr char RANK_KEY[]{"rank"};
        constexpr char LANGUAGE_KEY[]{"language"};
        constexpr char PROCESS_ID_KEY[]{"process_id"};
        constexpr char SOURCE_FILE_KEY[]{"file"};
        constexpr char SOURCE_LINE_KEY[]{"line"};
        constexpr char SOURCE_FUNCTION_KEY[]{"function"};
        constexpr char MONOTONIC_TIME_KEY[]{"monotonic_time"};
    }

    std::string JSONCodec::record_to_string(const LogRecord &record) const {
        const std::chrono::milliseconds timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            record.timestamp.time_since_epoch()
        );

        const std::chrono::milliseconds monotonic_timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            record.monotonic_time.time_since_epoch()
        );

        std::ostringstream thread_id;
        thread_id << record.thread_id;

        boost::json::object source{
            {SOURCE_FILE_KEY, record.source.file},
            {SOURCE_LINE_KEY, record.source.line},
            {SOURCE_FUNCTION_KEY, record.source.function}
        };

        const boost::json::object json_record{
            {TIMESTAMP_UNIX_MS_KEY, timestamp.count()},
            {LEVEL_KEY, log_level_to_string(record.level)},
            {LOGGER_NAME_KEY, record.logger_name},
            {MESSAGE_KEY, record.message},
            {THREAD_ID_KEY, thread_id.str()},
            {SOURCE_KEY, source},
            {ORIGIN_KEY, to_string(record.origin)},
            {RANK_KEY, record.rank},
            {LANGUAGE_KEY, record.language},
            {PROCESS_ID_KEY, record.process_id},
            {MONOTONIC_TIME_KEY, monotonic_timestamp.count()}
        };

        const std::string json_string = boost::json::serialize(json_record);
        return json_string;
    }

    Buffer JSONCodec::encode(const LogRecord &record) const {
        const std::string json_string = this->record_to_string(record);
        const Buffer buffer(
            reinterpret_cast<const std::byte*>(json_string.data()),
            reinterpret_cast<const std::byte*>(json_string.data() + json_string.size())
        );

        return buffer;
    }

    std::size_t JSONCodec::encode(const LogRecord &record, Buffer& buffer) const {
        Buffer serialized_data = this->encode(record);

        buffer.reserve(buffer.size() + serialized_data.size());
        buffer.insert(buffer.end(), serialized_data.begin(), serialized_data.end());
        return serialized_data.size();
    }

    LogRecord JSONCodec::decode(const BufferView buffer) const {
        LogRecord new_record{};
        this->decode(buffer, new_record);
        return new_record;
    }

    void JSONCodec::decode(const BufferView buffer, LogRecord &record) const {
        const std::string_view buffer_contents(
            reinterpret_cast<const char*>(buffer.data()),
            buffer.size()
        );

        boost::json::value json_value = boost::json::parse(buffer_contents);
        boost::json::object& json_data = json_value.as_object();

        LogLevel level = parse_log_level(json_data[LEVEL_KEY].as_string());

        const std::chrono::milliseconds timestamp_in_ms = std::chrono::milliseconds(
            json_data[TIMESTAMP_UNIX_MS_KEY].as_int64()
        );
        const std::chrono::system_clock::time_point timestamp(timestamp_in_ms);

        const std::chrono::milliseconds monotonic_timestamp_in_ms = std::chrono::milliseconds(
            json_data[MONOTONIC_TIME_KEY].as_int64()
        );
        const utility::TimePoint monotonic_timestamp(monotonic_timestamp_in_ms);

        const LogOrigin origin = parse_log_origin(json_data[ORIGIN_KEY].as_string());

        record.timestamp = timestamp;
        record.level = level;
        record.logger_name = json_data[LOGGER_NAME_KEY].as_string().c_str();
        record.message = json_data[MESSAGE_KEY].as_string().c_str();
        record.thread_id = json_data[THREAD_ID_KEY].as_string().c_str();
        record.source = {
                .file = json_data[SOURCE_FILE_KEY].as_string().c_str(),
                .line = static_cast<int>(json_data[SOURCE_LINE_KEY].as_int64()),
                .function = json_data[SOURCE_FUNCTION_KEY].as_string().c_str()
            };
        record.origin = origin;
        record.rank = static_cast<int>(json_data[RANK_KEY].as_int64());
        record.language = json_data[LANGUAGE_KEY].as_string().c_str();
        record.monotonic_time = monotonic_timestamp;
        record.process_id = static_cast<pid_t>(json_data[PROCESS_ID_KEY].as_int64());
    }
}
