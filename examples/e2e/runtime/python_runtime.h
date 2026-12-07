//
// Created by christopher.tubbs on 11/27/26.
//

#ifndef OWPLOG_PYTHON_RUNTIME_H
#define OWPLOG_PYTHON_RUNTIME_H
#include <memory>
#include <vector>
#include <functional>

#include "base_runtime.h"

namespace e2e::runtime {
    class PythonRuntime : FeatureRuntime {
        struct State;
        std::shared_ptr<State> state_;

        public:
            std::vector<std::function<void()>> get_actions() const override;
            PythonRuntime();
    };
}



#endif //OWPLOG_PYTHON_RUNTIME_H
