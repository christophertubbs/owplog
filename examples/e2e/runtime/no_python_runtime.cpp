//
// Created by christopher.tubbs on 11/27/26.
//
#include "python_runtime.h"
#include <owplog/owplog.h>
namespace e2e::runtime {

    struct PythonRuntime::State {};

    std::vector<std::function<void()> > PythonRuntime::get_actions() const {
        return {};
    }

    PythonRuntime::PythonRuntime() {
        owplog::warning("Python is not currently enabled for this build of owplog or the End to End example");
    }
}
