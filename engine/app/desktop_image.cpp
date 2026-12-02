#include "desktop_image.h"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwctype>

namespace wincust {

namespace {

using Microsoft::WRL::ComPtr;

constexpr uintmax_t kMaxPictureBytes = 50ull * 1024 * 1024;
constexpr UINT kPreviewWidth = 960;

struct Com {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Com() {
        if (SUCCEEDED(hr)) CoUninitialize();
    }
};

std::wstring lower(std::wstring text) {
    std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    return text;
}

ComPtr<IWICBitmapSource> decode(IWICImagingFactory* factory, const std::wstring& path) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                  &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame))) {
        return nullptr;
    }
    return frame;
}

// Named after size and time, so the same picture is copied once.
std::optional<std::wstring> copyInto(const std::filesystem::path& folder, const std::filesystem::path& file,
                                     const std::wstring& prefix) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec || size == 0 || size > kMaxPictureBytes) return std::nullopt;
    const auto time = std::filesystem::last_write_time(file, ec).time_since_epoch().count();
    if (ec) return std::nullopt;
    std::wstring extension = lower(file.extension().wstring());
    if (extension.empty()) extension = L".jpg";  // Windows' own copy has no extension
    std::filesystem::create_directories(folder, ec);
    const auto target = folder / (prefix + std::to_wstring(size) + L"-" + std::to_wstring(time) + extension);
    if (!std::filesystem::exists(target, ec) && !CopyFileW(file.c_str(), target.c_str(), TRUE)) return std::nullopt;
    return target.wstring();
}

}  // namespace

std::optional<std::wstring> prepareWallpaper(const std::filesystem::path& dataDir, const std::wstring& path) {
    const std::filesystem::path file(path);
    const std::wstring extension = lower(file.extension().wstring());
    const bool picture = extension == L".jpg" || extension == L".jpeg" || extension == L".png" || extension == L".bmp";
    std::error_code ec;
    // A local drive only: a network path (\\server\share) would make Windows contact that server.
    const bool local = path.size() > 3 && iswalpha(path[0]) && path[1] == L':' && path[2] == L'\\';
    if (!local || !picture || !std::filesystem::is_regular_file(file, ec)) return std::nullopt;

    const Com com;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        !decode(factory.Get(), path)) {
        return std::nullopt;  // not a picture Windows can read, whatever its name says
    }
    return copyInto(dataDir / L"wallpapers", file, L"picked-");
}

std::wstring stableWallpaperPath(const std::filesystem::path& dataDir, const std::wstring& current) {
    if (current.empty()) return current;
    const std::wstring ours = lower((dataDir / L"wallpapers").wstring());
    const std::wstring path = lower(current);
    if (path.starts_with(ours)) return current;
    if (path.find(L"\\microsoft\\windows\\themes\\") == std::wstring::npos) return current;
    return copyInto(dataDir / L"wallpapers", current, L"saved-").value_or(current);
}

nlohmann::json writeDesktopPreview(const std::filesystem::path& dataDir) {
    wchar_t current[MAX_PATH] = L"";
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, current, 0);
    const double aspect = static_cast<double>(GetSystemMetrics(SM_CXSCREEN)) / std::max(1, GetSystemMetrics(SM_CYSCREEN));
    if (!current[0]) return {{"ok", false}, {"error", "noPicture"}, {"aspect", aspect}};

    const Com com;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        return {{"ok", false}, {"error", "failed"}};
    }
    const auto source = decode(factory.Get(), current);
    UINT width = 0;
    UINT height = 0;
    if (!source || FAILED(source->GetSize(&width, &height)) || width == 0 || height == 0) {
        return {{"ok", false}, {"error", "noPicture"}, {"aspect", aspect}};
    }
    const UINT targetWidth = std::min(width, kPreviewWidth);
    const UINT targetHeight = std::max(1u, static_cast<UINT>(static_cast<uint64_t>(height) * targetWidth / width));

    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(source.Get(), targetWidth, targetHeight, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0,
                                     WICBitmapPaletteTypeCustom))) {
        return {{"ok", false}, {"error", "failed"}};
    }

    const auto folder = dataDir / L"preview";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const auto temp = folder / L"desktop.jpg.tmp";
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    WICRect all{0, 0, static_cast<INT>(targetWidth), static_cast<INT>(targetHeight)};
    const bool written =
        SUCCEEDED(factory->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(temp.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize(targetWidth, targetHeight)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
        SUCCEEDED(frame->WriteSource(converter.Get(), &all)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    frame.Reset();
    encoder.Reset();
    stream.Reset();
    if (!written || !MoveFileExW(temp.c_str(), (folder / L"desktop.jpg").c_str(), MOVEFILE_REPLACE_EXISTING)) {  // safety: WinCust's own preview file
        DeleteFileW(temp.c_str());  // safety: WinCust's own temp file
        return {{"ok", false}, {"error", "failed"}};
    }
    return {{"ok", true}, {"version", GetTickCount64()}, {"aspect", aspect}};
}

}  // namespace wincust
