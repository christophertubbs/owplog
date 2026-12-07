//
// Created by christopher.tubbs on 11/23/26.
//

#ifndef OWPLOG_JSON_CODEC_H
#define OWPLOG_JSON_CODEC_H
#include "owplog/serialization/codec.h"

namespace owplog::serialization {
    class JSONCodec : Codec {
        public:
            [[nodiscard]]
            std::string record_to_string(const LogRecord &record) const override;

            [[nodiscard]]
            Buffer encode(const LogRecord& record) const override;

            std::size_t encode(const LogRecord& record, Buffer& buffer) const override;

            [[nodiscard]]
            LogRecord decode(const BufferView buffer) const override;

            void decode(const BufferView buffer, LogRecord& record) const override;
    };
}
#endif //OWPLOG_JSON_CODEC_H
