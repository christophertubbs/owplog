#include <stdexcept>
#include <algorithm>
#include <deque>
#include <random>
#include <iostream>
#include <filesystem>

#include "owplog/owplog.h"
#include "c_component.h"
#include "cpp_component.hpp"
#include "threadpool.cpp"
#include "runtime/runtime.h"

#if defined(__linux__)
    #include <unistd.h>
#elif defined(__APPLE__)
    #include <mach-o/dyld.h>
#else
        #error "Unsupported platform only __linux__ and __APPLE__ are supported"
#endif

#if defined(OWPLOG_E2E_HAVE_FORTRAN)
extern "C" void fortran_component_run_fake_model(int iteration_count, int basin_count, int rank_value);

void do_fortran_work() {
    fortran_component_run_fake_model(10, 3, -1);
}
#endif


constexpr size_t JOB_COUNT_PER_TYPE = 100;
const std::string APPLICATION_NAME = "End2End";
const std::filesystem::path ROOT_PATH = std::filesystem::current_path();
const std::filesystem::path CONFIGURATION_PATH = ROOT_PATH / "log_config.json";


void setup_logging() {
    owplog::configureFromJSON(CONFIGURATION_PATH);
    OWPLOG_LOG(owplog::LogLevel::Info, APPLICATION_NAME, "main started and logger configured");
}

template<typename DurationType = std::chrono::milliseconds>
void await_jobs(std::deque<std::future<void>>& futures, const DurationType wait_time = std::chrono::milliseconds(500)) {
    int completed = 0;
    int not_ready_count = 0;

    std::string message = std::string("Waiting for ") + std::to_string(futures.size()) + " jobs to complete";
    OWPLOG_LOG(owplog::LogLevel::Info, APPLICATION_NAME, message);

    while (!futures.empty()) {
        std::future<void> future = std::move(futures.front());
        futures.pop_front();

        std::future_status status = future.wait_for(wait_time);

        if (status == std::future_status::ready) {
            ++completed;
            try {
                future.get();
            } catch (const std::exception& e) {
                OWPLOG_LOG_ERROR_MSG(std::string("Exception in job: ") + e.what());
            }
            if (completed % 100 == 0) {
                message = std::string("Completed ") + std::to_string(completed) + " jobs";
                OWPLOG_LOG(owplog::LogLevel::Debug, APPLICATION_NAME, message);
            }
        } else {
            futures.push_back(std::move(future));
            ++not_ready_count;

            if (not_ready_count >= 500) {
                std::cerr << "Waited for jobs to finish at least 500 times and they are still going. " << futures.size() << " jobs remaining" << std::endl;
                not_ready_count = 0;
            }
        }
    }

    message = std::string("Completed ") + std::to_string(completed) + " jobs";
    OWPLOG_LOG(owplog::LogLevel::Info, APPLICATION_NAME, message);
}

auto organize_jobs(const std::vector<std::function<void()>>& available_jobs) -> std::vector<std::function<void()>> {
    std::vector<std::function<void()>> jobs_to_schedule;
    jobs_to_schedule.reserve(available_jobs.size() * JOB_COUNT_PER_TYPE);

    for (auto& available_job: available_jobs) {
        for (size_t i = 0; i < JOB_COUNT_PER_TYPE; ++i) {
            jobs_to_schedule.push_back(available_job);
        }
    }

    std::mt19937 generator(std::random_device{}());
    std::shuffle(jobs_to_schedule.begin(), jobs_to_schedule.end(), generator);
    return jobs_to_schedule;
}

std::vector<std::function<void()>> get_available_jobs(const e2e::runtime::ApplicationRuntime& runtime) {
    std::vector<std::function<void()>> available_jobs;
    available_jobs.reserve(8);

    available_jobs.emplace_back(cpp_component_emit_logs);
    available_jobs.emplace_back(c_component_emit_logs);
    available_jobs.emplace_back(cpp_echo_messages);

    for (auto& action : runtime.get_actions()) {
        available_jobs.emplace_back(action);
    }

#if defined(OWPLOG_E2E_HAVE_FORTRAN)
    available_jobs.emplace_back(do_fortran_work);
#else
    std::cout << "[INFO] Fortran compiler not detected; skipping Fortran component.\n";
#endif
    return available_jobs;
}

int main() {
    setup_logging();
    e2e::runtime::ApplicationRuntime runtime_features;
    ThreadPool pool = ThreadPool(5);

    std::vector<std::function<void()>> available_jobs = get_available_jobs(runtime_features);
    std::vector<std::function<void()>> jobs_to_schedule = organize_jobs(available_jobs);

    std::deque<std::future<void>> futures;

    for (auto& job: jobs_to_schedule) {
        futures.push_back(pool.submit(job));
    }

    await_jobs(futures);
    owplog::log(owplog::LogLevel::Info, "main finished", APPLICATION_NAME, OWPLOG_SOURCE_LOCATION);
    return 0;
}
