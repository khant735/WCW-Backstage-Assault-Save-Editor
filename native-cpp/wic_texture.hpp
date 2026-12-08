#pragma once
#include "texture_core.hpp"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
namespace wcw {
inline void wic_check(HRESULT hr){if(FAILED(hr))throw std::runtime_error("Windows image decoding failed");}
inline Image load_external_texture(const std::filesystem::path& path){
    using Microsoft::WRL::ComPtr;
    struct Apartment {HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}} apartment;
    if(apartment.hr!=RPC_E_CHANGED_MODE)wic_check(apartment.hr);
    ComPtr<IWICImagingFactory> factory;wic_check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(factory.GetAddressOf())));
    ComPtr<IWICBitmapDecoder> decoder;wic_check(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,decoder.GetAddressOf()));
    ComPtr<IWICBitmapFrameDecode> frame;wic_check(decoder->GetFrame(0,frame.GetAddressOf()));
    UINT w=0,h=0;wic_check(frame->GetSize(&w,&h));if(!w||!h||w>8192||h>8192||std::uint64_t(w)*h>32u*1024u*1024u)throw std::runtime_error("External texture exceeds size limit");
    ComPtr<IWICFormatConverter> converter;wic_check(factory->CreateFormatConverter(converter.GetAddressOf()));
    wic_check(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    Image im{w,h,std::vector<Pixel>(size_t(w)*h)};static_assert(sizeof(Pixel)==4);
    wic_check(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(im.pixels.size()*4),reinterpret_cast<BYTE*>(im.pixels.data())));
    return im;
}
}
