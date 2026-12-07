#pragma once
#include <vector>
#include <string>
#include <functional>
#include <utility>
#include <cstdint>

#ifndef CANVAS_VERSION
#error "You must include canvas.hpp before including canvas_ui.hpp"
#endif

#if CANVAS_VERSION < 2
#error "canvas_ui.hpp requires canvas.hpp version 2 or higher"
#endif

#ifndef CANVAS_TEXT_VERSION
#error "You must include canvas_text.hpp before including canvas_ui.hpp"
#endif

#if CANVAS_TEXT_VERSION < 1
#error "canvas_ui.hpp requires canvas_text.hpp version 1 or higher"
#endif

#define CANVAS_UI_VERSION CanvasUI::version

struct CanvasUIElement { // changed from 'interface' to 'struct' to be valid C++ and allow inheritance
	std::pair<int, int> position;
	std::pair<int, int> size;
	uint64_t id;
	void __setID(uint64_t newId) { id = newId; }
	virtual void ___hovered(Canvas& canvas) = 0;
	virtual void ___clicked(Canvas& canvas) = 0;
	virtual void Draw(Canvas& canvas) = 0;
	CanvasUIElement(std::pair<int, int> pos, std::pair<int, int> size) : position(pos), size(size), id(0) {}
};

struct CanvasUIButton : public CanvasUIElement, public Canvas::ICanvasDrawable {
	std::wstring label;
	std::function<void(CanvasUIButton*)> onClick;
	std::function<void(CanvasUIButton*)> onHover;

	CanvasUIButton(const std::wstring& label, std::pair<int, int> pos, std::pair<int, int> size, std::function<void(CanvasUIButton*)> onClick = nullptr, std::function<void(CanvasUIButton*)> onHover = nullptr) : CanvasUIElement(pos, size), label(label), onClick(onClick), onHover(onHover) {}

	void Draw(Canvas& canvas) override {
		canvas.drawRect(position.first, position.second, size.first, size.second, Canvas::Color::Blue);
		CanvasText::WriteText(canvas, label, position.first + 10, position.second + size.second / 2 - 8, 16, Canvas::Color::White);
	}
	void DrawOnCanvas(Canvas& canvas, int offsetX = 0, int offsetY = 0, bool additive = false) override {
		canvas.drawRect(position.first + offsetX, position.second + offsetY, size.first, size.second, Canvas::Color::Blue);
		CanvasText::WriteText(canvas, label, position.first + offsetX + 10, position.second + offsetY + size.second / 2 - 8, 16, Canvas::Color::White);
	}
	void ___hovered(Canvas& canvas) override {
		if (onHover) onHover(this);
	}
	void ___clicked(Canvas& canvas) override {
		if (onClick) onClick(this);
	}
};

struct CanvasUIShape : public CanvasUIElement {
	Canvas::Shape shape;
	std::function<void(CanvasUIShape*)> onClick;
	std::function<void(CanvasUIShape*)> onHover;
	CanvasUIShape(std::pair<int, int> pos, std::pair<int, int> size, const Canvas::Shape& shape, std::function<void(CanvasUIShape*)> onClick = nullptr, std::function<void(CanvasUIShape*)> onHover = nullptr) : CanvasUIElement(pos, size), shape(shape), onClick(onClick), onHover(onHover) {}
	// Converting constructor from Canvas::Shape
	CanvasUIShape(const Canvas::Shape& s) : CanvasUIElement({s.defaultOffsetX, s.defaultOffsetY}, {s.getWidth(), s.getHeight()}), shape(s), onClick(nullptr), onHover(nullptr) {}
	void Draw(Canvas& canvas) override {
		canvas.drawShape(shape, position.first, position.second);
	}
	void ___hovered(Canvas& canvas) override {
		if (onHover) onHover(this);
	}
	void ___clicked(Canvas& canvas) override {
		if (onClick) onClick(this);
	}
	operator Canvas::Shape() const {
		return shape;
	}
};


class CanvasUI {
public:
	static constexpr int version = 1;
private:
	inline static uint64_t nextId = 0;
	inline static std::vector<uint64_t> freeIDs{};
	static uint64_t GetFreeID() {
		if (!freeIDs.empty()) {
			uint64_t id = freeIDs.back();
			freeIDs.pop_back();
			return id;
		}
		return nextId++;
	}
	inline static std::vector<CanvasUIElement*> elements{};

	static void __handleMouseMove(Canvas& canvas) {
		for (auto& element : elements) {
			if (canvas.eventInfo.mousePosition.first >= element->position.first &&
				canvas.eventInfo.mousePosition.first <= element->position.first + element->size.first &&
				canvas.eventInfo.mousePosition.second >= element->position.second &&
				canvas.eventInfo.mousePosition.second <= element->position.second + element->size.second) {
				element->___hovered(canvas);
			}
		}
	}
	static void __handleMouseClick(Canvas& canvas) {
		for (auto& element : elements) {
			if (canvas.eventInfo.mousePosition.first >= element->position.first &&
				canvas.eventInfo.mousePosition.first <= element->position.first + element->size.first &&
				canvas.eventInfo.mousePosition.second >= element->position.second &&
				canvas.eventInfo.mousePosition.second <= element->position.second + element->size.second) {
				element->___clicked(canvas);
			}
		}
	}
	~CanvasUI() {
		for (auto& element : elements) {
			delete element;
		}
		elements.clear();
	}
public:
	static CanvasUIElement* GetElementById(uint64_t id) {
		for (auto& element : elements) {
			if (element->id == id) {
				return element;
			}
		}
		return nullptr;
	}
	static void RemoveElementById(uint64_t id) {
		auto it = std::remove_if(elements.begin(), elements.end(), [id](CanvasUIElement* element) {
			if (element->id == id) {
				delete element; // Free the memory
				return true; // Remove from vector
			}
			return false;
			});
		elements.erase(it, elements.end());
	}
	static uint64_t AddElement(CanvasUIElement* element, uint64_t id) {
		RemoveElementById(id); // Remove existing element with the same ID if it exists
		element->__setID(id);
		elements.push_back(element);
		return id;
	}
	static uint64_t AddElement(CanvasUIElement* element) {
		uint64_t ID = GetFreeID();
		element->__setID(ID);
		elements.push_back(element);
		return ID;
	}
	static void Init(Canvas& canvas) {
		canvas.registerEvent(Canvas::CanvasEvent::MouseMove, [&](Canvas& c) { __handleMouseMove(c); });
		canvas.registerEvent(Canvas::CanvasEvent::LeftClick, [&](Canvas& c) { __handleMouseClick(c); });
	}
	static void DrawAll(Canvas& canvas, bool updateCanvas = false) {
		for (auto& element : elements) {
			element->Draw(canvas);
		}
		if (updateCanvas) canvas.drawAll();
	}
};
