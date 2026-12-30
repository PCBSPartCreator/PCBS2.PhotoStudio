#include "Capture/Video.h"

#include <codecapi.h>
#include <mfapi.h>

#include <algorithm>
#include <atomic>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    constexpr int64_t kSecond = 10'000'000;   // in units of 100 nanoseconds
    constexpr double kBitsPerPixel = 0.15;

    struct Conversion
    {
        const uint8_t* pixels;
        PhotoSize size;
        uint8_t* output;
        std::atomic<int> nextLine;
    };

    // BT.709 with the limited range of videos. One brightness per pixel, followed by one color for every four pixels.
    void ConvertTwoLines(const Conversion& job, int y)
    {
        const size_t width = job.size.width, stride = width * 4;
        const uint8_t* line = job.pixels + stride * (job.size.height - 1 - y);
        const uint8_t* next = line - stride;
        uint8_t* brightness = job.output + width * y;
        uint8_t* colors = job.output + width * job.size.height + width * (y / 2);
        for (const uint8_t* source : { line, next })
            for (size_t x = 0; x < width; ++x)
            {
                const uint8_t* p = source + x * 4;
                *brightness++ = static_cast<uint8_t>(16 + ((47 * p[0] + 157 * p[1] + 16 * p[2] + 128) >> 8));
            }
        for (size_t x = 0; x < width; x += 2)
        {
            const uint8_t* a = line + x * 4;
            const uint8_t* b = next + x * 4;
            const int red = a[0] + a[4] + b[0] + b[4], green = a[1] + a[5] + b[1] + b[5], blue = a[2] + a[6] + b[2] + b[6];
            *colors++ = static_cast<uint8_t>(128 + ((-26 * red - 86 * green + 112 * blue + 512) >> 10));
            *colors++ = static_cast<uint8_t>(128 + ((112 * red - 102 * green - 10 * blue + 512) >> 10));
        }
    }

    void CALLBACK ConvertLines(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK)
    {
        constexpr int kLines = 32;
        Conversion& job = *static_cast<Conversion*>(context);
        for (int first; (first = job.nextLine.fetch_add(kLines)) < job.size.height;)
            for (int y = first; y < std::min(first + kLines, job.size.height); y += 2)
                ConvertTwoLines(job, y);
    }

    // Shares the lines between this thread and the thread pool of Windows. The size must be even.
    void ConvertToNv12(const uint8_t* pixels, PhotoSize size, uint8_t* output)
    {
        constexpr int kHelpers = 7;
        Conversion job{ pixels, size, output, 0 };
        const PTP_WORK work = CreateThreadpoolWork(ConvertLines, &job, nullptr);
        for (int i = 0; work && i < kHelpers; ++i)
            SubmitThreadpoolWork(work);
        ConvertLines(nullptr, &job, nullptr);
        if (!work)
            return;
        WaitForThreadpoolWorkCallbacks(work, TRUE);
        CloseThreadpoolWork(work);
    }

    // Some editions of Windows come without these libraries.
    bool LibrariesAvailable()
    {
        return LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)
            && LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }

    HRESULT CreateType(ComPtr<IMFMediaType>& type, const GUID& format, PhotoSize size, int framesPerSecond)
    {
        HRESULT result = MFCreateMediaType(&type);
        if (FAILED(result))
            return result;
        type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        type->SetGUID(MF_MT_SUBTYPE, format);
        type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        type->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
        type->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
        type->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
        MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, size.width, size.height);
        MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, framesPerSecond, 1);
        return MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    }
}

bool VideoWriter::Open(const std::wstring& path, PhotoSize size, int framesPerSecond)
{
    Close(false);
    if (!LibrariesAvailable())
        return false;
    // Fails when the game already uses another mode for this thread, which works as well.
    comInitialized_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    started_ = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    path_ = path;
    size_ = size;
    framesPerSecond_ = framesPerSecond;
    frame_ = 0;
    if (started_ && SUCCEEDED(Create()))
        return true;
    Close(false);
    return false;
}

HRESULT VideoWriter::Create()
{
    HRESULT result = MFCreateSinkWriterFromURL(path_.c_str(), nullptr, nullptr, &writer_);
    ComPtr<IMFMediaType> output, input;
    if (SUCCEEDED(result))
        result = CreateType(output, MFVideoFormat_H264, size_, framesPerSecond_);
    if (SUCCEEDED(result))
    {
        const double bitrate = kBitsPerPixel * size_.width * size_.height * framesPerSecond_;
        output->SetUINT32(MF_MT_AVG_BITRATE, static_cast<UINT32>(bitrate));
        output->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        result = writer_->AddStream(output.Get(), &stream_);
    }
    if (SUCCEEDED(result))
        result = CreateType(input, MFVideoFormat_NV12, size_, framesPerSecond_);
    if (SUCCEEDED(result))
        result = writer_->SetInputMediaType(stream_, input.Get(), nullptr);
    return SUCCEEDED(result) ? writer_->BeginWriting() : result;
}

// A fault on a thread of the pool would end the game, so missing pixels must not reach the conversion.
bool VideoWriter::Write(const uint8_t* pixels) { return pixels && writer_ && SUCCEEDED(WriteFrame(pixels)); }

HRESULT VideoWriter::WriteFrame(const uint8_t* pixels)
{
    const DWORD length = static_cast<DWORD>(size_.width * size_.height * 3 / 2);
    ComPtr<IMFMediaBuffer> buffer;
    ComPtr<IMFSample> sample;
    BYTE* data = nullptr;
    HRESULT result = MFCreateMemoryBuffer(length, &buffer);
    if (SUCCEEDED(result))
        result = buffer->Lock(&data, nullptr, nullptr);
    if (FAILED(result))
        return result;
    ConvertToNv12(pixels, size_, data);
    buffer->Unlock();
    buffer->SetCurrentLength(length);
    result = MFCreateSample(&sample);
    if (FAILED(result))
        return result;
    sample->AddBuffer(buffer.Get());
    const int64_t start = frame_ * kSecond / framesPerSecond_, end = (frame_ + 1) * kSecond / framesPerSecond_;
    sample->SetSampleTime(start);
    sample->SetSampleDuration(end - start);
    ++frame_;
    return writer_->WriteSample(stream_, sample.Get());
}

bool VideoWriter::Close(bool keep)
{
    const bool complete = keep && frame_ > 0 && writer_ && SUCCEEDED(writer_->Finalize());
    writer_.Reset();
    if (started_)
        MFShutdown();
    if (comInitialized_)
        CoUninitialize();
    started_ = comInitialized_ = false;
    if (!complete && !path_.empty())
        DeleteFileW(path_.c_str());
    path_.clear();
    return complete;
}
