# SPDX-License-Identifier: LicenseRef-MITNC-1.1
# Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
# Copyright (c) 2026 0329-at
# Runs a child process that is expected to terminate on a contract violation.
if(NOT DEFINED TEST_EXECUTABLE)
    message(FATAL_ERROR "TEST_EXECUTABLE is required")
endif()
execute_process(
    COMMAND "${TEST_EXECUTABLE}" "${TEST_ARGS}"
    RESULT_VARIABLE result
    OUTPUT_QUIET
    ERROR_QUIET)
if(result STREQUAL "77")
    message(STATUS "contract checks are disabled; skipping")
    return()
endif()
if(result STREQUAL "0")
    message(FATAL_ERROR "expected a contract violation, but the child exited normally")
endif()
message(STATUS "contract violation terminated the child (${result})")
