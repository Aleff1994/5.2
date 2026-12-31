#pragma once
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace GuildPng
{
	enum class Result { Ok, Invalid, TooLarge, Empty };

	// Same indices as CreateGuildMark. Zero is reserved for the transparent background.
	inline BYTE Nearest(int red, int green, int blue)
	{
		static const BYTE colors[16][3] = {
			{0,0,0}, {0,0,0}, {128,128,128}, {255,255,255}, {255,0,0}, {255,128,0},
			{255,255,0}, {128,255,0}, {0,255,0}, {0,255,128}, {0,255,255}, {0,128,255},
			{0,0,255}, {128,0,255}, {255,0,255}, {255,0,128}
		};
		int best = INT_MAX;
		BYTE index = 1;
		for (BYTE i = 1; i < 16; ++i)
		{
			const int r = red - colors[i][0], g = green - colors[i][1], b = blue - colors[i][2];
			const int distance = 3*r*r + 4*g*g + 2*b*b;
			if (distance < best)
			{
				best = distance;
				index = i;
			}
		}
		return index;
	}

	inline Result Decode(const wchar_t* path, BYTE* mark)
	{
		using Microsoft::WRL::ComPtr;
		ComPtr<IWICImagingFactory> factory;
		ComPtr<IWICBitmapDecoder> decoder;
		ComPtr<IWICBitmapFrameDecode> frame;
		ComPtr<IWICFormatConverter> rgba;
		GUID format = {};
		UINT w = 0, h = 0;
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
			FAILED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
			FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng ||
			FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h)
			return Result::Invalid;
		if (w > 4096 || h > 4096) return Result::TooLarge;
		if (FAILED(factory->CreateFormatConverter(&rgba)) ||
			FAILED(rgba->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
				nullptr, 0, WICBitmapPaletteTypeCustom)))
			return Result::Invalid;

		// Read a strip at a time to bound memory even for 4096 x 4096 artwork.
		const UINT side = w > h ? w : h;
		const UINT cols = (std::max)(1u, (w * 8 + side / 2) / side);
		const UINT rows = (std::max)(1u, (h * 8 + side / 2) / side);
		std::vector<BYTE> line(w * 4 * 32);
		struct Pixel { UINT r, g, b, alpha, count; };
		Pixel pixels[64] = {};
		for (UINT top = 0; top < h; top += 32)
		{
			const UINT lines = (std::min)(32u, h - top);
			WICRect rect = {0, (INT)top, (INT)w, (INT)lines};
			if (FAILED(rgba->CopyPixels(&rect, w * 4, (UINT)line.size(), line.data())))
				return Result::Invalid;
			for (UINT y = 0; y < lines; ++y)
			{
				const UINT row = (8 - rows) / 2 + (top + y) * rows / h;
				for (UINT x = 0; x < w; ++x)
				{
					const UINT col = (8 - cols) / 2 + x * cols / w;
					Pixel& target = pixels[8 * row + col];
					const BYTE* p = &line[4 * (y * w + x)];
					target.r += p[0] * p[3];
					target.g += p[1] * p[3];
					target.b += p[2] * p[3];
					target.alpha += p[3];
					++target.count;
				}
			}
		}

		BYTE result[64] = {};
		bool visible = false;
		for (int i = 0; i < 64; ++i)
		{
			const Pixel& p = pixels[i];
			if (!p.count || p.alpha < p.count * 128) continue;
			result[i] = Nearest(p.r / p.alpha, p.g / p.alpha, p.b / p.alpha);
			visible = true;
		}
		if (!visible) return Result::Empty;
		memcpy(mark, result, sizeof(result));
		return Result::Ok;
	}

	inline Result Load(const wchar_t* path, BYTE* mark)
	{
		const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		if (FAILED(init) && init != RPC_E_CHANGED_MODE) return Result::Invalid;
		const Result result = Decode(path, mark);
		if (SUCCEEDED(init)) CoUninitialize();
		return result;
	}
}
