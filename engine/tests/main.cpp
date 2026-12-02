#define DOCTEST_CONFIG_IMPLEMENT
#include <windows.h>

#include <doctest/doctest.h>

int main(int argc, char** argv) {
    doctest::Context context(argc, argv);
    const int result = context.run();
    // Each test removes its own key; these parents go only if they are empty (RegDeleteKey refuses otherwise).
    RegDeleteKeyW(HKEY_CURRENT_USER, LR"(Software\WinCust\Test)");
    RegDeleteKeyW(HKEY_CURRENT_USER, LR"(Software\WinCust)");
    return result;
}
