#pragma once

namespace wincust {

// Starts the engine when this user signs in. Off until the user turns it on.
bool autostartEnabled();
bool setAutostart(bool enabled);

}  // namespace wincust
