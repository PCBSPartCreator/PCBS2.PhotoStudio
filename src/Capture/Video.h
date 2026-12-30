#pragma once

#include <windows.h>

#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <cstdint>
#include <string>

#include <wrl/client.h>

#include "Capture/Photo.h"

// The H.264 encoder of Windows accepts up to 4096 x 2304 pixels and only even sizes. The height is limited to 4K.
inline PhotoSize LimitVideoSize(PhotoSize size)
{
    const double scale = std::min({ 1.0, 4096.0 / std::max(size.width, 1), 2160.0 / std::max(size.height, 1) });
    return { static_cast<int>(size.width * scale) & ~1, static_cast<int>(size.height * scale) & ~1 };
}

// Writes MP4 files with the encoder of Windows. Use one thread only.
class VideoWriter
{
public:
    bool Open(const std::wstring& path, PhotoSize size, int framesPerSecond);
    // RGBA pixels, the lowest line first.
    bool Write(const uint8_t* pixels);
    // Returns true when the file is complete. Otherwise the file is deleted. Safe to call more than once.
    bool Close(bool keep);

private:
    HRESULT Create();
    HRESULT WriteFrame(const uint8_t* pixels);

    Microsoft::WRL::ComPtr<IMFSinkWriter> writer_;
    std::wstring path_;
    PhotoSize size_{};
    int framesPerSecond_ = 0;
    int64_t frame_ = 0;
    DWORD stream_ = 0;
    bool started_ = false;
    bool comInitialized_ = false;
};
