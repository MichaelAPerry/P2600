#pragma once

#include <rack.hpp>

namespace perry {

enum class PanelSkin { Black, Grey, Blue };

struct Palette {
	NVGcolor face, section, outline, ink, secondary, accent, center;
};

inline Palette palette(PanelSkin skin) {
	switch (skin) {
		case PanelSkin::Grey:
			return {nvgRGB(85, 91, 92), nvgRGB(62, 70, 71), nvgRGB(113, 125, 124),
				nvgRGB(246, 248, 238), nvgRGB(212, 222, 216), nvgRGB(211, 242, 162), nvgRGB(32, 40, 41)};
		case PanelSkin::Blue:
			return {nvgRGB(21, 50, 83), nvgRGB(24, 62, 100), nvgRGB(53, 104, 144),
				nvgRGB(241, 249, 255), nvgRGB(203, 227, 243), nvgRGB(123, 232, 232), nvgRGB(12, 36, 61)};
		case PanelSkin::Black:
			return {nvgRGB(23, 27, 29), nvgRGB(33, 40, 42), nvgRGB(65, 77, 78),
				nvgRGB(246, 245, 232), nvgRGB(196, 211, 207), nvgRGB(242, 201, 127), nvgRGB(17, 21, 23)};
	}
	return {};
}

inline void fillRect(NVGcontext* vg, float x, float y, float width, float height, float radius, NVGcolor color) {
	nvgBeginPath(vg);
	nvgRoundedRect(vg, x, y, width, height, radius);
	nvgFillColor(vg, color);
	nvgFill(vg);
}

struct PanelArtwork : rack::widget::Widget {
	struct Section {
		float x, y, width, height;
		const char* name;
	};
	struct Label {
		float x, y, size;
		std::string text;
		int align;
		bool accent;
	};

	std::vector<Section> sections;
	std::vector<Label> labels;
	PanelSkin skin = PanelSkin::Black;

	static void text(NVGcontext* vg, const Label& label, NVGcolor color) {
		nvgFontSize(vg, label.size);
		nvgTextAlign(vg, label.align | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, color);
		nvgText(vg, label.x, label.y, label.text.c_str(), nullptr);
	}

	void draw(const DrawArgs& args) override {
		const Palette colors = palette(skin);
		const auto sans = APP->window->loadFont(rack::asset::system("res/fonts/DejaVuSans.ttf"));
		const auto bold = APP->window->loadFont(rack::asset::system("res/fonts/Nunito-Bold.ttf"));
		if (!sans || !bold) {
			return;
		}

		nvgSave(args.vg);
		// The panel coordinates are in millimeters, like Rack component positions.
		const float pxPerMm = rack::mm2px(1.f);
		nvgScale(args.vg, pxPerMm, pxPerMm);
		fillRect(args.vg, 0, 0, 558.8f, 128.5f, 0, colors.face);
		fillRect(args.vg, 0, 0, 558.8f, 11.5f, 0, colors.center);
		fillRect(args.vg, 8, 10.9f, 542, .38f, .16f, colors.accent);

		nvgFontFaceId(args.vg, bold->handle);
		text(args.vg, {9.f, 5.8f, 6.5f, "PERRY 2600", NVG_ALIGN_LEFT, false}, colors.ink);
		nvgFontFaceId(args.vg, sans->handle);
		text(args.vg, {549.f, 5.8f, 2.5f, "SEMI-MODULAR SYNTHESIZER", NVG_ALIGN_RIGHT, true}, colors.accent);

		for (const Section& section : sections) {
			fillRect(args.vg, section.x, section.y, section.width, section.height, 1.5f, colors.outline);
			fillRect(args.vg, section.x + .28f, section.y + .28f, section.width - .56f,
				section.height - .56f, 1.28f, colors.section);
			fillRect(args.vg, section.x + 2.2f, section.y + 1.35f, 1.0f, 3.4f, .3f, colors.accent);
			nvgFontFaceId(args.vg, bold->handle);
			text(args.vg, {section.x + 4.1f, section.y + 3.0f, 2.85f, section.name, NVG_ALIGN_LEFT, false}, colors.ink);
		}

		nvgFontFaceId(args.vg, sans->handle);
		for (const Label& label : labels) {
			text(args.vg, label, label.accent ? colors.accent : colors.secondary);
		}
		nvgRestore(args.vg);
	}
};

struct Fader : rack::app::SliderKnob {
	const PanelSkin* skin = nullptr;
	float preview = .5f;

	void draw(const DrawArgs& args) override {
		using rack::math::Vec;
		const auto colors = palette(skin ? *skin : PanelSkin::Black);
		const auto mm = [](float value) { return rack::mm2px(value); };
		auto* quantity = getParamQuantity();
		const float value = quantity ? quantity->getScaledValue() : preview;
		const float inset = mm(2.f);
		const Vec middle = box.size.div(2.f);
		const float travel = (horizontal ? box.size.x : box.size.y) - 2.f * inset;
		const float marker = inset + travel * (horizontal ? value : 1.f - value);
		const float track = mm(1.15f);
		const float scale = mm(2.65f);
		const float width = horizontal ? mm(3.35f) : mm(5.2f);
		const float height = horizontal ? mm(4.75f) : mm(2.85f);

		if (horizontal) {
			fillRect(args.vg, inset - track, middle.y - track, travel + 2.f * track, 2.f * track, track, colors.center);
			for (int i = 0; i <= 4; ++i) {
				fillRect(args.vg, inset + travel * i / 4.f - .4f, middle.y + scale, .8f, mm(.6f), .3f, colors.secondary);
			}
		} else {
			fillRect(args.vg, middle.x - track, inset - track, 2.f * track, travel + 2.f * track, track, colors.center);
			for (int i = 0; i <= 4; ++i) {
				fillRect(args.vg, middle.x + scale, inset + travel * i / 4.f - .4f, mm(.6f), .8f, .3f, colors.secondary);
			}
		}

		const Vec cap(horizontal ? marker : middle.x, horizontal ? middle.y : marker);
		fillRect(args.vg, cap.x - width / 2.f, cap.y - height / 2.f, width, height, mm(.6f), colors.accent);
		if (horizontal) {
			fillRect(args.vg, cap.x - mm(.18f), cap.y - mm(1.45f), mm(.36f), mm(2.9f), .3f, colors.center);
		} else {
			fillRect(args.vg, cap.x - mm(1.6f), cap.y - mm(.18f), mm(3.2f), mm(.36f), .3f, colors.center);
		}
	}
};

} // namespace perry
