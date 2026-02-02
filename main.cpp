#include "include/FilesystemInterface.h"
#include "include/Shell.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string param;
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <filesystem_image>\n";
        param = "/home/laadim/ZOS/testfs.dat";
    }
    else {
        param = argv[1];
    }

    FilesystemInterface fs = FilesystemInterface(param);
    Shell shell = Shell(fs);
    shell.Run();
    return 0;
}
