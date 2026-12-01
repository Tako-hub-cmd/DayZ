#pragma once
#include <functional>
#include <string>

// Fenster, DPI und Systemdienste. Einzige Schicht neben render/, die windows.h kennt.
namespace platform {

struct Placement {
    int x = 0, y = 0, width = 0, height = 0;  // Fensterrechteck in Bildschirmkoordinaten
    bool maximized = false;
    bool valid = false;
};

class Window {
public:
    // Größen in Pixeln bei 100 %. Das Fenster wird für die DPI des Zielmonitors skaliert.
    bool create(const wchar_t* title, int clientWidth, int clientHeight, int minClientWidth, int minClientHeight, const Placement& saved);
    void destroy();
    void show();
    bool pump();  // false, sobald das Fenster geschlossen wurde
    void close();

    void* handle() const { return hwnd_; }
    int clientWidth() const { return width_; }
    int clientHeight() const { return height_; }
    float dpiScale() const { return scale_; }
    bool minimized() const { return minimized_; }
    Placement placement() const;

    std::function<void(int, int)> onResize;
    std::function<void(float)> onDpiChanged;
    std::function<void()> onFrame;  // während Größenziehen und Verschieben

    // Wird von der Fensterprozedur aufgerufen. handled = false: Standardbehandlung.
    long long handleMessage(unsigned msg, unsigned long long wparam, long long lparam, bool& handled);

private:
    void* hwnd_ = nullptr;
    int width_ = 0, height_ = 0, minWidth_ = 0, minHeight_ = 0;
    float scale_ = 1.0f;
    bool minimized_ = false, inSizeMove_ = false;
};

void enableDpiAwareness();
double seconds();
std::string configDirectory();      // %APPDATA%/AnalyseOverlay, wird angelegt
std::string executableDirectory();
std::string openJsonDialog(void* owner);
std::string saveJsonDialog(void* owner, const std::string& suggestedName);

// Begrenzt die Bildrate über einen hochauflösenden Timer. VSync bleibt aus.
class FrameLimiter {
public:
    FrameLimiter();
    ~FrameLimiter();
    void wait(int framesPerSecond);

private:
    void* timer_ = nullptr;
    double next_ = 0;
};

}  // namespace platform
