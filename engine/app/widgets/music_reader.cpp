#include "music_reader.h"

#include <objbase.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>

#include <mutex>

namespace wincust {

struct MusicReader::State {
    mutable std::mutex mutex;
    HWND window = nullptr;  // null once the reader is gone
    UINT message = 0;
    bool busy = false;
    NowPlaying now;
};

namespace {

using winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager;
using winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus;

NowPlaying readNow() {
    NowPlaying now;
    try {
        const auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        if (const auto session = manager.GetCurrentSession()) {
            const auto media = session.TryGetMediaPropertiesAsync().get();
            now.title = media.Title();
            now.artist = media.Artist();
            now.playing = session.GetPlaybackInfo().PlaybackStatus() ==
                          GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        }
    } catch (const winrt::hresult_error&) {
        now = {};  // no player, or the player went away while we asked
    }
    return now;
}

void CALLBACK work(PTP_CALLBACK_INSTANCE instance, void* context) {
    CallbackMayRunLong(instance);
    const std::unique_ptr<std::shared_ptr<MusicReader::State>> holder(
        static_cast<std::shared_ptr<MusicReader::State>*>(context));
    const auto state = *holder;

    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    NowPlaying now = readNow();
    if (SUCCEEDED(com)) CoUninitialize();

    std::lock_guard lock(state->mutex);
    state->now = std::move(now);
    state->busy = false;
    if (state->window) PostMessageW(state->window, state->message, 0, 0);
}

}  // namespace

MusicReader::MusicReader(HWND window, UINT message) : state_(std::make_shared<State>()) {
    state_->window = window;
    state_->message = message;
}

MusicReader::~MusicReader() {
    std::lock_guard lock(state_->mutex);
    state_->window = nullptr;
}

void MusicReader::request() {
    {
        std::lock_guard lock(state_->mutex);
        if (state_->busy) return;
        state_->busy = true;
    }
    auto holder = std::make_unique<std::shared_ptr<State>>(state_);
    if (TrySubmitThreadpoolCallback(work, holder.get(), nullptr)) {
        holder.release();
    } else {
        std::lock_guard lock(state_->mutex);
        state_->busy = false;
    }
}

NowPlaying MusicReader::current() const {
    std::lock_guard lock(state_->mutex);
    return state_->now;
}

}  // namespace wincust
