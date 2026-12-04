#pragma once

#include <memory>
#include <array>
#include "../Texture/Texture.h"
#include <unordered_map>

namespace Engine {

	struct Glyph {
		float m_U0 = 0.0f;
		float m_V0 = 0.0f;
		float m_U1 = 0.0f;
		float m_V1 = 0.0f;

		int m_Width = 0;
		int m_Height = 0;

		int m_BearingX = 0;
		int m_BearingY = 0;

		float m_Advance = 0.0f;
	};

	struct Font {
		static const int GlyphCount = 128;

		std::unique_ptr<Texture> m_Texture;
		std::array<Glyph, GlyphCount> m_Glyphs{};
		int m_PixelSize = 48;

		const Glyph& Get(unsigned char c) const {
			return m_Glyphs[c < GlyphCount ? c : 0];
		}
	};

}