#pragma once
#include <string>
#include <vector>

namespace wincust {

struct Account {
    std::string name;
    bool current = false;
};

// Enabled Windows accounts, the current one first. At least the current one if the list cannot be read.
std::vector<Account> listAccounts();

}  // namespace wincust
