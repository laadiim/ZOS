#pragma once

#include "Filesystem.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

/**
 * @class FilesystemInterface
 * @brief Command-line interface layer for the filesystem.
 *
 * FilesystemInterface acts as an adapter between textual user commands
 * (e.g. "ls", "cp a b") and the Filesystem API.
 *
 * Responsibilities:
 *  - parsing user input
 *  - validating command parameters
 *  - dispatching commands to filesystem methods
 *  - returning structured results (CommandResultMessage)
 *
 * This class does NOT:
 *  - perform low-level filesystem logic
 *  - access blocks or inodes directly
 *  - print output to stdout
 *
 * All user interaction is handled by a higher-level shell.
 */
class FilesystemInterface {
public:
    /**
     * @brief Constructs the filesystem interface.
     *
     * Initializes the filesystem instance bound to the given
     * image file and registers all supported shell commands.
     *
     * @param path Path to the filesystem image file.
     */
    explicit FilesystemInterface(std::string path);

    /**
     * @brief Destructor.
     *
     * Flushes filesystem metadata and releases resources.
     */
    ~FilesystemInterface();

    /**
     * @brief Executes a user command.
     *
     * Parses the command string, extracts the command name
     * and arguments, and dispatches execution to the
     * appropriate handler.
     *
     * @param command Raw command string entered by the user.
     * @return Result of the executed command.
     */
    CommandResultMessage Execute(const std::string& command);

private:
    /** Underlying filesystem instance. */
    std::unique_ptr<Filesystem> filesystem;

    /** Path to the filesystem image file. */
    std::string imagePath;

    /**
     * @brief Mapping of command names to handler functions.
     *
     * Each handler:
     *  - accepts a vector of string arguments
     *  - returns a CommandResultMessage
     */
    std::map<
        std::string,
        std::function<CommandResultMessage(
            const std::vector<std::string>&
        )>
    > commandMap;

    // =====================================================
    // Parsing helpers
    // =====================================================

    /**
     * @brief Extracts the command name from an input string.
     *
     * Example:
     *   Input:  "ls /home"
     *   Output: "ls"
     *
     * @param command Full command string.
     * @return Command keyword.
     */
    std::string ParseCommand(const std::string& command);

    /**
     * @brief Extracts command parameters from an input string.
     *
     * Example:
     *   Input:  "cp a b"
     *   Output: {"a", "b"}
     *
     * @param command Full command string.
     * @return Vector of parameters.
     */
    std::vector<std::string> ParseParams(const std::string& command);

    // =====================================================
    // Command handlers
    // =====================================================

    /** @brief Copies a file (cp s1 s2). */
    CommandResultMessage cmd_cp(const std::vector<std::string>& args);

    /** @brief Moves or renames a file or directory (mv s1 s2). */
    CommandResultMessage cmd_mv(const std::vector<std::string>& args);

    /** @brief Removes a file or directory (rm s1). */
    CommandResultMessage cmd_rm(const std::vector<std::string>& args);

    /** @brief Creates a directory (mkdir a1). */
    CommandResultMessage cmd_mkdir(const std::vector<std::string>& args);

    /** @brief Removes an empty directory (rmdir a1). */
    CommandResultMessage cmd_rmdir(const std::vector<std::string>& args);

    /** @brief Lists directory contents (ls [path]). */
    CommandResultMessage cmd_ls(const std::vector<std::string>& args);

    /** @brief Displays file contents (cat s1). */
    CommandResultMessage cmd_cat(const std::vector<std::string>& args);

    /** @brief Changes current working directory (cd a1). */
    CommandResultMessage cmd_cd(const std::vector<std::string>& args);

    /** @brief Prints current working directory (pwd). */
    CommandResultMessage cmd_pwd(const std::vector<std::string>& args);

    /** @brief Displays metadata for a file or directory (info path). */
    CommandResultMessage cmd_info(const std::vector<std::string>& args);

    /** @brief Displays filesystem statistics (statfs). */
    CommandResultMessage cmd_statfs(const std::vector<std::string>& args);

    /** @brief Copies file from host system into filesystem (incp src dst). */
    CommandResultMessage cmd_incp(const std::vector<std::string>& args);

    /** @brief Copies file from filesystem to host system (outcp src dst). */
    CommandResultMessage cmd_outcp(const std::vector<std::string>& args);

    /** @brief Executes commands from a script file (load file). */
    CommandResultMessage cmd_load(const std::vector<std::string>& args);

    /** @brief Formats the filesystem image (format 600MB). */
    CommandResultMessage cmd_format(const std::vector<std::string>& args);

    /** @brief Terminates the shell session (exit). */
    CommandResultMessage cmd_exit(const std::vector<std::string>& args);

    /** @brief Creates a hard link (ln existing newpath). */
    CommandResultMessage cmd_ln(const std::vector<std::string>& args);

    // =====================================================
    // Command registration
    // =====================================================

    /**
     * @brief Registers all supported shell commands.
     *
     * Maps textual command names to handler methods.
     * Uses lambdas to bind instance methods.
     */
    void RegisterCommands() {
        commandMap["cp"]     = [this](auto& args) { return cmd_cp(args); };
        commandMap["mv"]     = [this](auto& args) { return cmd_mv(args); };
        commandMap["rm"]     = [this](auto& args) { return cmd_rm(args); };

        commandMap["mkdir"]  = [this](auto& args) { return cmd_mkdir(args); };
        commandMap["rmdir"]  = [this](auto& args) { return cmd_rmdir(args); };
        commandMap["ls"]     = [this](auto& args) { return cmd_ls(args); };

        commandMap["cat"]    = [this](auto& args) { return cmd_cat(args); };
        commandMap["cd"]     = [this](auto& args) { return cmd_cd(args); };
        commandMap["pwd"]    = [this](auto& args) { return cmd_pwd(args); };

        commandMap["info"]   = [this](auto& args) { return cmd_info(args); };
        commandMap["statfs"] = [this](auto& args) { return cmd_statfs(args); };

        commandMap["incp"]   = [this](auto& args) { return cmd_incp(args); };
        commandMap["outcp"]  = [this](auto& args) { return cmd_outcp(args); };

        commandMap["load"]   = [this](auto& args) { return cmd_load(args); };
        commandMap["format"] = [this](auto& args) { return cmd_format(args); };
        commandMap["exit"]   = [this](auto& args) { return cmd_exit(args); };

        commandMap["ln"]     = [this](auto& args) { return cmd_ln(args); };
    }
};
