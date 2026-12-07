#pragma once
#include <vector>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <unordered_map>
#include <functional>

/* IMPORTANT: HOW TO USE
 * 1. Create a Canvas (e.g. `Canvas canvas(800, 600, L"My Canvas", Canvas::Color::Transparent);`)
 * 2. You must call `canvas.keepRunning()` in a loop to keep the window open and responsive. (e.g. `while (canvas.keepRunning()) { ... }`)
 * 3. You must call `canvas.drawAll()` to update the window with the current pixel buffer. (e.g. `canvas.drawAll();`)
 * You can use the `Canvas::Color` struct to access predefined colors or create your own using the provided static methods.
 *
 * === VERY IMPORTANT!!! ===
 * You must link GDI32.lib on Windows and X11 libraries on Linux when compiling this project.
 * Examples:
 *   Windows: g++ -std=c++17 -o my_program test.cpp -lgdi32
 *   Linux: g++ -std=c++17 -o my_program test.cpp -lX11
 *
 * If used on any other platform, the code will throw an error during compilation and define the macro `CANVAS_ERROR_UNSUPPORTED_PLATFORM`.
 *
 * Example program:
```cpp
    #include "canvas.hpp"

    #include <iostream>

    int main() {
        Canvas canvas(800, 600, L"My Canvas", Canvas::Color::Transparent);
        for(int x = 0; x < 800; ++x) {
            canvas.drawPixel(x, 300, Canvas::Color::Green); // Green horizon line
        }
        canvas.drawLine(0, 1, 500, 300, Canvas::Color::Red); // Red diagonal line

        canvas.drawPixel(400, 300, Canvas::Color::Blue); // Blue center pixel

        std::wcout << L"Canvas Version: " << CANVAS_VERSION << std::endl;

        std::cout << "Pixel at (400, 300): 0x" << std::hex << canvas.getPixel(400, 300) << std::dec << std::endl;
        // Main loop
        while (canvas.keepRunning()) {
            canvas.drawAll();
        }

        return 0;
    }
```
*/
#define CANVAS_VERSION Canvas::version

#if not defined(_WIN32) && not defined(__linux__)
#error "The canvas.hpp library only supports Windows and Linux platforms."
#define CANVAS_ERROR_UNSUPPORTED_PLATFORM
#endif

// Platform-specific headers
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#pragma comment(lib, "gdi32.lib")
#ifndef GET_X_LPARAM
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#endif
#ifndef GET_Y_LPARAM
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))
#endif
// DPI Awareness for Windows 10/11
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif
#elif defined(__linux__)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <sys/select.h>
#include <sys/time.h>
#endif

#define CANVAS_COLOR_TYPE uint32_t

#ifndef color_t
#define color_t CANVAS_COLOR_TYPE
#define COLOR_T_DEFINED_BY_CANVAS
#endif

class Canvas {
#ifndef COLOR_T_DEFINED_BY_CANVAS
	using color_t = CANVAS_COLOR_TYPE;
#endif
public:
    // Uses ARGB format for colors (0xAARRGGBB)
    struct Color {
    private:
        inline static std::unordered_map<std::wstring, color_t> SavedColors;
    public:
        static void SaveColor(const std::wstring& name, color_t color) {
            SavedColors[name] = color;
        }
		static void SaveColor(const std::wstring& name, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
			SavedColors[name] = rgba(r, g, b, a);
		}
        static color_t GetColor(const std::wstring& name) {
            auto it = SavedColors.find(name);
            if (it != SavedColors.end()) {
                return it->second;
            }
            return 0xFF000000; // Default to black if not found
        }
        Color() = delete; // Prevent instantiation of the Color struct
        template<typename T>
        Color(const T&) = delete; // Prevent instantiation of the Color struct
		static constexpr color_t Red = 0xFFFF0000;
		static constexpr color_t Green = 0xFF00FF00;
		static constexpr color_t Blue = 0xFF0000FF;
		static constexpr color_t White = 0xFFFFFFFF;
		static constexpr color_t Gray = 0xFF808080;
		static constexpr color_t Black = 0xFF000000;
		static constexpr const color_t* NullPtr = &Black;
		static constexpr color_t Yellow = 0xFFFFFF00;
        static constexpr color_t Cyan = 0xFF00FFFF;
        static constexpr color_t Magenta = 0xFFFF00FF;
        static constexpr color_t Transparent = 0x00000000;
        inline static const color_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
            return (static_cast<color_t>(a) << 24) |
                (static_cast<color_t>(r) << 16) |
                (static_cast<color_t>(g) << 8) |
                static_cast<color_t>(b);
        }
        inline static const color_t rgb(uint8_t r, uint8_t g, uint8_t b) {
            return rgba(r, g, b, 255);
        }
        inline static const color_t argb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
            return (static_cast<color_t>(a) << 24) |
                (static_cast<color_t>(r) << 16) |
                (static_cast<color_t>(g) << 8) |
                static_cast<color_t>(b);
        }
		inline static const color_t yuv(float y, float u, float v) {
			const float U = u - 128.0f, V = v - 128.0f;
			const int r = static_cast<int>(y + 1.402f * V);
			const int g = static_cast<int>(y - 0.344136f * U - 0.714136f * V);
			const int b = static_cast<int>(y + 1.772f * U);
			return rgb(
				static_cast<uint8_t>(std::clamp(r, 0, 255)),
				static_cast<uint8_t>(std::clamp(g, 0, 255)),
				static_cast<uint8_t>(std::clamp(b, 0, 255))
			);
		}
        inline static const color_t hsl(float h, float s, float l) {
            float c = (1 - std::abs(2 * l - 1)) * s;
            float x = c * (1 - static_cast<float>(std::abs(std::fmod(h / 60.0f, 2) - 1)));
            float m = l - c / 2;

            float r = 0, g = 0, b = 0;

            if (h >= 0 && h < 60) {
                r = c; g = x; b = 0;
            }
            else if (h >= 60 && h < 120) {
                r = x; g = c; b = 0;
            }
            else if (h >= 120 && h < 180) {
                r = 0; g = c; b = x;
            }
            else if (h >= 180 && h < 240) {
                r = 0; g = x; b = c;
            }
            else if (h >= 240 && h < 300) {
                r = x; g = 0; b = c;
            }
            else if (h >= 300 && h < 360) {
                r = c; g = 0; b = x;
            }

            return rgba(static_cast<uint8_t>((r + m) * 255),
                static_cast<uint8_t>((g + m) * 255),
                static_cast<uint8_t>((b + m) * 255));
        }
        inline static const color_t hsla(float h, float s, float l, float a) {
            return (static_cast<color_t>(a * 255) << 24) | (hsl(h, s, l) & 0x00FFFFFF);
        }
        inline static const color_t mix(color_t color1, color_t color2, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            uint8_t a = static_cast<uint8_t>(a1 + t * (a2 - a1));
            uint8_t r = static_cast<uint8_t>(r1 + t * (r2 - r1));
            uint8_t g = static_cast<uint8_t>(g1 + t * (g2 - g1));
            uint8_t b = static_cast<uint8_t>(b1 + t * (b2 - b1));

            return rgba(r, g, b, a);
        }
        inline static const color_t invert(color_t color) {
            uint8_t a = (color >> 24) & 0xFF;
            uint8_t r = (color >> 16) & 0xFF;
            uint8_t g = (color >> 8) & 0xFF;
            uint8_t b = color & 0xFF;

            return rgba(255 - r, 255 - g, 255 - b, a);
        }
        inline static const color_t grayscale(color_t color) {
            uint8_t a = (color >> 24) & 0xFF;
            uint8_t r = (color >> 16) & 0xFF;
            uint8_t g = (color >> 8) & 0xFF;
            uint8_t b = color & 0xFF;

            uint8_t gray = static_cast<uint8_t>(0.299 * r + 0.587 * g + 0.114 * b);
            return rgba(gray, gray, gray, a);
        }
        inline static const color_t blend(color_t color1, color_t color2) {
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            // Simple average blending
            uint8_t a = static_cast<uint8_t>((a1 + a2) / 2);
            uint8_t r = static_cast<uint8_t>((r1 + r2) / 2);
            uint8_t g = static_cast<uint8_t>((g1 + g2) / 2);
            uint8_t b = static_cast<uint8_t>((b1 + b2) / 2);

            return rgba(r, g, b, a);
        }
        inline static const color_t add(color_t color1, color_t color2) {
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            // Additive blending with clamping
            uint8_t a = min(255, a1 + a2);
            uint8_t r = min(255, r1 + r2);
            uint8_t g = min(255, g1 + g2);
            uint8_t b = min(255, b1 + b2);

            return rgba(r, g, b, a);
        }
        inline static const color_t subtract(color_t color1, color_t color2) {
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            // Subtractive blending with clamping
            uint8_t a = max(0, a1 - a2);
            uint8_t r = max(0, r1 - r2);
            uint8_t g = max(0, g1 - g2);
            uint8_t b = max(0, b1 - b2);

            return rgba(r, g, b, a);
        }
        inline static const color_t multiply(color_t color1, color_t color2) {
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            // Multiplicative blending
            uint8_t a = static_cast<uint8_t>((a1 * a2) / 255);
            uint8_t r = static_cast<uint8_t>((r1 * r2) / 255);
            uint8_t g = static_cast<uint8_t>((g1 * g2) / 255);
            uint8_t b = static_cast<uint8_t>((b1 * b2) / 255);

            return rgba(r, g, b, a);
        }
        inline static const color_t divide(color_t color1, color_t color2) {
            uint8_t a1 = (color1 >> 24) & 0xFF;
            uint8_t r1 = (color1 >> 16) & 0xFF;
            uint8_t g1 = (color1 >> 8) & 0xFF;
            uint8_t b1 = color1 & 0xFF;

            uint8_t a2 = (color2 >> 24) & 0xFF;
            uint8_t r2 = (color2 >> 16) & 0xFF;
            uint8_t g2 = (color2 >> 8) & 0xFF;
            uint8_t b2 = color2 & 0xFF;

            // Avoid division by zero
            auto safeDivide = [](uint8_t num, uint8_t denom) -> uint8_t {
                return denom == 0 ? 255 : min(255, static_cast<int>(num * 255 / denom));
                };

            uint8_t a = safeDivide(a1, a2);
            uint8_t r = safeDivide(r1, r2);
            uint8_t g = safeDivide(g1, g2);
            uint8_t b = safeDivide(b1, b2);

            return rgba(r, g, b, a);
        }
        inline static const color_t lighten(color_t color, float factor) {
            factor = std::clamp(factor, 0.0f, 1.0f);
            uint8_t a = (color >> 24) & 0xFF;
            uint8_t r = (color >> 16) & 0xFF;
            uint8_t g = (color >> 8) & 0xFF;
            uint8_t b = color & 0xFF;

            r = static_cast<uint8_t>(r + (255 - r) * factor);
            g = static_cast<uint8_t>(g + (255 - g) * factor);
            b = static_cast<uint8_t>(b + (255 - b) * factor);

            return rgba(r, g, b, a);
        }
        inline static const color_t darken(color_t color, float factor) {
            factor = std::clamp(factor, 0.0f, 1.0f);
            uint8_t a = (color >> 24) & 0xFF;
            uint8_t r = (color >> 16) & 0xFF;
            uint8_t g = (color >> 8) & 0xFF;
            uint8_t b = color & 0xFF;

            r = static_cast<uint8_t>(r * (1.0f - factor));
            g = static_cast<uint8_t>(g * (1.0f - factor));
            b = static_cast<uint8_t>(b * (1.0f - factor));

            return rgba(r, g, b, a);
        }
    };
    const std::vector<color_t>& getPixelBuffer() const {
        return pixelBuffer;
    }
    const std::pair<int, int> getSize() const {
        return { width, height };
    }
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    struct ICanvasDrawable{
		virtual void DrawOnCanvas(Canvas& canvas, int offsetX = 0, int offsetY = 0, bool additive = false) = 0;
    };
    struct Shape : public ICanvasDrawable {
    private:
		size_t width, height;
        std::vector<color_t> pixels;
    public:
		size_t defaultOffsetX{ 0 }, defaultOffsetY{ 0 };
        vector<ICanvasDrawable*> children;
		Shape AddChild(ICanvasDrawable* child) {
			children.push_back(child);
			return *this;
		}
		const std::vector<color_t>& getPixels() const { return pixels; }
		const color_t getPixel(size_t x, size_t y) const {
			if (x < width && y < height) {
				return pixels[y * width + x];
			}
			return 0xFF000000; // Return black for out-of-bounds
		}
		const std::pair<size_t, size_t> getSize() const { return { width, height }; }
		const size_t getWidth() const { return width; }
		const size_t getHeight() const { return height; }
		const Shape* drawPixel(size_t x, size_t y, color_t color) {
			if (x >= 0 && x < static_cast<int>(width) && y >= 0 && y < static_cast<int>(height)) {
				pixels[static_cast<size_t>(y) * width + x] = color;
			}
			return this;
		}
		const Shape* drawCircle(size_t xc, size_t yc, size_t r, color_t color) {
			size_t x = 0;
			size_t y = r;
			size_t d = 3 - 2 * r; // Initial decision parameter
			auto plot8 = [&](size_t x, size_t y) {
				drawPixel(xc + x, yc + y, color);
				drawPixel(xc - x, yc + y, color);
				drawPixel(xc + x, yc - y, color);
				drawPixel(xc - x, yc - y, color);
				drawPixel(xc + y, yc + x, color);
				drawPixel(xc - y, yc + x, color);
				drawPixel(xc + y, yc - x, color);
				drawPixel(xc - y, yc - x, color);
				};
			plot8(x, y);
			while (y >= x) {
				x++;
				if (d > 0) {
					y--;
					d = d + 4 * (x - y) + 10;
				}
				else d = d + 4 * x + 6;
				plot8(x, y);
			}
			return this;
		}
		const Shape* drawLine(size_t x1, size_t y1, size_t x2, size_t y2, color_t color) {
			ptrdiff_t dx = diff(x2, x1), dy = diff(y2, y1);
			int8_t sx = (x1 < x2) ? 1 : -1;
            int8_t sy = (y1 < y2) ? 1 : -1;
            ptrdiff_t err = dx - dy;
			while (true) {
				drawPixel(x1, y1, color);
				if (x1 == x2 && y1 == y2) break;
				ptrdiff_t e2 = 2 * err;
				if (e2 > -dy) { err -= dy; x1 += sx; }
				if (e2 < dx) { err += dx; y1 += sy; }
			}
			return this;
		}
		const Shape* drawRect(size_t x, size_t y, int w, int h, color_t color) {
			for (int i = 0; i < w; ++i) {
				drawPixel(x + i, y, color); // Top edge
				drawPixel(x + i, y + h - 1, color); // Bottom edge
			}
			for (int j = 0; j < h; ++j) {
				drawPixel(x, y + j, color); // Left edge
				drawPixel(x + w - 1, y + j, color); // Right edge
			}
			return this;
		}
		const Shape* drawFilledRect(size_t x, size_t y, int w, int h, color_t color) {
			for (int j = 0; j < h; ++j) {
				for (int i = 0; i < w; ++i) {
					drawPixel(x + i, y + j, color);
				}
			}
			return this;
		}
		const Shape* drawShape(const Shape& shape, size_t offsetX = 0, size_t offsetY = 0, bool additive = false) {
			const auto& pixels = shape.getPixels();
			const std::pair<size_t, size_t> size = shape.getSize();
			size_t shapeWidth = size.first;
			size_t shapeHeight = size.second;
			for (size_t y = 0; y < shapeHeight; ++y) {
				for (size_t x = 0; x < shapeWidth; ++x) {
					color_t color = shape.getPixel(x, y);
                    if (color == Color::Transparent) continue;
					if (additive) {
						color_t existingColor = getPixel(x + offsetX, y + offsetY);
						color_t blendedColor = Color::add(existingColor, color);
						drawPixel(x + offsetX, y + offsetY, blendedColor);
                    }
					else {
						drawPixel(x + offsetX, y + offsetY, color);
					}
				}
			}
			return this;
		}
		const Shape* floodFill(int x, int y, color_t newColor, bool ignoreCorners = true) {
			if (x < 0 || x >= static_cast<int>(width) || y < 0 || y >= static_cast<int>(height)) return this;
			color_t targetColor = pixels[static_cast<size_t>(y) * width + x];
			if (targetColor == newColor) return this;
			std::vector<std::pair<int, int>> stack;
			stack.emplace_back(x, y);
			while (!stack.empty()) {
				auto [cx, cy] = stack.back();
				stack.pop_back();
				if (cx < 0 || cx >= static_cast<int>(width) || cy < 0 || cy >= static_cast<int>(height)) continue;
				if (pixels[static_cast<size_t>(cy) * width + cx] != targetColor) continue;
				pixels[static_cast<size_t>(cy) * width + cx] = newColor;
				stack.emplace_back(cx + 1, cy);
				stack.emplace_back(cx - 1, cy);
				stack.emplace_back(cx, cy + 1);
				stack.emplace_back(cx, cy - 1);
				if (!ignoreCorners) {
					stack.emplace_back(cx + 1, cy + 1);
					stack.emplace_back(cx - 1, cy + 1);
					stack.emplace_back(cx + 1, cy - 1);
					stack.emplace_back(cx - 1, cy - 1);
				}
			}
			return this;
		}
		void DrawOnCanvas(Canvas& canvas, int offsetX = 0, int offsetY = 0, bool additive = false) override {
            canvas.drawShape(*this, offsetX + defaultOffsetX, offsetY + defaultOffsetY, additive);
            for (ICanvasDrawable* child : children) child->DrawOnCanvas(canvas, offsetX + defaultOffsetX, offsetY + defaultOffsetY, additive);
		}
        Shape() : width(0), height(0), pixels() {}
        Shape(size_t size, color_t backgroundColor) : width(size), height(size), pixels(size* size, backgroundColor) {}
		Shape(size_t width, size_t height, color_t backgroundColor) : width(width), height(height), pixels(width* height, backgroundColor) {}
    };
    struct EventInfo {
    private:
        struct _KeyInfo {
            bool isPressed{ false };
            uint32_t keyCode{ 0 };
			bool isControlPressed{ false };
			bool isShiftPressed{ false };
			bool isAltPressed{ false };
			_KeyInfo(uint32_t keyCode = 0, bool isPressed = false, bool isControlPressed = false, bool isShiftPressed = false, bool isAltPressed = false)
				: keyCode(keyCode), isPressed(isPressed), isControlPressed(isControlPressed), isShiftPressed(isShiftPressed), isAltPressed(isAltPressed) {
			}
        };
        vector<uint32_t> keysDown{};
    public:
        std::pair<size_t, size_t> mousePosition{ 0,0 };
        std::pair<size_t, size_t> windowPosition{ 0,0 };
		std::pair<size_t, size_t> windowSize{ 0,0 };
        ptrdiff_t ScrollDelta{ 0 };
        ptrdiff_t HScrollDelta{ 0 };
        ptrdiff_t totalScroll{ 0 };
        ptrdiff_t totalHScroll{ 0 };
        _KeyInfo keyInfo;

#ifdef _WIN32
        void __manageKeyPress(uint32_t keyCode, bool isPressed, Canvas& canvas) {
            bool isDown = std::find(keysDown.begin(), keysDown.end(), keyCode) != keysDown.end();
            if (isDown && !isPressed) {
                keysDown.erase(std::remove(keysDown.begin(), keysDown.end(), keyCode), keysDown.end());
            }
            else if (!isDown && isPressed) {
                keysDown.push_back(keyCode);
                canvas.callEvent(CanvasEvent::KeyPress);
            }
        }
#endif
    };
    EventInfo eventInfo;
	void updateEventInfo() {
        eventInfo.windowSize = { static_cast<size_t>(width), static_cast<size_t>(height) };
	}
    enum class CanvasEvent {  // TODO: EventInfo
        Frame = 0,
        Draw,
        WindowOpen,
        WindowClose,
        WindowResize,
        WindowMove,
        FullscreenToggle,
        LeftClick,
        LeftClickUp,
        RightClick,
        RightClickUp,
        MiddleClick,
        MiddleClickUp,
        ScrollWheel,
        HScrollWheel,
        HorizontalScrollWheel = HScrollWheel,
        MouseWheel = ScrollWheel,
        MouseButton1 = LeftClick,
		MouseButton1Up = LeftClickUp,
        MouseButton2 = RightClick,
		MouseButton2Up = RightClickUp,
        MouseButton3 = MiddleClick,
		MouseButton3Up = MiddleClickUp,
        MouseButton4,
        MouseButton5,
        MouseButton6 = ScrollWheel,
        MouseButton7 = HScrollWheel,
        KeyDown,
		KeyUp,
        KeyPress,
        MouseMove
    };
#define CANVAS_EVENT_TYPE std::function<void(Canvas&)>
    struct CanvasOptions {
    private:
        struct _Internal {
            bool titlebar = true;
        };
        struct _Values {
        private:
            struct _Box {
                int Top, Right, Bottom, Left;
				_Box(int top, int right, int bottom, int left) : Top(top), Right(right), Bottom(bottom), Left(left) {}
            };
        public:
			_Box ResizeBounds = { 5, 5, 5, 5 };
			int MovableTitlebarHeight = 30;
        };
    public:
		bool Caption = true;
        bool Resizable = true;
        bool Movable = true;
        bool AlwaysOnTop = false;
		bool Transparent = false;
		bool Borderless = false;
		bool Fullscreen = false;
		bool Maximized = false;
		bool Minimized = false;
		bool Decorated = true;
		bool VSync = true;
		bool Menu = true;

        _Values ChangeableValues;
        std::unordered_map<CanvasEvent, std::vector<CANVAS_EVENT_TYPE>> registeredEvents{ {CanvasEvent::WindowResize, {[](Canvas& canvas) {canvas.updateEventInfo();canvas.drawAll();}}}, {CanvasEvent::WindowOpen, {[](Canvas& canvas) {canvas.updateEventInfo();}}} };
    protected:
        _Internal internal;
    public:
		const CanvasOptions& RemoveTitlebar() { Caption = false; Menu = false; internal.titlebar = false; return *this; }
        size_t registerEvent(CanvasEvent event, CANVAS_EVENT_TYPE callback, size_t insertIndex = MAXSIZE_T) {
            if (registeredEvents.find(event) == registeredEvents.end()) {
                registeredEvents[event] = std::vector<CANVAS_EVENT_TYPE>();
            }
            if (insertIndex >= registeredEvents[event].size()) {
                registeredEvents[event].push_back(callback);
                return registeredEvents[event].size() - 1;
            } else {
                registeredEvents[event].insert(registeredEvents[event].begin() + insertIndex, callback);
                return insertIndex;
            }
        }
		bool unregisterEvent(CanvasEvent event, size_t index) {
			if (registeredEvents.find(event) != registeredEvents.end()) {
				auto& callbacks = registeredEvents[event];
				if (index < callbacks.size()) {
					callbacks.erase(callbacks.begin() + index);
					return true;
				}
			}
			return false;
		}
        void callEvent(CanvasEvent event, Canvas& canvas) {
            if (!registeredEvents.empty() && registeredEvents.find(event) != registeredEvents.end()) {
                for (const auto& callback : registeredEvents[event]) {
                    callback(canvas);
                }
            }
        }
		void clearEvents(CanvasEvent event) {
			if (registeredEvents.find(event) != registeredEvents.end()) {
				registeredEvents[event].clear();
			}
		}
		void clearEvents() {
			registeredEvents.clear();
		}
        static CanvasOptions GetDebugOptions() {
            CanvasOptions options;
            options.registerEvent(Canvas::CanvasEvent::LeftClick, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] Clicked at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::LeftClickUp, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] ClickedUp at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::RightClick, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] RClicked at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::RightClickUp, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] RClickedUp at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::MiddleClick, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] MClicked at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::MiddleClickUp, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] MClickedUp at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::MouseButton4, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] MouseButton4 at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::MouseButton5, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] MouseButton5 at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::KeyDown, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] KeyDown: " << canvas.eventInfo.keyInfo.keyCode << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::KeyUp, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] KeyUp: " << canvas.eventInfo.keyInfo.keyCode << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::KeyPress, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] KeyPress: " << canvas.eventInfo.keyInfo.keyCode << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::ScrollWheel, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] ScrollWheel: " << canvas.eventInfo.ScrollDelta << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::HScrollWheel, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] HScrollWheel: " << canvas.eventInfo.HScrollDelta << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::MouseMove, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] MouseMove at: " << canvas.eventInfo.mousePosition.first << L", " << canvas.eventInfo.mousePosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::WindowResize, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] WindowResize at: " << canvas.eventInfo.windowSize.first << L", " << canvas.eventInfo.windowSize.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::WindowMove, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] WindowMove at: " << canvas.eventInfo.windowPosition.first << L", " << canvas.eventInfo.windowPosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::WindowClose, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] WindowClose at: " << canvas.eventInfo.windowPosition.first << L", " << canvas.eventInfo.windowPosition.second << endl;}, 0);
            options.registerEvent(Canvas::CanvasEvent::WindowOpen, [&](Canvas& canvas) {wcout << L"[" << to_wstring(chrono::steady_clock::now()) << L"] WindowOpen at: " << canvas.eventInfo.windowPosition.first << L", " << canvas.eventInfo.windowPosition.second << endl;}, 0);

            return options;
        }
#ifdef _WIN32
		void ApplyOn(const Canvas& canvas) const {
			LONG_PTR style = canvas.GetWindowStyle();

			// Remove base window styles to rebuild from scratch
			style &= ~(WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_SYSMENU | WS_MAXIMIZE | WS_MINIMIZE | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);

			// Apply caption and related styles
			if (Caption) {
				style |= WS_CAPTION;
				if (Menu) style |= WS_SYSMENU;
				style |= WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
			} else {
				// When removing caption, also remove sysmenu and minimize/maximize buttons
				style &= ~(WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
			}

			// Apply resize frame
			if (Resizable) {
				style |= WS_THICKFRAME;
			}

			// Apply border
			if (!Borderless) {
				style |= WS_BORDER;
			}

			// Apply window states
			if (Maximized) style |= WS_MAXIMIZE;
			if (Minimized) style |= WS_MINIMIZE;

			canvas.SetWindowStyle(style);
		}
		const std::pair<bool, LRESULT> AnswerEvent(UINT event, WPARAM wParam, LPARAM lParam, HWND hwnd) {
			switch (event) {
			case WM_NCPAINT: {
				if (!internal.titlebar) {
					return {true, 0};
				}
				break;
			}
			case WM_ACTIVATE: {
				if (!internal.titlebar) {
					InvalidateRect(hwnd, NULL, FALSE);
					return { true, 0 };
				}
				break;
			}
			case WM_NCACTIVATE: {
				if (!internal.titlebar) {
					return { true, TRUE };
				}
				break;
			}
			case WM_NCCALCSIZE: {
				if (!internal.titlebar) {
					return { true, 0 };
				}
				break;
			}
			case WM_NCHITTEST: {
				RECT rect;
				GetWindowRect(hwnd, &rect);

				int x = GET_X_LPARAM(lParam);
				int y = GET_Y_LPARAM(lParam);

				if (Resizable) {
					// Check corners (8-directional resize)
					if (x < rect.left + ChangeableValues.ResizeBounds.Left && y < rect.top + ChangeableValues.ResizeBounds.Top)
						return { true, HTTOPLEFT };
					if (x > rect.right - ChangeableValues.ResizeBounds.Right && y < rect.top + ChangeableValues.ResizeBounds.Top)
						return { true, HTTOPRIGHT };
					if (x < rect.left + ChangeableValues.ResizeBounds.Left && y > rect.bottom - ChangeableValues.ResizeBounds.Bottom)
						return { true, HTBOTTOMLEFT };
					if (x > rect.right - ChangeableValues.ResizeBounds.Right && y > rect.bottom - ChangeableValues.ResizeBounds.Bottom)
						return { true, HTBOTTOMRIGHT };

					// Check edges
					if (x < rect.left + ChangeableValues.ResizeBounds.Left)
						return { true, HTLEFT };
					if (x > rect.right - ChangeableValues.ResizeBounds.Right)
						return { true, HTRIGHT };
					if (y < rect.top + ChangeableValues.ResizeBounds.Top)
                        return { true, HTTOP };
                    if (y > rect.bottom - ChangeableValues.ResizeBounds.Bottom)
                        return { true, HTBOTTOM };

                    if (!Movable) return { true, HTCLIENT };
                }
                if (Movable) {
                    if (y >= rect.top && y <= rect.top + ChangeableValues.MovableTitlebarHeight) {
                        return { true, HTCAPTION }; // Allow dragging the window
                    }

                    return { true, HTCLIENT };
                }
                break;
            }
			}
			return { false, 0 };
		}
#endif
    };
protected:
    CanvasOptions currentOptions;
    template<typename T, typename U>
	static T abs(const U& value) {
		return (value < 0) ? -value : value;
	}
    template<typename T>
	inline static T diff(const T& a, const T& b) {
		return (a > b) ? (a - b) : (b - a);
	}
    template<typename T>
	inline static T min_(const T& a, const T& b) {
		return (a < b) ? a : b;
	}
private:
	int width;
	int height;
	std::vector<color_t> pixelBuffer;
	bool isRunning = true;
	bool windowReady = false;

	color_t backgroundColor = Color::Black;

	void resize(int newWidth, int newHeight) {
		if (newWidth <= 0 || newHeight <= 0) return;
		std::vector<color_t> newBuffer(static_cast<size_t>(newWidth) * newHeight, backgroundColor);
		for (int y = 0; y < min_(height, newHeight); ++y) {
			for (int x = 0; x < min_(width, newWidth); ++x) {
				newBuffer[y * newWidth + x] = pixelBuffer[y * width + x];
			}
		}
		pixelBuffer = std::move(newBuffer);
		width = newWidth;
		height = newHeight;
	}

	void SetEventInfoPair(std::pair<size_t, size_t>& pair, LPARAM lParam) {
		pair.first = static_cast<size_t>(GET_X_LPARAM(lParam));
		pair.second = static_cast<size_t>(GET_Y_LPARAM(lParam));
	}
    // --- Platform Specific Window Members ---
#if defined(_WIN32)
	HWND hwnd = nullptr;
	HDC hdc = nullptr;
	static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
		Canvas* canvas = reinterpret_cast<Canvas*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

		switch (uMsg) {
		case WM_CREATE: {
			// Enable per-monitor DPI awareness for non-client area
			typedef BOOL(WINAPI* EnableNonClientDpiScaling_t)(HWND);
			HMODULE user32Module = GetModuleHandleW(L"user32.dll");
			if (user32Module) {
				EnableNonClientDpiScaling_t EnableNonClientDpiScalingFunc = 
					reinterpret_cast<EnableNonClientDpiScaling_t>(GetProcAddress(user32Module, "EnableNonClientDpiScaling"));
				if (EnableNonClientDpiScalingFunc) {
					EnableNonClientDpiScalingFunc(hwnd);
				}
			}
			return 0;
		}
		case WM_DPICHANGED: {
			// Handle DPI change (e.g., moving window between monitors with different DPI)
			if (canvas) {
				RECT* suggested = reinterpret_cast<RECT*>(lParam);
				SetWindowPos(hwnd, NULL, 
					suggested->left, suggested->top,
					suggested->right - suggested->left, 
					suggested->bottom - suggested->top,
					SWP_NOZORDER | SWP_NOACTIVATE);
				canvas->callEvent(CanvasEvent::WindowResize);
			}
			return 0;
		}
		case WM_CLOSE: // User clicked the X button
			if (canvas) canvas->callEvent(CanvasEvent::WindowClose);
			if (canvas) canvas->isRunning = false;
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0); // Safely push a WM_QUIT to the loop
			return 0;
		case WM_SIZE: {
			if (canvas) {
				canvas->resize(LOWORD(lParam), HIWORD(lParam));
				canvas->callEvent(CanvasEvent::WindowResize);
			}
			return 0;
		}
        case WM_LBUTTONDOWN: {
			if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::LeftClick);
			}
            return 0;
        }
        case WM_LBUTTONUP: {
            if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
                canvas->callEvent(CanvasEvent::LeftClickUp);
            }
            return 0;
        }
        case WM_RBUTTONDOWN: {
			if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::RightClick);
			}
            return 0;
        }
        case WM_RBUTTONUP: {
            if (canvas) {
				canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::RightClickUp);
            }
            return 0;
        }
        case WM_MBUTTONDOWN: {
			if (canvas) {
				canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::MiddleClick);
			}
            return 0;
        }
        case WM_MBUTTONUP: {
            if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::MiddleClickUp);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				canvas->callEvent(CanvasEvent::MouseMove);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (canvas) {
                canvas->eventInfo.ScrollDelta = GET_WHEEL_DELTA_WPARAM(wParam);
                canvas->eventInfo.totalScroll += canvas->eventInfo.ScrollDelta;
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
                canvas->callEvent(CanvasEvent::ScrollWheel);
            }
            return 0;
        }
        case WM_MOUSEHWHEEL: {
            if (canvas) {
                canvas->eventInfo.HScrollDelta = GET_WHEEL_DELTA_WPARAM(wParam);
                canvas->eventInfo.totalHScroll += canvas->eventInfo.HScrollDelta;
                canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
                canvas->callEvent(CanvasEvent::HScrollWheel);
            }
            return 0;
        }
        case WM_XBUTTONDOWN: {
            if (canvas) {
				uint8_t button = GET_XBUTTON_WPARAM(wParam);
				canvas->SetEventInfoPair(canvas->eventInfo.mousePosition, lParam);
				if (button == XBUTTON1) {
					canvas->callEvent(CanvasEvent::MouseButton4);
				}
				else if (button == XBUTTON2) {
					canvas->callEvent(CanvasEvent::MouseButton5);
				}
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (canvas) {
				bool isControlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
				bool isShiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
				bool isAltPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
                const uint32_t keyCode = static_cast<uint32_t>(wParam);
                canvas->eventInfo.keyInfo = { keyCode, true, isControlPressed, isShiftPressed, isAltPressed };
                canvas->eventInfo.__manageKeyPress(keyCode, true, *canvas);
				canvas->callEvent(CanvasEvent::KeyDown);
            }
            return 0;
        }
        case WM_KEYUP: {
            if (canvas) {
                bool isControlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                bool isShiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                bool isAltPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
                const uint32_t keyCode = static_cast<uint32_t>(wParam);
                canvas->eventInfo.keyInfo = { keyCode, false, isControlPressed, isShiftPressed, isAltPressed };
                canvas->eventInfo.__manageKeyPress(keyCode, false, *canvas);
				canvas->callEvent(CanvasEvent::KeyUp);
            }
            return 0;
        }
        case WM_MOVE: {
            if (canvas) {
                canvas->SetEventInfoPair(canvas->eventInfo.windowPosition, lParam);
                canvas->callEvent(CanvasEvent::WindowMove);
            }
        }
		default: {
			const std::pair<bool, LRESULT> result = canvas ? canvas->currentOptions.AnswerEvent(uMsg, wParam, lParam, hwnd) : std::make_pair(false, static_cast<LRESULT>(0));
			if (result.first) return result.second;
		}
        }
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }
#elif defined(__linux__)
    Display* display = nullptr;
    Window window;
    GC gc;
    Visual* visual = nullptr;
#endif

public:
    static constexpr const uint32_t version = 3;
	Canvas(int w, int h, const wchar_t* title = L"Canvas", const color_t *defaultBackgroundColor = Canvas::Color::NullPtr, const CanvasOptions& options = CanvasOptions()) : Canvas(w, h, title, *defaultBackgroundColor, options) {}
	Canvas(int w, int h, const wchar_t* title = L"Canvas", const color_t defaultBackgroundColor = Canvas::Color::Black, const CanvasOptions& options = CanvasOptions()) : width(w), height(h) {
		uint64_t total = static_cast<uint64_t>(w) * h;
		pixelBuffer.resize(total, defaultBackgroundColor);
#if defined(_WIN32)// 1. Initialize Windows Window using explicit Wide-character APIs
		// Enable DPI awareness for Windows 10/11
		typedef BOOL(WINAPI* SetProcessDpiAwarenessContext_t)(DPI_AWARENESS_CONTEXT);
		HMODULE user32Module = GetModuleHandleW(L"user32.dll");
		if (user32Module) {
			SetProcessDpiAwarenessContext_t SetProcessDpiAwarenessContextFunc = 
				reinterpret_cast<SetProcessDpiAwarenessContext_t>(GetProcAddress(user32Module, "SetProcessDpiAwarenessContext"));
			if (SetProcessDpiAwarenessContextFunc) {
				SetProcessDpiAwarenessContextFunc(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
			}
		}

		HINSTANCE hInstance = GetModuleHandleW(NULL);
		if (!hInstance) {
			isRunning = false;
			std::wcerr << L"Canvas init failed: GetModuleHandleW error " << GetLastError() << std::endl;
			return;
		}

		WNDCLASSW wc = {}; // Notice the W
		wc.lpfnWndProc = Canvas::WindowProc; // Notice the W
		wc.hInstance = hInstance;
		wc.lpszClassName = L"CanvasClass"; // Use L macro for wide string literal
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);

		const ATOM classResult = RegisterClassW(&wc);
		if (classResult == 0) {
			const DWORD registerError = GetLastError();
			if (registerError != ERROR_CLASS_ALREADY_EXISTS) {
				isRunning = false;
				std::wcerr << L"Canvas init failed: RegisterClassW error " << registerError << std::endl;
				return;
			}
		}

		// Use CreateWindowExW
		hwnd = CreateWindowExW(0, L"CanvasClass", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE,
			CW_USEDEFAULT, CW_USEDEFAULT, w, h, NULL, NULL, hInstance, NULL);
		if (!hwnd) {
			isRunning = false;
			std::wcerr << L"Canvas init failed: CreateWindowExW error " << GetLastError() << std::endl;
			return;
		}

		hdc = GetDC(hwnd);
		if (!hdc) {
			isRunning = false;
			std::wcerr << L"Canvas init failed: GetDC error " << GetLastError() << std::endl;
			DestroyWindow(hwnd);
			hwnd = nullptr;
			return;
		}

		SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

		currentOptions = options;
		currentOptions.ApplyOn(*this);
		ShowWindow(hwnd, SW_SHOW);
		UpdateWindow(hwnd);
		windowReady = true;
#elif defined(__linux__)// 2. Initialize X11 Window (Linux)
		display = XOpenDisplay(NULL);
		int screen = DefaultScreen(display);
		visual = DefaultVisual(display, screen);

		window = XCreateSimpleWindow(display, RootWindow(display, screen),
			0, 0, w, h, 1,
			BlackPixel(display, screen), BlackPixel(display, screen));

		// Convert wchar_t* to standard char* for X11 compatibility
		size_t titleLen = std::wcslen(title) + 1;
		std::vector<char> narrowTitle(titleLen);
		std::wcstombs(narrowTitle.data(), title, titleLen);

		XStoreName(display, window, narrowTitle.data());
		XSelectInput(display, window, ExposureMask | KeyPressMask);
		XMapWindow(display, window);
		gc = XCreateGC(display, window, 0, NULL);
		windowReady = true;
#endif
		backgroundColor = defaultBackgroundColor;
		if (windowReady) {
			callEvent(CanvasEvent::WindowOpen);
		}
	}

    ~Canvas() {
#if defined(_WIN32)
        if (hdc) ReleaseDC(hwnd, hdc);
#elif defined(__linux__)
        XFreeGC(display, gc);
        XDestroyWindow(display, window);
        XCloseDisplay(display);
#endif
    }
#ifdef _WIN32
	LONG_PTR GetWindowStyle() const {
		return GetWindowLongPtr(hwnd, GWL_STYLE);
	}
#endif
#ifdef _WIN32
    void UpdateWindowStyle() const {
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
            SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    void SetWindowStyle(LONG_PTR newStyle) const {
        SetWindowLongPtr(hwnd, GWL_STYLE, newStyle);
        UpdateWindowStyle();
    }
#endif
    size_t registerEvent(CanvasEvent event, CANVAS_EVENT_TYPE callback) {
        return currentOptions.registerEvent(event, callback);
    }
    bool unregisterEvent(CanvasEvent event, size_t index) {
        return currentOptions.unregisterEvent(event, index);
    }
    void callEvent(CanvasEvent event) {
        currentOptions.callEvent(event, *this);
    }
    color_t getPixel(size_t x, size_t y, color_t fallback = Color::Black) const {
        if (x < width && y < height) {
            return pixelBuffer[y * width + x];
        }
        return fallback;
    }
    // --- The Core API (Stays completely identical for the user) ---
    void drawPixel(size_t x, size_t y, color_t color) {
        if (x < width && y < height) {
            pixelBuffer[y * width + x] = color;
        }
    }
    void drawCircle(int xc, int yc, int r, color_t color) {
        int x = 0;
        int y = r;
        int d = 3 - 2 * r;

        auto plot8 = [&](int x, int y) {
            drawPixel(xc + x, yc + y, color);
            drawPixel(xc - x, yc + y, color);
            drawPixel(xc + x, yc - y, color);
            drawPixel(xc - x, yc - y, color);
            drawPixel(xc + y, yc + x, color);
            drawPixel(xc - y, yc + x, color);
            drawPixel(xc + y, yc - x, color);
            drawPixel(xc - y, yc - x, color);
            };

        plot8(x, y);

        while (y >= x) {
            x++;
            if (d > 0) {
                y--;
                d = d + 4 * (x - y) + 10;
            }
            else d = d + 4 * x + 6;
            plot8(x, y);
        }
    }
    void drawLine(int x1, int y1, int x2, int y2, color_t color) {
        int dx = std::abs(x2 - x1);
        int dy = std::abs(y2 - y1);

        int sx = (x1 < x2) ? 1 : -1;
        int sy = (y1 < y2) ? 1 : -1;

        int err = dx - dy;

        while (true) {
            drawPixel(x1, y1, color);

            if (x1 == x2 && y1 == y2) break;

            int e2 = 2 * err;

            if (e2 > -dy) {
                err -= dy;
                x1 += sx;
            }

            if (e2 < dx) {
                err += dx;
                y1 += sy;
            }
        }
    }
    void drawRect(int x, int y, int w, int h, color_t color) {
        for (int i = 0; i < w; ++i) {
            drawPixel(x + i, y, color); // Top edge
            drawPixel(x + i, y + h - 1, color); // Bottom edge
        }
        for (int j = 0; j < h; ++j) {
            drawPixel(x, y + j, color); // Left edge
            drawPixel(x + w - 1, y + j, color); // Right edge
        }
    }
    void drawFilledRect(int x, int y, int w, int h, color_t color) {
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) {
                drawPixel(x + i, y + j, color);
            }
        }
    }
    void clear(color_t color = 0xFF000000) {
        std::fill(pixelBuffer.begin(), pixelBuffer.end(), color);
    }
    void floodFill(int x, int y, color_t newColor, bool ignoreCorners = true) {
        if (x < 0 || x >= width || y < 0 || y >= height) return;

        color_t targetColor = getPixel(x, y);
        if (targetColor == newColor) return;

        std::vector<std::pair<int, int>> stack;
        stack.emplace_back(x, y);

        while (!stack.empty()) {
            auto [cx, cy] = stack.back();
            stack.pop_back();

            if (cx < 0 || cx >= width || cy < 0 || cy >= height) continue;
            if (getPixel(cx, cy) != targetColor) continue;

            drawPixel(cx, cy, newColor);

            stack.emplace_back(cx + 1, cy);
            stack.emplace_back(cx - 1, cy);
            stack.emplace_back(cx, cy + 1);
            stack.emplace_back(cx, cy - 1);

            if (!ignoreCorners) {
                stack.emplace_back(cx + 1, cy + 1);
                stack.emplace_back(cx - 1, cy + 1);
                stack.emplace_back(cx + 1, cy - 1);
                stack.emplace_back(cx - 1, cy - 1);
            }
        }
    }

    void drawImage(const vector<color_t>& image, size_t imageWidth, size_t imageHeight, size_t offsetX = 0, size_t offsetY = 0) {
        if (imageWidth * imageHeight > image.size()) return;
		for (size_t y = 0; y < imageHeight; ++y) {
			for (size_t x = 0; x < imageWidth; ++x) {
                drawPixel(x + offsetX, y + offsetY, image[static_cast<std::vector<color_t, std::allocator<color_t>>::size_type>(y) * imageWidth + x]);
			}
		}
    }
	void drawShape(const Shape& shape, size_t offsetX = 0, size_t offsetY = 0, bool additive = false) {
		const auto& pixels = shape.getPixels();
        const std::pair<size_t, size_t> size = shape.getSize();
        size_t shapeWidth = size.first;
        size_t shapeHeight = size.second;
		for (size_t x = 0; x < shapeWidth; ++x) {
			for (size_t y = 0; y < shapeHeight; ++y) {
				color_t color = shape.getPixel(x, y);
                if (color == Color::Transparent) continue;
				if (additive) {
					color_t existingColor = getPixel(x + offsetX, y + offsetY);
					color = Color::add(existingColor, color);
				}
                drawPixel(x + offsetX, y + offsetY, color);
			}
		}
	}
    void drawAll() {
#if defined(_WIN32)
        // Windows GDI Blit
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height; // Top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        StretchDIBits(hdc, 0, 0, width, height,
            0, 0, width, height,
            pixelBuffer.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);

#elif defined(__linux__)
        // Linux X11 Blit
        // Create an XImage wrapping our raw std::vector data
        XImage* image = XCreateImage(display, visual, 24, ZPixmap, 0,
            reinterpret_cast<char*>(pixelBuffer.data()), width, height, 32, 0);

        XPutImage(display, window, gc, image, 0, 0, 0, 0, width, height);

        // Destroy the image wrapper, but NOT our vector data
        image->data = nullptr;
        XDestroyImage(image);
#endif
        callEvent(CanvasEvent::Draw);
    }

    bool isWindowReady() const {
        return windowReady;
    }

    bool keepRunning() {
        if (!isRunning || !windowReady) return false;

#if defined(_WIN32)
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                isRunning = false;
                return false;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
#elif defined(__linux__)
        while (XPending(display) > 0) {
            XEvent event;
            XNextEvent(display, &event);
            if (event.type == ClientMessage) { // Typical close event mapping
                isRunning = false;
                return false;
            }
        }
#endif
        callEvent(CanvasEvent::Frame);
		return true;
    }

    void waitForEvents(std::chrono::milliseconds timeout) {
        if (!isRunning) return;

#if defined(_WIN32)
        if (timeout.count() > 0) {
            MsgWaitForMultipleObjects(0, NULL, FALSE, static_cast<DWORD>(timeout.count()), QS_ALLINPUT);
        }
        keepRunning();
#elif defined(__linux__)
        if (timeout.count() > 0 && XPending(display) == 0) {
            const int fd = ConnectionNumber(display);
            fd_set readFds;
            FD_ZERO(&readFds);
            FD_SET(fd, &readFds);

            timeval tv = {};
            tv.tv_sec = static_cast<long>(timeout.count() / 1000);
            tv.tv_usec = static_cast<long>((timeout.count() % 1000) * 1000);

            select(fd + 1, &readFds, nullptr, nullptr, &tv);
        }
        keepRunning();
#endif
    }
};
