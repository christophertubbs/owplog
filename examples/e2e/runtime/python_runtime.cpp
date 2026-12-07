//
// Created by christopher.tubbs on 11/27/26.
//

#include "python_runtime.h"
#include <pybind11/embed.h>
#include "owplog/owplog.h"

namespace py = pybind11;

namespace e2e::runtime {
    namespace {
        std::filesystem::path get_executable_path() {
            #if defined(__linux__)
            std::size_t path_buffer_size = 1024;

            while (true) {
                std::vector<char> path_buffer(path_buffer_size, '\0');
                const ssize_t character_count = readlink(
                    "/proc/self/exe",
                    path_buffer.data(),
                    path_buffer.size()
                );
                if (character_count < 0) {
                    throw std::runtime_error("Failed to read /proc/self/exe");
                }
                auto resolved_character_count = static_cast<std::size_t>(character_count);
                if (resolved_character_count < path_buffer_size) {
                    return {std::string(path_buffer.data(), resolved_character_count)};
                }
                path_buffer_size *= 2;
            }
            #else
            uint32_t path_buffer_size = 0;

            _NSGetExecutablePath(nullptr, &path_buffer_size);

            std::vector<char> path_buffer(path_buffer_size, '\0');

            const int result = _NSGetExecutablePath(path_buffer.data(), &path_buffer_size);

            if (result != 0) {
                throw std::runtime_error("Failed to get executable path");
            }

            return std::filesystem::path(path_buffer.data());
            #endif
        }

        std::filesystem::path get_executable_directory() {
            return get_executable_path().parent_path();
        }

        const std::string DEFAULT_PYTHON_MODULE_NAME = "python_consumer";
        const std::string DEFAULT_PYTHON_FUNCTION_NAME = "main";

        class PythonScriptRunner {
            public:
                static std::function<void()> create_callable(
                    const std::string& module_name = DEFAULT_PYTHON_MODULE_NAME,
                    const std::string& function_name = DEFAULT_PYTHON_FUNCTION_NAME
                ) {
                    auto runner = std::make_shared<PythonScriptRunner>(module_name, function_name);
                    return [runner]() {
                        runner->run();
                    };
                }
                explicit PythonScriptRunner(
                    const std::string& module_name = DEFAULT_PYTHON_MODULE_NAME,
                    const std::string& function_name = DEFAULT_PYTHON_FUNCTION_NAME
                ) {
                    py::gil_scoped_acquire acquire;
                    this->module_ = py::module_::import(module_name.c_str());
                    this->function_ = this->module_.attr(function_name.c_str());
                }

                ~PythonScriptRunner() {
                    this->close();
                }

                void close() {
                    if (Py_IsInitialized()) {
                        py::gil_scoped_acquire acquired_gil{};
                        this->function_ = py::object{};
                        this->module_ = py::object{};
                    } else {
                        // The interpreter is already gone. Releasing avoids py::object destructors trying to DECREF.
                        // This leaks resources, but its better than crashing
                        static_cast<void>(this->function_.release());
                        static_cast<void>(this->module_.release());
                    }
                }
                void run() const {
                    py::gil_scoped_acquire acquired_gil{};
                    py::object result = this->function_();
                }

                void operator()() const {
                    this->run();
                }
            private:
                py::object module_;
                py::object function_;
        };

        PYBIND11_EMBEDDED_MODULE(owplog_native_bridge, m) {
            m.def(
                "emit",
                [](
                    const std::string& logger_name,
                    const std::string& message,
                    const std::string& file_name,
                    const int line_no,
                    const std::string& function_name,
                    const int rank
                ) {
                    const owplog::utility::SourceLocation source{file_name, line_no, function_name};
                    owplog::log(
                        owplog::LogLevel::Info,
                        message,
                        logger_name,
                        source,
                        owplog::LogOrigin::Application,
                        rank,
                        "python");
                }
            );
        }

        /**
         * Call python code by string rather than through a
         */
        void call_loose_python() {
            OWPLOG_LOG_INFO_MSG("Calling Loose Python Code");
            py::gil_scoped_acquire acquire;
            py::exec(R"PY(
import inspect
import owplog_native_bridge

def python_component():
    f = inspect.currentframe()
    owplog_native_bridge.emit(
        "e2e.python",
        "message from Python embedded in native e2e",
        f.f_code.co_filename,
        f.f_lineno,
        f.f_code.co_name,
        -1,
    )

python_component()
)PY");
            OWPLOG_LOG_INFO_MSG("Done Calling Loose Python Code");
        }
    }

    struct PythonRuntime::State {
        py::scoped_interpreter interpreter;
        std::optional<py::gil_scoped_release> released_interpreter = std::nullopt;
    };

    std::vector<std::function<void()> > PythonRuntime::get_actions() const {
        std::vector<std::function<void()>> actions;
        actions.emplace_back(call_loose_python);
        actions.emplace_back(PythonScriptRunner::create_callable());
        return actions;
    }

    PythonRuntime::PythonRuntime() {
        this->state_ = std::make_shared<State>();

        // Write to stdout to show that a console logger can still pick this up
        std::cout << "[INFO] Python embed dependencies detected; running Python component.\n";
        {
            py::gil_scoped_acquire guard{};
            py::module_ sys = py::module::import("sys");
            sys.attr("path").attr("insert")(0, get_executable_directory().string());
        }
        this->state_->released_interpreter.emplace();
    }
}
