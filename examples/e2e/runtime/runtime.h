//
// Created by christopher.tubbs on 11/27/26.
//

#ifndef OWPLOG_RUNTIME_H
#define OWPLOG_RUNTIME_H

#include "python_runtime.h"

namespace e2e::runtime {
    class ApplicationRuntime {
        PythonRuntime python_runtime_;
        public:
            ApplicationRuntime() = default;

            std::vector<std::function<void()>> get_actions() const {
                std::vector<std::function<void()>> actions;

                for (auto& action : this->python_runtime_.get_actions()) {
                    actions.emplace_back(action);
                }

                return actions;
            }
    };
}
#endif //OWPLOG_RUNTIME_H
