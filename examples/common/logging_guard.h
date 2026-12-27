#pragma once
/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   May 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/** @file logging_guard.h Console logging for the lifetime of an example. */

#include "common/example_log.h"

namespace vne::xwin::examples {

/**
 * @brief Configures console logging on construction and shuts logging down on destruction.
 *
 * ExampleRunner holds one as its first member, so logging outlives the example and its windows.
 *
 * @warning Not thread-safe. Construct and destroy it on the main thread while no other thread logs.
 */
class LoggingGuard {
   public:
    LoggingGuard() {
        vne::log::LoggerConfig config{};
        config.name = vne::log::kDefaultLoggerName;
        config.sink = vne::log::LogSinkType::eConsole;
        config.console_pattern = "[%l] [%n] %v";
        config.log_level = vne::log::LogLevel::eInfo;
        config.flush_level = vne::log::LogLevel::eInfo;
        config.async = false;
        vne::log::Logging::configureLogger(config);
    }

    ~LoggingGuard() { vne::log::Logging::shutdown(); }

    LoggingGuard(const LoggingGuard&) = delete;
    LoggingGuard& operator=(const LoggingGuard&) = delete;
    LoggingGuard(LoggingGuard&&) = delete;
    LoggingGuard& operator=(LoggingGuard&&) = delete;
};

}  // namespace vne::xwin::examples
