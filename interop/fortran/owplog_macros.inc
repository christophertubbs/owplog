#ifndef OWPLOG_MACROS_INC
#define OWPLOG_MACROS_INC

! Generated change: requires further review.
! These macros call the Fortran wrapper, not the raw C ABI. The containing
! scope must use owplog_logger_mod and define a character constant named
! owplog_source_file containing its source filename (normally __FILE__).
! Keeping the filename out of each expansion avoids repeating a potentially
! long absolute path on the expanded call's physical source line.
!
! Invoke each macro on ONE physical line: the C preprocessor does not handle
! Fortran ampersand continuations inside macro arguments. Use named message
! constants or variables for long text. The EXPANDED call must still fit the
! compiler's free-form line limit (normally 132 columns).
! The final two positional arguments are file_name and line_no. Convert the
! line number explicitly to the C integer kind expected by the wrapper.
#define OWPLOG_LOG(level, logger, message) \
    call owplog_log_ex(level, logger, message, owplog_source_file, int(__LINE__, c_int))

#define OWPLOG_ERROR(logger, message) \
    OWPLOG_LOG(OWPLOG_LOG_ERROR, logger, message)

#define OWPLOG_WARNING(logger, message) \
    OWPLOG_LOG(OWPLOG_LOG_WARNING, logger, message)

#define OWPLOG_INFO(logger, message) \
    OWPLOG_LOG(OWPLOG_LOG_INFO, logger, message)

#define OWPLOG_DEBUG(logger, message) \
    OWPLOG_LOG(OWPLOG_LOG_DEBUG, logger, message)

#endif
