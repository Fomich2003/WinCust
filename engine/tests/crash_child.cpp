// Helper for apply_test: applies three settings under a test key and dies at the requested point.
#include <windows.h>

#include <cstring>
#include <string>

#include "apply.h"

namespace {

class DyingService : public wincust::ApplyService {
public:
    DyingService(wincust::RegistryRoot root, std::filesystem::path dir, std::string point)
        : ApplyService(std::move(root), std::move(dir), [] {}), point_(std::move(point)) {}

protected:
    void checkpoint(const char* name) override {
        if (point_ == name) TerminateProcess(GetCurrentProcess(), 77);
    }

private:
    std::string point_;
};

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 2;
    const std::wstring prefix = argv[1];
    if (!prefix.starts_with(LR"(Software\WinCust\Test\)")) return 3;  // never run against real settings
    std::string point;
    for (const wchar_t* c = argv[3]; *c; ++c) point.push_back(static_cast<char>(*c));

    DyingService service(wincust::RegistryRoot(prefix), argv[2], point);
    if (!service.apply({{"taskbar.alignment", 0}, {"taskbar.search", 1}, {"theme.apps", 0}}).ok) return 4;
    if (!service.keep()) return 5;
    return 0;
}
