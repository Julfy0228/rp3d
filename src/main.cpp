#include <iostream>
#include "EditorApp.h"

int main(int argc, char** argv)
{
    if (argc > 0)
    {
        auto dir = native::executable_dir(argv[0]);
#ifdef RP3D_DATA_DIR
        if (!std::filesystem::is_directory(dir / "assets")) dir /= RP3D_DATA_DIR;
#endif
        if (std::filesystem::is_directory(dir / "assets")) std::filesystem::current_path(dir);
    }
    EditorApp app;
    if (!app.init())
    {
        std::cerr << "Fatal error while app.init()" << std::endl;
        return -1;
    }

    app.run();

    return 0;
}
