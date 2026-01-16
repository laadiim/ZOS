#include "../include/Shell.h"

#include <algorithm>
#include <iostream>

// =====================================================
// Construction
// =====================================================

/**
 * @brief Constructs the shell.
 *
 * @param fs Reference to filesystem interface used to execute commands.
 */
Shell::Shell(FilesystemInterface& fs)
    : fs(fs) {}

// =====================================================
// Main loop
// =====================================================

/**
 * @brief Runs the interactive shell loop.
 *
 * Responsibilities:
 *  - display prompt
 *  - read user input
 *  - dispatch commands to FilesystemInterface
 *  - print results or errors
 *
 * The shell is the ONLY component responsible for:
 *  - standard input
 *  - standard output
 *  - user interaction
 */
void Shell::Run() {
    while (true) {
        // Display prompt
        std::cout << "> ";

        // Read input line
        std::string line;
        if (!std::getline(std::cin, line)) {
            // End-of-file (Ctrl+D / Ctrl+Z)
            break;
        }

        // Skip empty or whitespace-only lines
        if (std::all_of(line.begin(), line.end(), ::isspace)) {
            continue;
        }

        // Execute command via interface
        CommandResultMessage result = fs.Execute(line);

        // Handle shell exit
        if (result.Code == RESULT_CODES::EXIT) {
            break;
        }

        // Print result
        if (result.Code != RESULT_CODES::OK) {
            std::cout << "Error: " << result.Msg << "\n";
        } else if (!result.Msg.empty()) {
            std::cout << result.Msg << "\n";
        }
    }
}
