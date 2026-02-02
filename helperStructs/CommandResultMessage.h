#pragma once

#include <cstdint>
#include <string>
#include <vector>

// =====================================================
// Result codes
// =====================================================

/**
 * @brief Result codes returned by filesystem and shell commands.
 *
 * These codes represent high-level outcomes of operations.
 * They are intentionally simple and shell-friendly.
 */
enum RESULT_CODES : uint8_t {
    OK = 0,
    PATH_NOT_FOUND,
    INVALID_PATH,
    NOT_A_DIRECTORY,
    NOT_EMPTY,
    COULDNT_READ_FILE,
    COULDNT_WRITE_FILE,
    IS_A_DIRECTORY,
    INVALID_FILENAME,
    FILE_EXISTS,
    COULDNT_ALLOCATE_NODE,
    COULDNT_COPY_FILE,
    COULDNT_MOVE_FILE,
    INVALID_SIZE,
    CANNOT_RESIZE_IMAGE,
    CANNOT_CREATE_IMAGE,
    CANNOT_ALLOCATE_BLOCK,
    INVALID_OPERATION,
    FILESYSTEM_NOT_FORMATED,
    INVALID_COMMAND,
    INVALID_PARAMETERS,
    EXIT,
    CANNOT_REMOVE_ACTIVE_DIRECTORY,

    RESULT_CODES_COUNT  // Must always be last
};

// =====================================================
// Human-readable messages
// =====================================================

/**
 * @brief Human-readable names for RESULT_CODES.
 *
 * IMPORTANT:
 *  - The order MUST match RESULT_CODES exactly.
 *  - RESULT_CODES_COUNT is not included here.
 */
const std::vector<std::string> RESULT_CODE_NAMES = {
    "OK",
    "PATH_NOT_FOUND",
    "INVALID_PATH",
    "NOT_A_DIRECTORY",
    "NOT_EMPTY",
    "COULDNT_READ_FILE",
    "COULDNT_WRITE_FILE",
    "IS_A_DIRECTORY",
    "INVALID_FILENAME",
    "FILE_EXISTS",
    "COULDNT_ALLOCATE_NODE",
    "COULDNT_COPY_FILE",
    "COULDNT_MOVE_FILE",
    "INVALID_SIZE",
    "CANNOT_RESIZE_IMAGE",
    "CANNOT_CREATE_IMAGE",
    "CANNOT_ALLOCATE_BLOCK",
    "INVALID_OPERATION",
    "FILESYSTEM_NOT_FORMATED",
    "INVALID_COMMAND",
    "INVALID_PARAMETERS",
    "EXIT",
    "CANNOT_REMOVE_ACTIVE_DIRECTORY",
};

// =====================================================
// Command result container
// =====================================================

/**
 * @brief Represents the result of a command execution.
 *
 * Contains:
 *  - result code
 *  - optional message
 *
 * The shell layer interprets this object and prints messages
 * to the user when appropriate.
 */
class CommandResultMessage {
public:
    /**
     * @brief Constructs result using default message for the code.
     */
    explicit CommandResultMessage(int code)
        : Code(code),
          Msg(RESULT_CODE_NAMES[code]) {}

    /**
     * @brief Constructs result with a custom message.
     */
    CommandResultMessage(int code, std::string msg)
        : Code(code),
          Msg(std::move(msg)) {}

    int Code;          ///< Result code (RESULT_CODES)
    std::string Msg;   ///< Human-readable message
};
