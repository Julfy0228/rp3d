#pragma once
#include <filesystem>
#include <string>

struct GLFWwindow;

namespace native
{
    enum class Button { none, minimize, maximize, close };
    struct Caption
    {
        bool installed = false;
        int height = 0;
        int menu_end = 0;
        int button_width = 0;
        Button pressed = Button::none;
    };

    void install(GLFWwindow* window, Caption& bar);
    void uninstall(GLFWwindow* window, Caption& bar);
    Button hover(GLFWwindow* window, const Caption& bar);
    std::filesystem::path choose_file(GLFWwindow* window, bool saving,
                                      const std::filesystem::path& current, std::string& error);
    std::filesystem::path executable_dir(const char* argv0);
}
