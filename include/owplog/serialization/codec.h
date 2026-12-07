//
// Created by christopher.tubbs on 11/23/26.
//

#ifndef OWPLOG_CODEC_H
#define OWPLOG_CODEC_H
#include "owplog/log_record.hpp"
#include <vector>
#include <span>

namespace owplog::serialization {
    using Buffer = std::vector<std::byte>;
    using BufferView = std::span<const std::byte>;

    class Codec {
        public:
            virtual ~Codec() = default;

            [[nodiscard]]
            virtual std::string record_to_string(const LogRecord& record) const = 0;

            [[nodiscard]]
            virtual Buffer encode(const LogRecord& record) const = 0;

            virtual std::size_t encode(const LogRecord& record, Buffer& buffer) const = 0;

            [[nodiscard]]
            virtual LogRecord decode(BufferView buffer) const = 0;

            virtual void decode(BufferView buffer, LogRecord& record) const = 0;
    };
}
#endif //OWPLOG_CODEC_H
