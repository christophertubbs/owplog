#include "c_component.h"

#include "owplog/c_api.h"

void c_component_emit_logs(void) {
    LOG_NAMED_INFO("e2e.c", "Message from C component");
    owplog_logger_log(OWPLOG_LOG_INFO, "e2e.c", "message from C component");

    const owplog_log_meta meta = {__FILE__, __LINE__, __func__, "c", -1};
    owplog_logger_log_ex(OWPLOG_LOG_INFO, "e2e.c", "info with C source metadata", &meta);
}
