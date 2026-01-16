#include "include/FilesystemInterface.h"
#include "include/Shell.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <filesystem_image>\n";
        return 1;
    }

    FilesystemInterface fs = FilesystemInterface(argv[1]);
    Shell shell = Shell(fs);
    shell.Run();
    return 0;
}
