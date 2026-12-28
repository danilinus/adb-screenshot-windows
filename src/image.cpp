#include "image.hpp"

#include <wincodec.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>

using winrt::check_hresult;
using winrt::com_ptr;

static com_ptr<IWICImagingFactory> factory() {
    return winrt::create_instance<IWICImagingFactory>(CLSID_WICImagingFactory, CLSCTX_INPROC_SERVER);
}

std::optional<Image> decodePng(const std::string& png) {
    try {
        auto wic = factory();
        com_ptr<IWICStream> stream;
        check_hresult(wic->CreateStream(stream.put()));
        check_hresult(stream->InitializeFromMemory((BYTE*)png.data(), (DWORD)png.size()));
        com_ptr<IWICBitmapDecoder> decoder;
        check_hresult(wic->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.put()));
        com_ptr<IWICBitmapFrameDecode> frame;
        check_hresult(decoder->GetFrame(0, frame.put()));
        com_ptr<IWICBitmapSource> source;
        check_hresult(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, frame.get(), source.put()));

        Image image;
        check_hresult(source->GetSize(&image.width, &image.height));
        if (!image.width || !image.height || image.width > 16384 || image.height > 16384) return std::nullopt;
        image.bgra.resize((size_t)image.width * image.height * 4);
        check_hresult(source->CopyPixels(nullptr, image.width * 4, (UINT)image.bgra.size(), image.bgra.data()));
        return image;
    } catch (const winrt::hresult_error&) {
        return std::nullopt;
    }
}

static bool setData(UINT format, const void* bytes, size_t size) {
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!memory) return false;
    memcpy(GlobalLock(memory), bytes, size);
    GlobalUnlock(memory);
    if (SetClipboardData(format, memory)) return true;
    GlobalFree(memory);
    return false;
}

bool setClipboardImage(HWND owner, const std::string& png, const Image& image) {
    // Строки в DIB идут снизу вверх: так его понимают все программы.
    size_t stride = (size_t)image.width * 4;
    BITMAPINFOHEADER header{sizeof(header), (LONG)image.width, (LONG)image.height, 1, 32, BI_RGB};
    std::vector<BYTE> dib(sizeof(header) + image.bgra.size());
    memcpy(dib.data(), &header, sizeof(header));
    for (UINT y = 0; y < image.height; y++)
        memcpy(dib.data() + sizeof(header) + (image.height - 1 - y) * stride, image.bgra.data() + y * stride, stride);

    bool opened = false;
    for (int attempt = 0; attempt < 20 && !(opened = OpenClipboard(owner)); attempt++) Sleep(10);
    if (!opened) return false;
    EmptyClipboard();
    bool ok = setData(CF_DIB, dib.data(), dib.size());
    setData(RegisterClipboardFormatW(L"PNG"), png.data(), png.size());
    CloseClipboard();
    return ok;
}

// Уведомление обрезает высокие картинки, поэтому снимок телефона уменьшается
// и при нужде ставится по центру прозрачного холста: так он виден целиком.
std::wstring savePreview(const Image& image, const std::wstring& folder, UINT canvasWidth, UINT canvasHeight) {
    try {
        auto wic = factory();
        double k = canvasWidth ? std::min((double)canvasWidth / image.width, (double)canvasHeight / image.height)
                               : std::min(1.0, 600.0 / image.height);
        UINT width = std::max(1u, (UINT)std::lround(image.width * k));
        UINT height = std::max(1u, (UINT)std::lround(image.height * k));
        if (!canvasWidth) canvasWidth = width, canvasHeight = height;

        com_ptr<IWICBitmap> source;
        check_hresult(wic->CreateBitmapFromMemory(image.width, image.height, GUID_WICPixelFormat32bppBGRA, image.width * 4,
                                                  (UINT)image.bgra.size(), (BYTE*)image.bgra.data(), source.put()));
        com_ptr<IWICBitmapScaler> scaler;
        check_hresult(wic->CreateBitmapScaler(scaler.put()));
        check_hresult(scaler->Initialize(source.get(), width, height, WICBitmapInterpolationModeFant));

        std::vector<BYTE> canvas((size_t)canvasWidth * canvasHeight * 4);
        size_t left = (canvasWidth - width) / 2, top = (canvasHeight - height) / 2;
        check_hresult(scaler->CopyPixels(nullptr, canvasWidth * 4, (UINT)(canvas.size() - (top * canvasWidth + left) * 4),
                                         canvas.data() + (top * canvasWidth + left) * 4));

        CreateDirectoryW(folder.c_str(), nullptr);
        // Имя каждый раз новое: система запоминает картинки по пути.
        std::wstring path = folder + L"\\preview-" + std::to_wstring(GetTickCount64()) + L".png";

        com_ptr<IWICStream> stream;
        check_hresult(wic->CreateStream(stream.put()));
        check_hresult(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
        com_ptr<IWICBitmapEncoder> encoder;
        check_hresult(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()));
        check_hresult(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));
        com_ptr<IWICBitmapFrameEncode> frame;
        check_hresult(encoder->CreateNewFrame(frame.put(), nullptr));
        check_hresult(frame->Initialize(nullptr));
        check_hresult(frame->SetSize(canvasWidth, canvasHeight));
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        check_hresult(frame->SetPixelFormat(&format));
        check_hresult(frame->WritePixels(canvasHeight, canvasWidth * 4, (UINT)canvas.size(), canvas.data()));
        check_hresult(frame->Commit());
        check_hresult(encoder->Commit());
        return path;
    } catch (const winrt::hresult_error&) {
        return L"";  // уведомление покажется без картинки
    }
}
