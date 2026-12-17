#include "export.hpp"

#include <commdlg.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <climits>
#include <cwchar>
#include <stdexcept>
#include <string>

namespace mb {
namespace {
using Microsoft::WRL::ComPtr;

struct Apartment {
    Apartment() {
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
            throw std::runtime_error("Could not initialise Windows imaging.");
    }
    ~Apartment() { CoUninitialize(); }
    Apartment(const Apartment&) = delete;
    Apartment& operator=(const Apartment&) = delete;
};

// Encode beside the destination so a failed write cannot truncate an existing image.
struct TemporaryFile {
    wchar_t path[MAX_PATH]{};

    explicit TemporaryFile(const std::wstring& folder) {
        if (!GetTempFileNameW(folder.c_str(), L"mb", 0, path))
            throw std::runtime_error("Could not create the image. Try a different folder.");
    }
    ~TemporaryFile() {
        if (*path) DeleteFileW(path);
    }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    void publish(const wchar_t* destination) {
        if (!MoveFileExW(path, destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not save the image. Try a different name or folder.");
        *path = L'\0';
    }
};

void check(HRESULT status) {
    if (FAILED(status)) throw std::runtime_error("Windows could not write the PNG image.");
}

void encodePng(const wchar_t* path, int width, int height, const std::vector<unsigned char>& rgba) {
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                           IID_PPV_ARGS(factory.GetAddressOf())));
    ComPtr<IWICStream> stream;
    check(factory->CreateStream(&stream));
    check(stream->InitializeFromFilename(path, GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;
    check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    check(encoder->CreateNewFrame(&frame, nullptr));
    check(frame->Initialize(nullptr));
    check(frame->SetSize(width, height));
    auto format = GUID_WICPixelFormat32bppBGRA;
    check(frame->SetPixelFormat(&format));
    if (format != GUID_WICPixelFormat32bppBGRA)
        throw std::runtime_error("Windows could not encode this image as a PNG.");

    // OpenGL starts at the bottom left. WIC takes top-down rows in BGRA order.
    const UINT stride = 4u * width;
    std::vector<unsigned char> row(stride);
    for (int y = height - 1; y >= 0; --y) {
        std::copy_n(rgba.data() + y * row.size(), stride, row.data());
        for (UINT i = 0; i < stride; i += 4) std::swap(row[i], row[i + 2]);
        check(frame->WritePixels(1, stride, stride, row.data()));
    }
    check(frame->Commit());
    check(encoder->Commit());
}
} // namespace

void saveImage(HWND owner, int width, int height, const std::vector<unsigned char>& rgba) {
    try {
        if (width <= 0 || height <= 0 || width > static_cast<int>(UINT_MAX / 4) ||
            rgba.size() != 4ULL * width * height)
            throw std::runtime_error("Could not read the preview image.");

        Apartment apartment;
        wchar_t path[MAX_PATH] = L"Mandelbrot.png";
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof dialog;
        dialog.hwndOwner = owner;
        dialog.lpstrTitle = L"Save image";
        dialog.lpstrFilter = L"PNG image (*.png)\0*.png\0";
        dialog.lpstrDefExt = L"png";
        dialog.lpstrFile = path;
        dialog.nMaxFile = MAX_PATH;
        dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY;
        if (!GetSaveFileNameW(&dialog)) {
            if (CommDlgExtendedError())
                throw std::runtime_error("Could not open the Save image dialog.");
            return;
        }
        if (_wcsicmp(path + dialog.nFileExtension, L"png") != 0)
            throw std::runtime_error("Please use a file name ending in .png.");
        TemporaryFile output(std::wstring(path, dialog.nFileOffset));
        encodePng(output.path, width, height, rgba);
        output.publish(path);
    } catch (const std::exception& error) {
        MessageBoxA(owner, error.what(), "Mandelbrot Screen Saver", MB_ICONERROR);
    }
}
} // namespace mb
