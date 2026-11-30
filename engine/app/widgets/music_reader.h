#pragma once
#include <windows.h>

#include <memory>
#include <string>

namespace wincust {

struct NowPlaying {
    std::wstring title;
    std::wstring artist;
    bool playing = false;
};

// Asks Windows what is playing (the same source as the media buttons on the lock screen).
// The question is asked on a pool thread; `message` is posted to `window` when the answer is there.
class MusicReader {
public:
    MusicReader(HWND window, UINT message);
    ~MusicReader();

    void request();  // does nothing while an answer is still on its way
    NowPlaying current() const;

    struct State;

private:
    std::shared_ptr<State> state_;
};

}  // namespace wincust
