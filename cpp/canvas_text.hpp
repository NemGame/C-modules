#pragma once

#include <string>
#include <filesystem>
#include <vector>
#include <charconv>
#include <vector>
#include <sstream>
#include <cctype>
#include <cwctype>
#include <iostream>

#include <cassert>

#ifndef CANVAS_VERSION
#error "You must include canvas.hpp before including canvas_text.hpp"
#endif

#if CANVAS_VERSION < 2
#error "canvas_text.hpp requires canvas.hpp version 2 or higher"
#endif

#define CANVAS_TEXT_VERSION CanvasText::version

/** IMPORTANT: HOW TO USE
 * If you wish to set CANVAS_TEXT_LOAD_DEFAULT_FONT to 1, you must include the default font data header before including this file:
 * #include "default_font_data.hpp"
 */
#define CANVAS_TEXT_LOAD_DEFAULT_FONT 0

#pragma region Helpers

#pragma endregion

#ifndef color_t
#error "ERROR WHILE INITIALIZING canvas_text.hpp: color_t was not defined (this is not supposed to happen)"
#endif

#ifndef MAXUINT8
#define MAXUINT8 255
#endif

struct CanvasFont {
	vector<color_t> getSymbol(wchar_t symbol, int fontSize) const {
		// Placeholder implementation
		return vector<color_t>();
	}
	vector<color_t> getSymbol(char symbol, int fontSize) const {
		// Placeholder implementation
		return vector<color_t>();
	}
};

namespace CanvasTextNS {
	namespace Helper {
		vector<color_t> ResizeImage(const vector<color_t>& pixels, size_t originalWidth, size_t originalHeight, size_t newWidth, size_t newHeight);

		char WChar_tToChar(wchar_t wc) {
			if (wc <= 0x7F) {
				return static_cast<char>(wc);
			}
			else {
				return '?';
			}
		}
		wchar_t CharToWChar_t(char c) {
			return static_cast<wchar_t>(c);
		}

		std::string toLower(const std::string& str) {
			std::string lowerStr = str;
			for (char& c : lowerStr) {
				c = std::tolower(c);
			}
			return lowerStr;
		}
		std::wstring toLower(const std::wstring& str) {
			std::wstring lowerStr = str;
			for (wchar_t& c : lowerStr) {
				c = std::towlower(c);
			}
			return lowerStr;
		}
	}
}

template<bool cache = true>
struct CanvasFontSimple : CanvasFont {
private:
	uint8_t symbolLookupTable[MAXUINT8] = { 0 };
	vector<color_t> symbolData[MAXUINT8];
	uint16_t defaultFontSize = 16;
#if cache
	unordered_map<uint16_t, vector<vector<color_t>>> symbolCache;
#endif
public:
	CanvasFontSimple(uint16_t fontSize = 16) : defaultFontSize(fontSize) { InitializeSymbolLookupTable({}); }
	void InitializeSymbolLookupTable(const unordered_map<char, uint8_t>& lookup) {
		if (lookup.size() == 0) {
			for (uint8_t i = 0; i <= MAXUINT8 - 1; ++i) {
				symbolLookupTable[i] = i;
			}
			return;
		}
		for (const auto& [symbol, index] : lookup) {
			symbolLookupTable[static_cast<uint8_t>(symbol)] = index;
		}
	}
	void LoadSymbolData(const unordered_map<char, vector<color_t>>& data) {
		for (const auto& [symbol, pixels] : data) {
			symbolData[getSymbolIndex(symbol)] = pixels;
		}
	}
	inline uint8_t getSymbolIndex(char symbol) const {
		return symbolLookupTable[static_cast<uint8_t>(symbol)];
	}
	inline vector<color_t> getSymbol(char symbol) const {
		return symbolData[getSymbolIndex(symbol)];
	}
	inline vector<color_t> getSymbol(wchar_t symbol) const { return getSymbol(CanvasTextNS::Helper::WChar_tToChar(symbol)); }
	inline vector<color_t> getSymbol(char symbol, int fontSize) {
		if (fontSize == defaultFontSize) return getSymbol(symbol);
#if cache
		const bool fontSizeCached = symbolCache.find(fontSize) != symbolCache.end();
#endif
		const uint8_t symbolIndex = getSymbolIndex(symbol);
#if cache
		if (fontSizeCached) {
			const vector<vector<color_t>>& cachedSymbols = symbolCache.at(fontSize);
			if (cachedSymbols[symbolIndex].size() > 0) return cachedSymbols[symbolIndex];
		}
#endif
		const double ratio = static_cast<double>(fontSize) / defaultFontSize;
		const vector<color_t> originalSymbol = getSymbol(symbol);
		const size_t originalWidth = originalSymbol.size() / defaultFontSize;
		const vector<color_t> resizedSymbol = CanvasTextNS::Helper::ResizeImage(originalSymbol, originalWidth, defaultFontSize, static_cast<size_t>(originalWidth * ratio), fontSize);
#if cache
		if (!fontSizeCached) {
			symbolCache[fontSize] = vector<vector<color_t>>(MAXUINT8 + 1);
		}
		symbolCache[fontSize][symbolIndex] = resizedSymbol;
#endif
		return resizedSymbol;
	}
	inline vector<color_t> getSymbol(wchar_t symbol, int fontSize) { return getSymbol(CanvasTextNS::Helper::WChar_tToChar(symbol), fontSize); }
};

#if CANVAS_TEXT_LOAD_DEFAULT_FONT
static_assert(sizeof(DefaultFontData) > 0);  // default_font_data.hpp must be included before canvas_text.hpp if CANVAS_TEXT_LOAD_DEFAULT_FONT is defined
#include "text/font_data.hpp"
CanvasFontSimple<true>* cachedDefaultFont;
CanvasFontSimple<true> GetDefaultFont(void) {
	if (cachedDefaultFont != nullptr) return *cachedDefaultFont;
#if EXCESSIVE_LOGGING
	wcout << L"Creating font instance" << endl;
#endif
	CanvasFontSimple<true>* font = new CanvasFontSimple<true>(16);
#if EXCESSIVE_LOGGING
	wcout << L"Loading default font data" << endl;
#endif
	font->LoadSymbolData(DefaultFontData);
#if EXCESSIVE_LOGGING
	wcout << L"Font data loaded" << endl;
#endif
	cachedDefaultFont = font;
	return *font;
}
#endif

struct DefaultFont : CanvasFontSimple<true> {
private:
	uint8_t symbolLookupTable[MAXUINT8 + 1] = { 0 };
	vector<color_t> symbolData[MAXUINT8 + 1];
	uint16_t defaultFontSize = 16;
	unordered_map<uint16_t, vector<vector<color_t>>> symbolCache;
public:
	DefaultFont(uint16_t fontSize = 16) : defaultFontSize(fontSize) {}
	inline uint8_t getSymbolIndex(char symbol) const {
		return symbolLookupTable[static_cast<uint8_t>(symbol)];
	}
	inline vector<color_t> getSymbol(char symbol) const {
		return symbolData[getSymbolIndex(symbol)];
	}
	vector<color_t> getSymbol(char symbol, int fontSize) {
		if (fontSize == defaultFontSize) return getSymbol(symbol);
		const bool fontSizeCached = symbolCache.find(fontSize) != symbolCache.end();
		const uint8_t symbolIndex = getSymbolIndex(symbol);
		if (fontSizeCached) {
			const vector<vector<color_t>>& cachedSymbols = symbolCache.at(fontSize);
			if (cachedSymbols[symbolIndex].size() > 0) return cachedSymbols[symbolIndex];
		}
		const double ratio = static_cast<double>(fontSize) / defaultFontSize;
		const vector<color_t> originalSymbol = getSymbol(symbol);
		const size_t originalWidth = originalSymbol.size() / defaultFontSize;
		const vector<color_t> resizedSymbol = CanvasTextNS::Helper::ResizeImage(originalSymbol, originalWidth, defaultFontSize, static_cast<size_t>(originalWidth * ratio), fontSize);
		if (!fontSizeCached) {
			symbolCache[fontSize] = vector<vector<color_t>>(MAXUINT8 + 1);
		}
		symbolCache[fontSize][symbolIndex] = resizedSymbol;
		return resizedSymbol;
	}
};

struct CanvasFontTTF {

};

enum class CanvasFontLoadError {
	Success,
	Unknown,
	FileNotFound,
	MalformedFile,
	UnsupportedFormat,
	UnsupportedFontType,
};
wstring CanvasFontLoadErrorToWString(CanvasFontLoadError error) {
	switch (error) {
	case CanvasFontLoadError::Success: return L"Success";
	case CanvasFontLoadError::Unknown: return L"Unknown error";
	case CanvasFontLoadError::FileNotFound: return L"File not found";
	case CanvasFontLoadError::MalformedFile: return L"Malformed file";
	case CanvasFontLoadError::UnsupportedFormat: return L"Unsupported format";
	case CanvasFontLoadError::UnsupportedFontType: return L"Unsupported font type";
	default: return L"Unknown error";
	}
}

namespace CanvasTextNS {
	namespace Helper {
		vector<color_t> ResizeImage(const vector<color_t>& pixels, size_t originalWidth, size_t originalHeight, size_t newWidth, size_t newHeight) {
			if (originalWidth == newWidth && originalHeight == newHeight) {
				return pixels;
			}
			vector<color_t> resizedPixels(newWidth * newHeight);
			for (size_t y = 0; y < newHeight; ++y) {
				for (size_t x = 0; x < newWidth; ++x) {
					size_t origX = x * originalWidth / newWidth;
					size_t origY = y * originalHeight / newHeight;
					resizedPixels[y * newWidth + x] = pixels[origY * originalWidth + origX];
				}
			}
			return resizedPixels;
		}
	}
	namespace TTF {
		template<typename T, int bias>
		struct BiasedInt {
		private:
			int _bias = bias;
			T value = 0;
			static constexpr double _scalar = static_cast<double>(1ull << _bias);
		public:
			template<typename U>
			BiasedInt(U value) : value(value) {}
			template<typename U> inline T operator+(U number) { return value + number; }
			template<typename U> inline T operator-(U number) { return value - number; }
			template<typename U> inline T operator*(U number) { return value * number; }
			template<typename U> inline T operator/(U number) { return value / number; }
			template<typename U> inline T operator%(U number) { return value % number; }
			inline T raw() const { return value; }
			inline double get() const { return value / _scalar; }
		};
		template<typename T, int frac>
		struct FixedFloat {
		private:
			T value;
			static constexpr double _scalar = static_cast<double>(1ull << frac);
		public:
			template<typename U>
			FixedFloat(U value) : value(static_cast<T>(value* _scalar)) {}
			template<typename U> inline T operator+(U number) { return value + number; }
			template<typename U> inline T operator-(U number) { return value - number; }
			template<typename U> inline T operator*(U number) { return value * number; }
			template<typename U> inline T operator/(U number) { return value / number; }
			template<typename U> inline T operator%(U number) { return value % number; }
			inline T raw() const { return value; }
			inline float get() const { return value / _scalar; }
		};
		using shortFrac = BiasedInt<int16_t, 14>;
		using FWord = int16_t;
		using uFWord = uint16_t;
		using F2Dot14 = FixedFloat<int16_t, 14>;
		using longDateTime = int64_t;
	}
}

class CanvasText {
private:
	inline static std::vector<CanvasFont> loadedFonts{};
	static CanvasFontLoadError LoadTTF(const std::wstring& fontPath, int fontSize) {
		uint64_t fileSize;
		// TODO: Make TTF loading work
		// unique_ptr<uint8_t> ptr = helper::GetFileContent(fontPath, &fileSize);

		//CanvasTextNS::TTF::test();

		return CanvasFontLoadError::Success;
	}
public:
	static constexpr int version = 2;
	static void Init() {
#if CANVAS_TEXT_LOAD_DEFAULT_FONT
		CanvasFontSimple<true> defaultFont = GetDefaultFont();
#endif
	}
	static CanvasFontLoadError LoadFont(const std::wstring& fontPath, int fontSize) {
		if (!std::filesystem::exists(fontPath)) {
			return CanvasFontLoadError::FileNotFound;
		}

		if (CanvasTextNS::Helper::toLower(fontPath.substr(fontPath.find_last_of(L".") + 1)) == L"ttf") {
			return LoadTTF(fontPath, fontSize);
		}

		return CanvasFontLoadError::UnsupportedFontType;
	}
	static void WriteText(Canvas& canvas, const std::wstring& text, int x, int y, int fontSize = 16, color_t color = Canvas::Color::White) {
		CanvasFontSimple<true> font = GetDefaultFont();

		for (size_t i = 0; i < text.size(); ++i) {
			const wchar_t symbol = text[i];
			const vector<color_t> symbolPixels = font.getSymbol(symbol, fontSize);
			if (symbolPixels.empty() || fontSize <= 0) {
				x += max(1, fontSize / 2);
				continue;
			}
			const size_t symbolWidth = symbolPixels.size() / static_cast<size_t>(fontSize);
			if (symbolWidth == 0) {
				x += max(1, fontSize / 2);
				continue;
			}
			for (size_t sy = 0; sy < static_cast<size_t>(fontSize); ++sy) {
				for (size_t sx = 0; sx < symbolWidth; ++sx) {
					const color_t pixelColor = symbolPixels[sy * symbolWidth + sx];
					if ((pixelColor & 0xFF000000) != 0) {
						canvas.drawPixel(x + static_cast<int>(sx), y + static_cast<int>(sy), color);
					}
				}
			}
			x += static_cast<int>(symbolWidth);
		}
	}
};
