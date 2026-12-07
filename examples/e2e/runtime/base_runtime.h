//
// Created by christopher.tubbs on 11/27/26.
//

#ifndef OWPLOG_BASE_RUNTIME_H
#define OWPLOG_BASE_RUNTIME_H
#include <vector>
#include <functional>

namespace e2e::runtime {
    class FeatureRuntime {
        public:
            virtual std::vector<std::function<void()>> get_actions() const = 0;
            virtual ~FeatureRuntime() = default;

            FeatureRuntime(const FeatureRuntime&) = delete;
            FeatureRuntime& operator=(const FeatureRuntime&) = delete;
        protected:
            FeatureRuntime() = default;
    };
}
#endif //OWPLOG_BASE_RUNTIME_H
